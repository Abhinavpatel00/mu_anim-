/*
 * anim_dsl_daemon.c — Daemon for hot reload (keeps GPU alive)
 * 
 * Run once: ./anim_dsl_daemon script.anim --daemon
 * Then control via: ./anim_dsl_daemon --reload
 * 
 * Uses Unix domain socket for IPC.
 */

#include "third_party/mugfx/desktop/external/mu_lib/mu/mu_macros.h"
#include "third_party/mugfx/desktop/external/mu_lib/mu/mu_log.h"
#include "third_party/mugfx/desktop/platform.h"
#include "third_party/mugfx/desktop/vk.h"
#include "anim.h"
#include "anim_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <pthread.h>
#include <signal.h>
#include <errno.h>

#define SOCKET_PATH "/tmp/anim_dsl_daemon.sock"
#define MAX_CMD 256

typedef struct {
    bool       daemon_mode;
    bool       reload_requested;
    bool       quit_requested;
    const char *script_path;
    const char *shot_path;
    const char *video_path;
    const char *gif_path;
    const char *sections_dir;
    const char *audio_path;
    float       shot_time;
    uint32_t    ovr_w, ovr_h, ovr_fps, ovr_blur;
    bool        lowres;
    bool        transparent;
    bool        validate;
} Args;

static Args g_args = {0};
static AnimScene    *g_scene = NULL;
static AnimTimeline *g_tl = NULL;
static AnimScript   *g_sc = NULL;
static AnimScriptOpts g_sopts = {0};
static AnimRenderOpts g_opts = {0};
static Platform     *g_platform = NULL;
static Gpu          *g_gpu = NULL;
static AnimRenderer *g_ren = NULL;
static int           g_server_fd = -1;

static pthread_t     g_render_thread;
static bool          g_render_running = false;

static void print_usage(const char *argv0)
{
    (void)argv0;
    printf(
        "Usage: %s <script.anim> [options] [--daemon]\n"
        "       %s --reload\n"
        "       %s --quit\n"
        "Options:\n"
        "  --daemon           Run as daemon (keeps GPU alive)\n"
        "  --reload           Send reload command to daemon\n"
        "  --quit             Stop daemon\n"
        "  --shot <path.png>  Render single frame PNG\n"
        "  --time <sec>       Time for --shot\n"
        "  --video <path.mp4> Export video\n"
        "  --lowres           854x480 @ 30fps\n"
        "  --width <px>       Override width\n"
        "  --height <px>      Override height\n"
        "  --fps <n>          Override FPS\n"
        "  --blur <n>         Motion blur samples\n"
        "  --validate <0|1>   Vulkan validation\n"
        "  --help, -h         Show help\n",
        "anim_dsl_daemon", "anim_dsl_daemon", "anim_dsl_daemon");
}

static bool parse_args(int argc, char **argv, Args *a)
{
    memset(a, 0, sizeof(Args));
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { print_usage(argv[0]); return false; }
        else if (strcmp(argv[i], "--daemon") == 0)                     a->daemon_mode = true;
        else if (strcmp(argv[i], "--reload") == 0)                     { /* client mode */ return false; }
        else if (strcmp(argv[i], "--quit") == 0)                       { /* client mode */ return false; }
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc)      a->shot_path = argv[++i];
        else if (strcmp(argv[i], "--video") == 0 && i + 1 < argc)     a->video_path = argv[++i];
        else if (strcmp(argv[i], "--gif") == 0 && i + 1 < argc)       a->gif_path = argv[++i];
        else if (strcmp(argv[i], "--sections") == 0 && i + 1 < argc)  a->sections_dir = argv[++i];
        else if (strcmp(argv[i], "--transparent") == 0)               a->transparent = true;
        else if (strcmp(argv[i], "--audio") == 0 && i + 1 < argc)     a->audio_path = argv[++i];
        else if ((strcmp(argv[i], "--time") == 0 || strcmp(argv[i], "--t") == 0) && i + 1 < argc)
            a->shot_time = (float)atof(argv[++i]);
        else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc)     a->ovr_w = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc)    a->ovr_h = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc)       a->ovr_fps = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--blur") == 0 && i + 1 < argc)      a->ovr_blur = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--lowres") == 0)                    a->lowres = true;
        else if (strcmp(argv[i], "--validate") == 0 && i + 1 < argc)  a->validate = atoi(argv[++i]) != 0;
        else if (argv[i][0] != '-' && !a->script_path)                a->script_path = argv[i];
        else { print_usage(argv[0]); return false; }
    }
    return true;
}

