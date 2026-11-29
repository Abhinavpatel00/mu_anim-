/*
 * anim_dsl_hot.c — anim_dsl with hot code reloading
 *
 * Usage:
 *   ./anim_dsl_hot script.anim --watch          (interactive with hot reload)
 *   ./anim_dsl_hot script.anim --watch --shot out.png --time 2.5
 *   ./anim_dsl_hot script.anim --watch --video out.mp4
 *
 * Press 'r' in interactive mode to force reload
 * File changes trigger automatic reload
 */

#include "../third_party/mugfx/desktop/external/mu_lib/mu/mu_macros.h"
#include "../third_party/mugfx/desktop/external/mu_lib/mu/mu_log.h"
#include "../third_party/mugfx/desktop/platform.h"
#include "../third_party/mugfx/desktop/vk.h"
#include "../anim.h"
#include "../anim_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <sys/inotify.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <poll.h>

#define EVENT_BUF_LEN (1024 * (sizeof(struct inotify_event) + 16))

typedef struct {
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
    bool        watch_mode;
} Args;

static void print_usage(const char *argv0)
{
    printf(
        "Usage: %s <script.anim> [options]\n"
        "Options:\n"
        "  --shot <path.png>   Render single frame PNG (headless)\n"
        "  --time <sec>        Time in seconds for --shot (default: midpoint)\n"
        "  --video <path.mp4>  Export full timeline MP4/WebM/MOV (headless)\n"
        "  --gif <path.gif>    Export full timeline GIF (headless)\n"
        "  --sections <dir>    Export timeline sections into directory (headless)\n"
        "  --transparent       Transparent background (for PNG/GIF/WebM/MOV)\n"
        "  --audio <path.wav>  Optional audio track for --video\n"
        "  --lowres            854x480 @ 30fps, blur=1\n"
        "  --width <px>        Override width\n"
        "  --height <px>       Override height\n"
        "  --fps <n>           Override FPS\n"
        "  --blur <n>          Override motion blur samples\n"
        "  --validate <0|1>    Enable Vulkan validation layers\n"
        "  --watch             Enable hot reloading on file change\n"
        "  --help, -h          Show this help\n",
        argv0);
}

static bool parse_args(int argc, char **argv, Args *a)
{
    memset(a, 0, sizeof(Args));
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { print_usage(argv[0]); return false; }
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
        else if (strcmp(argv[i], "--watch") == 0)                     a->watch_mode = true;
        else if (argv[i][0] != '-' && !a->script_path)                a->script_path = argv[i];
        else { print_usage(argv[0]); return false; }
    }
    if (!a->script_path) { print_usage(argv[0]); return false; }
    return true;
}

/* -------------------------------------------------------------------------- */
/* Hot reload state                                                          */
/* -------------------------------------------------------------------------- */

typedef struct {
    AnimScene    *scene;
    AnimTimeline *tl;
    AnimScript   *sc;
    AnimScriptOpts sopts;
    AnimRenderOpts opts;
    Platform     *platform;
    Gpu          *gpu;
    AnimRenderer *ren;
    int           inotify_fd;
    int           watch_fd;
    const char   *script_path;
    bool          running;
    bool          needs_reload;
    float         last_shot_time;
} HotState;

static void destroy_hot_state(HotState *hs)
{
    if (hs->ren)  anim_renderer_destroy(hs->ren);
    if (hs->gpu)  { gpu_wait_idle(hs->gpu); gpu_destroy(hs->gpu); }
    if (hs->platform) platform_destroy(hs->platform);
    if (hs->sc)   anim_script_destroy(hs->sc);
    if (hs->tl)   anim_timeline_destroy(hs->tl);
    if (hs->scene) anim_scene_destroy(hs->scene);
    if (hs->inotify_fd >= 0) close(hs->inotify_fd);
    memset(hs, 0, sizeof(HotState));
}

