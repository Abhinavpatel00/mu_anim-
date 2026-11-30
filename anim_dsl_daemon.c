/*
 * anim_dsl_daemon.c — Daemon for hot reload (keeps GPU alive)
 *
 *   Run once:   ./build/bin/anim_dsl_daemon script.anim --daemon
 *   Then reload: ./build/bin/anim_dsl_daemon --reload        (or `kill -USR1 <pid>`, or just save the file)
 *   Stop:        ./build/bin/anim_dsl_daemon --quit          (or close the window / `kill <pid>`)
 *
 * The daemon opens the window/GPU once and runs anim_run_interactive_hot(), which
 * re-parses the script in place whenever a reload is requested — preserving the
 * GPU context, window and camera. Reloads are triggered by: a file change (via
 * the shared watcher, robust to atomic-rename editors), the socket `--reload`
 * command, or SIGUSR1. A parse error keeps the last good frame on screen.
 *
 * Uses a Unix domain socket for IPC.
 */

#include "third_party/mugfx/desktop/external/mu_lib/mu/mu_macros.h"
#include "third_party/mugfx/desktop/external/mu_lib/mu/mu_log.h"
#include "third_party/mugfx/desktop/platform.h"
#include "third_party/mugfx/desktop/vk.h"
#include "anim.h"
#include "anim_script.h"
#include "examples/hot_common.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <time.h>
#include <signal.h>
#include <errno.h>

#define SOCKET_PATH_FORMAT "/tmp/anim_dsl_daemon-%lu.sock"
#define LOCK_PATH_FORMAT "/tmp/anim_dsl_daemon-%lu.lock"
#define MAX_CMD 256