/* -------------------------------------------------------------------------- */
/* Daemon State                                                               */
/* -------------------------------------------------------------------------- */

static void cleanup_daemon()
{
    if (g_ren)  anim_renderer_destroy(g_ren);
    if (g_gpu)  { gpu_wait_idle(g_gpu); gpu_destroy(g_gpu); }
    if (g_platform) platform_destroy(g_platform);
    if (g_sc)   anim_script_destroy(g_sc);
    if (g_tl)   anim_timeline_destroy(g_tl);
    if (g_scene) anim_scene_destroy(g_scene);
    unlink(SOCKET_PATH);
}

static void handle_reload(int sig)
{
    (void)sig;
    printf("🔄 Reloading script...\n");
    
    // Save camera
    AnimCamera saved_cam = anim_scene_camera(g_scene);
    
    // Destroy script, keep GPU/platform/renderer
    anim_script_destroy(g_sc);
    g_sc = anim_script_create();
    
    // Clear scene & timeline
    anim_scene_clear(g_scene);
    anim_timeline_destroy(g_tl);
    g_tl = anim_timeline_create();
    
    // Re-parse
    if (!anim_script_exec_file(g_sc, g_scene, g_tl, g_args.script_path, &g_sopts)) {
        fprintf(stderr, "DSL Error: %s\n", anim_script_error(g_sc));
        return;
    }
    
    // Restore render options
    g_opts = g_sopts.render;
    if (g_args.lowres) { g_opts.width = 854u; g_opts.height = 480u; g_opts.fps = 30u; g_opts.motion_blur_samples = 1u; }
    if (g_args.ovr_w > 0u)    g_opts.width  = g_args.ovr_w;
    if (g_args.ovr_h > 0u)    g_opts.height = g_args.ovr_h;
    if (g_args.ovr_fps > 0u)  g_opts.fps    = g_args.ovr_fps;
    if (g_args.ovr_blur > 0u) g_opts.motion_blur_samples = g_args.ovr_blur;
    if (g_args.transparent)   g_opts.transparent_bg = true;
    
    // Restore camera
    anim_scene_set_camera(g_scene, saved_cam);
    
    printf("✅ Reloaded: duration = %.2f s\n", (double)anim_timeline_duration(g_tl));
}

static void *render_thread_func(void *arg)
{
    (void)arg;
    g_render_running = true;
    
    // Use the built-in interactive runner (handles render loop)
    anim_run_interactive(g_platform, g_gpu, g_ren, g_tl, g_scene, g_opts);
    
    g_render_running = false;
    return NULL;
}