static bool setup_watch(HotState *hs)
{
    hs->inotify_fd = inotify_init1(IN_NONBLOCK);
    if (hs->inotify_fd < 0) { log_error("inotify_init failed: %s", strerror(errno)); return false; }
    
    hs->watch_fd = inotify_add_watch(hs->inotify_fd, hs->script_path, IN_MODIFY | IN_CLOSE_WRITE);
    if (hs->watch_fd < 0) { log_error("inotify_add_watch failed: %s", strerror(errno)); return false; }
    
    return true;
}

static bool check_reload(HotState *hs)
{
    char buf[EVENT_BUF_LEN];
    ssize_t len = read(hs->inotify_fd, buf, sizeof(buf));
    if (len <= 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK) return false;
        return false;
    }
    
    for (char *p = buf; p < buf + len; ) {
        struct inotify_event *ev = (struct inotify_event *)p;
        if (ev->mask & (IN_MODIFY | IN_CLOSE_WRITE)) {
            log_info("File changed: %s", hs->script_path);
            hs->needs_reload = true;
        }
        p += sizeof(struct inotify_event) + ev->len;
    }
    return hs->needs_reload;
}

static bool reload_script(HotState *hs, Args *a)
{
    log_info("Reloading script...");
    
    // Destroy old script but keep scene/timeline/renderer
    anim_script_destroy(hs->sc);
    hs->sc = anim_script_create();
    
    if (!anim_script_exec_file(hs->sc, hs->scene, hs->tl, hs->script_path, &hs->sopts)) {
        fprintf(stderr, "DSL Error: %s\n", anim_script_error(hs->sc));
        return false;
    }
    
    // Update render options from script
    hs->opts = hs->sopts.render;
    if (a->lowres) { hs->opts.width = 854u; hs->opts.height = 480u; hs->opts.fps = 30u; hs->opts.motion_blur_samples = 1u; }
    if (a->ovr_w > 0u)    hs->opts.width  = a->ovr_w;
    if (a->ovr_h > 0u)    hs->opts.height = a->ovr_h;
    if (a->ovr_fps > 0u)  hs->opts.fps    = a->ovr_fps;
    if (a->ovr_blur > 0u) hs->opts.motion_blur_samples = a->ovr_blur;
    if (a->transparent)   hs->opts.transparent_bg = true;
    
    log_info("Reloaded: duration = %.2f s", (double)anim_timeline_duration(hs->tl));
    hs->needs_reload = false;
    return true;
}

static bool init_hot_state(HotState *hs, Args *a)
{
    memset(hs, 0, sizeof(HotState));
    hs->script_path = a->script_path;
    hs->last_shot_time = a->shot_time;
    hs->inotify_fd = -1;
    
    hs->scene = anim_scene_create();
    hs->tl    = anim_timeline_create();
    hs->sc    = anim_script_create();
    
    if (!anim_script_exec_file(hs->sc, hs->scene, hs->tl, a->script_path, &hs->sopts)) {
        fprintf(stderr, "DSL Error: %s\n", anim_script_error(hs->sc));
        return false;
    }
    
    hs->opts = hs->sopts.render;
    if (a->lowres) { hs->opts.width = 854u; hs->opts.height = 480u; hs->opts.fps = 30u; hs->opts.motion_blur_samples = 1u; }
    if (a->ovr_w > 0u)    hs->opts.width  = a->ovr_w;
    if (a->ovr_h > 0u)    hs->opts.height = a->ovr_h;
    if (a->ovr_fps > 0u)  hs->opts.fps    = a->ovr_fps;
    if (a->ovr_blur > 0u) hs->opts.motion_blur_samples = a->ovr_blur;
    if (a->transparent)   hs->opts.transparent_bg = true;
    
    log_info("Loaded '%s': duration = %.2f s (%ux%u @ %u fps)",
             a->script_path, (double)anim_timeline_duration(hs->tl), hs->opts.width, hs->opts.height, hs->opts.fps);
    
    hs->platform = platform_create(&(PlatformDesc){
        .title    = a->script_path,
        .width    = hs->opts.width,
        .height   = hs->opts.height,
        .headless = (a->shot_path || a->video_path || a->gif_path || a->sections_dir),
    });
    hs->gpu = gpu_create(&(GpuDesc){
        .name                 = "anim_dsl_hot",
        .width                = hs->opts.width,
        .height               = hs->opts.height,
        .enable_validation    = a->validate,
        .size_of_cpu_pool     = MU_MB(32),
        .size_of_gpu_pool     = MU_MB(32),
        .size_of_staging_pool = MU_MB(48),
        .vsync                = true,
    });
    if (!a->shot_path && !a->video_path && !a->gif_path && !a->sections_dir)
        gpu_set_surface(hs->gpu, platform_create_surface(hs->platform, gpu_raw_instance(hs->gpu)));
    
    hs->ren = anim_renderer_create(hs->gpu, hs->opts.width, hs->opts.height);
    
    if (a->watch_mode) setup_watch(hs);
    
    return true;
}