typedef struct {
    bool       daemon_mode;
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
static int           g_client_fd = -1;
static int           g_lock_fd = -1;
static char          g_socket_path[sizeof(((struct sockaddr_un *)0)->sun_path)];
static char          g_client_cmd[MAX_CMD];
static size_t        g_client_len;
static double        g_client_started;
static double monotonic_seconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0.0;
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
static void socket_path(char *buf, size_t size)
{
    snprintf(buf, size, SOCKET_PATH_FORMAT, (unsigned long)getuid());
}

static HotWatcher *g_watcher = NULL;

static void print_usage(const char *argv0)
{
    (void)argv0;
    printf(
        "Usage: %s <script.anim> [options] [--daemon]\n"
        "       %s --reload\n"
        "       %s --quit\n"
        "Options:\n"
        "  --daemon           Run as daemon (keeps GPU alive, opens preview)\n"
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
    a->shot_time = -1.0f;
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

static void cleanup_daemon(void)
{
    if (g_gpu) gpu_wait_idle(g_gpu);
    if (g_ren)  anim_renderer_destroy(g_ren);
    if (g_gpu) gpu_destroy(g_gpu);
    if (g_platform) platform_destroy(g_platform);
    if (g_sc)   anim_script_destroy(g_sc);
    if (g_tl)   anim_timeline_destroy(g_tl);
    if (g_scene) anim_scene_destroy(g_scene);
    if (g_client_fd >= 0) close(g_client_fd);
    if (g_server_fd >= 0) { close(g_server_fd); unlink(g_socket_path); }
    if (g_lock_fd >= 0) close(g_lock_fd);
}

/* Keep GLFW, Vulkan, watcher and IPC processing on the main thread. */
static bool open_control_socket(void)
{
    struct sockaddr_un addr = {0};
    char lock_path[128];
    socket_path(g_socket_path, sizeof g_socket_path);
    snprintf(lock_path, sizeof lock_path, LOCK_PATH_FORMAT, (unsigned long)getuid());
    g_lock_fd = open(lock_path, O_CREAT | O_RDWR | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (g_lock_fd < 0 || flock(g_lock_fd, LOCK_EX | LOCK_NB) != 0) {
        fprintf(stderr, "Another daemon is running or its lock is inaccessible\n");
        return false;
    }
    g_server_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (g_server_fd < 0) { perror("socket"); return false; }
    addr.sun_family = AF_UNIX;
    socket_path(addr.sun_path, sizeof addr.sun_path);
    unlink(g_socket_path);
    if (bind(g_server_fd, (struct sockaddr *)&addr, sizeof addr) < 0 ||
        chmod(g_socket_path, 0600) < 0 || listen(g_server_fd, 5) < 0) {
        perror("daemon socket"); return false;
    }
    return true;
}
static int daemon_poll(void *arg)
{
    int result = hot_watcher_poll(arg);
    if (g_client_fd < 0) {
        g_client_fd = accept(g_server_fd, NULL, NULL);
        if (g_client_fd >= 0) {
            int flags = fcntl(g_client_fd, F_GETFL, 0);
            g_client_len = 0;
            g_client_started = monotonic_seconds();
            if (flags < 0 || fcntl(g_client_fd, F_SETFL, flags | O_NONBLOCK) < 0) {
                close(g_client_fd); g_client_fd = -1;
            }
        }
    }
    if (g_client_fd >= 0) {
        ssize_t n = read(g_client_fd, g_client_cmd + g_client_len,
                         sizeof g_client_cmd - 1 - g_client_len);
        if (n > 0) {
            char *newline;
            const char *reply;
            g_client_len += (size_t)n;
            g_client_cmd[g_client_len] = '\0';
            newline = strchr(g_client_cmd, '\n');
            if (newline || g_client_len == sizeof g_client_cmd - 1) {
                if (newline) *newline = '\0';
                reply = "OK\n";
                if (!strcmp(g_client_cmd, "reload")) result |= ANIM_HOT_RELOAD;
                else if (!strcmp(g_client_cmd, "quit")) result |= ANIM_HOT_QUIT;
                else reply = "Unknown command\n";
                (void)send(g_client_fd, reply, strlen(reply), MSG_NOSIGNAL);
                close(g_client_fd); g_client_fd = -1;
            }
        } else if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) ||
                   monotonic_seconds() - g_client_started > 2.0) {
            close(g_client_fd); g_client_fd = -1;
        }
    }
    return result;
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

static int send_command(const char *cmd)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) { fprintf(stderr, "Cannot connect to daemon\n"); return 1; }

    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    socket_path(addr.sun_path, sizeof addr.sun_path);

    if (connect(fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        fprintf(stderr, "Daemon not running\n");
        close(fd);
        return 1;
    }

    char request[MAX_CMD];
    int len = snprintf(request, sizeof request, "%s\n", cmd);
    if (len < 0 || (size_t)len >= sizeof request ||
        send(fd, request, (size_t)len, MSG_NOSIGNAL) != len) { close(fd); return 1; }
    char buf[64];
    ssize_t n = read(fd, buf, sizeof(buf) - 1);
    if (n <= 0) { close(fd); return 1; }
    buf[n] = '\0';
    printf("%s", buf);
    close(fd);
    return strcmp(buf, "OK\n") != 0;
}

/* -------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
    Args a;
    /* Client commands must be handled before parsing daemon options. */
    if (argc == 2 && !strcmp(argv[1], "--reload")) return send_command("reload");
    if (argc == 2 && !strcmp(argv[1], "--quit")) return send_command("quit");
    if (!parse_args(argc, argv, &a)) return 1;
    if (!a.daemon_mode || !a.script_path) { print_usage(argv[0]); return 1; }
    if (a.shot_path || a.video_path || a.gif_path || a.sections_dir) {
        fprintf(stderr, "Daemon mode requires an interactive preview; use anim_dsl_hot for exports\n");
        return 1;
    }
    if (!open_control_socket()) { cleanup_daemon(); return 1; }
    if (!init_daemon(&a)) { cleanup_daemon(); return 1; }
    g_watcher = hot_watcher_start(a.script_path);
    if (!g_watcher) { fprintf(stderr, "Cannot start file watcher\n"); cleanup_daemon(); return 1; }
    printf("Daemon running. PID: %d; watching %s\n", getpid(), a.script_path);
    fflush(stdout);
    anim_run_interactive_hot(g_platform, g_gpu, g_ren,
                             &g_tl, &g_scene, &g_sc, &g_sopts, g_opts,
                             g_args.script_path, daemon_poll, g_watcher,
                             ((a.lowres || a.ovr_fps) ? ANIM_HOT_OVERRIDE_FPS : 0u) |
                             ((a.lowres || a.ovr_blur) ? ANIM_HOT_OVERRIDE_BLUR : 0u) |
                             (a.transparent ? ANIM_HOT_OVERRIDE_TRANSPARENT : 0u));
    hot_watcher_stop(g_watcher);
    cleanup_daemon();
    return 0;
}