static void *socket_thread_func(void *arg)
{
    (void)arg;
    
    unlink(SOCKET_PATH);
    
    g_server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (g_server_fd < 0) { perror("socket"); return NULL; }
    
    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    
    if (bind(g_server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind"); close(g_server_fd); return NULL;
    }
    
    if (listen(g_server_fd, 5) < 0) { perror("listen"); close(g_server_fd); return NULL; }
    
    printf("Daemon listening on %s\n", SOCKET_PATH);
    
    while (true) {
        int client_fd = accept(g_server_fd, NULL, NULL);
        if (client_fd < 0) {
            if (errno == EINTR) continue;
            perror("accept");
            continue;
        }
        
        char cmd[MAX_CMD] = {0};
        ssize_t n = read(client_fd, cmd, sizeof(cmd) - 1);
        if (n > 0) {
            cmd[n] = '\0';
            if (strcmp(cmd, "reload") == 0) {
                g_args.reload_requested = true;
                write(client_fd, "OK\n", 3);
            } else if (strcmp(cmd, "quit") == 0) {
                g_args.quit_requested = true;
                write(client_fd, "OK\n", 3);
                break;
            } else {
                write(client_fd, "Unknown command\n", 16);
            }
        }
        close(client_fd);
    }
    
    close(g_server_fd);
    return NULL;
}

static bool init_daemon(Args *a)
{
    g_args = *a;
    
    g_scene = anim_scene_create();
    g_tl    = anim_timeline_create();
    g_sc    = anim_script_create();
    
    if (!anim_script_exec_file(g_sc, g_scene, g_tl, a->script_path, &g_sopts)) {
        fprintf(stderr, "DSL Error: %s\n", anim_script_error(g_sc));
        return false;
    }
    
    g_opts = g_sopts.render;
    if (a->lowres) { g_opts.width = 854u; g_opts.height = 480u; g_opts.fps = 30u; g_opts.motion_blur_samples = 1u; }
    if (a->ovr_w > 0u)    g_opts.width  = a->ovr_w;
    if (a->ovr_h > 0u)    g_opts.height = a->ovr_h;
    if (a->ovr_fps > 0u)  g_opts.fps    = a->ovr_fps;
    if (a->ovr_blur > 0u) g_opts.motion_blur_samples = a->ovr_blur;
    if (a->transparent)   g_opts.transparent_bg = true;
    
    g_platform = platform_create(&(PlatformDesc){
        .title    = a->script_path,
        .width    = g_opts.width,
        .height   = g_opts.height,
        .headless = (a->shot_path || a->video_path || a->gif_path || a->sections_dir),
    });
    g_gpu = gpu_create(&(GpuDesc){
        .name                 = "anim_dsl_daemon",
        .width                = g_opts.width,
        .height               = g_opts.height,
        .enable_validation    = a->validate,
        .size_of_cpu_pool     = MU_MB(32),
        .size_of_gpu_pool     = MU_MB(32),
        .size_of_staging_pool = MU_MB(48),
        .vsync                = true,
    });
    if (!a->shot_path && !a->video_path && !a->gif_path && !a->sections_dir)
        gpu_set_surface(g_gpu, platform_create_surface(g_platform, gpu_raw_instance(g_gpu)));
    
    g_ren = anim_renderer_create(g_gpu, g_opts.width, g_opts.height);
    
    return true;
}

static void send_command(const char *cmd)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { fprintf(stderr, "Cannot connect to daemon\n"); return; }
    
    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    
    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "Daemon not running\n");
        close(fd);
        return;
    }
    
    write(fd, cmd, strlen(cmd));
    
    char buf[64];
    read(fd, buf, sizeof(buf));
    printf("%s", buf);
    
    close(fd);
}

/* -------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
    Args a;
    if (!parse_args(argc, argv, &a)) return 1;
    
    // Client commands
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--reload") == 0) {
            send_command("reload");
            return 0;
        }
        if (strcmp(argv[i], "--quit") == 0) {
            send_command("quit");
            return 0;
        }
    }
    
    if (!a.daemon_mode) {
        print_usage(argv[0]);
        return 1;
    }
    
    if (!a.script_path) {
        fprintf(stderr, "Error: No script specified\n");
        return 1;
    }
    
    if (!init_daemon(&a)) return 1;
    
    // Start socket thread
    pthread_t socket_thread;
    pthread_create(&socket_thread, NULL, socket_thread_func, NULL);
    
    // Start render thread
    pthread_create(&g_render_thread, NULL, render_thread_func, NULL);
    
    // Main thread: handle reload signals
    signal(SIGUSR1, (void(*)(int))handle_reload);
    
    printf("Daemon running. PID: %d\n", getpid());
    printf("Send reload: kill -USR1 %d  OR  ./anim_dsl_daemon --reload\n", getpid());
    printf("Send quit:   kill -TERM %d  OR  ./anim_dsl_daemon --quit\n", getpid());
    
    // Wait for render thread
    pthread_join(g_render_thread, NULL);
    
    // Cleanup
    cleanup_daemon();
    pthread_join(socket_thread, NULL);
    
    return 0;
}