/* -------------------------------------------------------------------------- */
/* Interactive loop with hot reload                                           */
/* -------------------------------------------------------------------------- */

static void run_interactive_hot(HotState *hs, Args *a)
{
    // Key handling for 'r' to force reload
    Platform *p = hs->platform;
    Gpu *g = hs->gpu;
    
    log_info("Interactive mode - press 'r' to reload, 'q'/ESC to quit");
    
    double last_time = platform_time(p);
    double accumulator = 0.0;
    const double dt = 1.0 / hs->opts.fps;
    
    while (!platform_should_close(p) && hs->running)
    {
        double now = platform_time(p);
        double frame_dt = now - last_time;
        last_time = now;
        accumulator += frame_dt;
        
        platform_poll_events(p);
        
        // Check for 'r' key to force reload
        if (platform_key_pressed(p, 'R')) {
            hs->needs_reload = true;
        }
        
        // Check file watcher
        if (hs->watch_mode && check_reload(hs)) {
            if (!reload_script(hs, a)) {
                log_error("Reload failed, keeping previous version");
            }
        }
        
        // Fixed timestep simulation
        while (accumulator >= dt) {
            anim_scene_step_updaters(hs->scene, dt, dt);
            accumulator -= dt;
        }
        
        // Render frame
        anim_renderer_begin(hs->ren, hs->scene, &hs->opts);
        anim_renderer_draw_timeline(hs->ren, hs->tl, hs->scene, &hs->opts);
        anim_renderer_end(hs->ren);
        
        gpu_present(g);
        gpu_wait_frame(g);
    }
}

/* -------------------------------------------------------------------------- */

int main(int argc, char **argv)
{
    Args a;
    if (!parse_args(argc, argv, &a)) return 1;
    
    HotState hs;
    if (!init_hot_state(&hs, &a)) return 1;
    
    int rc = 0;
    
    if (a.shot_path)
    {
        float t = (a.shot_time >= 0.0f) ? a.shot_time : 0.5f * anim_timeline_duration(hs.tl);
        anim_seek(hs.tl, hs.scene, t);
        if (!anim_export_png(hs.ren, hs.scene, &hs.opts, a.shot_path)) rc = 1;
    }
    else if (a.video_path)
    {
        if (!anim_export_video(hs.ren, hs.tl, hs.scene, &hs.opts, a.video_path, a.audio_path)) rc = 1;
    }
    else if (a.gif_path)
    {
        if (!anim_export_gif(hs.ren, hs.tl, hs.scene, &hs.opts, a.gif_path)) rc = 1;
    }
    else if (a.sections_dir)
    {
        if (!anim_export_sections(hs.ren, hs.tl, hs.scene, &hs.opts, a.sections_dir)) rc = 1;
    }
    else
    {
        hs.running = true;
        run_interactive_hot(&hs, &a);
    }
    
    gpu_wait_idle(hs.gpu);
    if (gpu_error(hs.gpu)[0] != '\0') { log_error("Vulkan error: %s", gpu_error(hs.gpu)); rc = 1; }
    
    destroy_hot_state(&hs);
    return rc;
}