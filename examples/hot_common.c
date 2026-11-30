/* Shared CLI driver for anim_dsl_hot and anim_dsl_watch. */
#include "hot_common.h"

#include "third_party/mugfx/desktop/external/mu_lib/mu/mu_macros.h"
#include "third_party/mugfx/desktop/external/mu_lib/mu/mu_log.h"
#include "third_party/mugfx/desktop/platform.h"
#include "third_party/mugfx/desktop/vk.h"
#include "../anim.h"
#include "../anim_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <sys/stat.h>
#include <errno.h>

/* ========================================================================== */
/* Shared CLI driver (anim_dsl_hot / anim_dsl_watch)                          */
/* ========================================================================== */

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
    a->shot_time = -1.0f;
    for (int i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { print_usage(argv[0]); return false; }
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc)        a->shot_path = argv[++i];
        else if (strcmp(argv[i], "--video") == 0 && i + 1 < argc)       a->video_path = argv[++i];
        else if (strcmp(argv[i], "--gif") == 0 && i + 1 < argc)         a->gif_path = argv[++i];
        else if (strcmp(argv[i], "--sections") == 0 && i + 1 < argc)    a->sections_dir = argv[++i];
        else if (strcmp(argv[i], "--transparent") == 0)                 a->transparent = true;
        else if (strcmp(argv[i], "--audio") == 0 && i + 1 < argc)       a->audio_path = argv[++i];
        else if ((strcmp(argv[i], "--time") == 0 || strcmp(argv[i], "--t") == 0) && i + 1 < argc)
            a->shot_time = (float)atof(argv[++i]);
        else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc)       a->ovr_w = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc)      a->ovr_h = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc)         a->ovr_fps = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--blur") == 0 && i + 1 < argc)        a->ovr_blur = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--lowres") == 0)                      a->lowres = true;
        else if (strcmp(argv[i], "--validate") == 0 && i + 1 < argc)    a->validate = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--watch") == 0)                       a->watch_mode = true;
        else if (argv[i][0] != '-' && !a->script_path)                  a->script_path = argv[i];
        else { print_usage(argv[0]); return false; }
    }
    if (!a->script_path) { print_usage(argv[0]); return false; }
    return true;
}

typedef struct {
    AnimScene    *scene;
    AnimTimeline *tl;
    AnimScript   *sc;
    AnimScriptOpts sopts;
    AnimRenderOpts opts;
    Platform     *platform;
    Gpu          *gpu;
    AnimRenderer *ren;
    const char   *script_path;
    float         last_shot_time;
    bool          running;
} HotState;

static void destroy_hot_state(HotState *hs)
{
    if (hs->gpu)  gpu_wait_idle(hs->gpu);
    if (hs->ren)  anim_renderer_destroy(hs->ren);
    if (hs->gpu)  gpu_destroy(hs->gpu);
    if (hs->platform) platform_destroy(hs->platform);
    if (hs->sc)   anim_script_destroy(hs->sc);
    if (hs->tl)   anim_timeline_destroy(hs->tl);
    if (hs->scene) anim_scene_destroy(hs->scene);
    memset(hs, 0, sizeof(HotState));
}

static bool init_hot_state(HotState *hs, Args *a)
{
    memset(hs, 0, sizeof(HotState));
    hs->script_path     = a->script_path;
    hs->last_shot_time = a->shot_time;

    hs->scene = anim_scene_create();
    hs->tl    = anim_timeline_create();
    hs->sc    = anim_script_create();
    if (!hs->scene || !hs->tl || !hs->sc) {
        fprintf(stderr, "Out of memory allocating scene/timeline/script\n");
        return false;
    }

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
             a->script_path, (double)anim_timeline_duration(hs->tl),
             hs->opts.width, hs->opts.height, hs->opts.fps);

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
    return true;
}

int anim_dsl_hot_run(int argc, char **argv)
{
    Args a;
    if (!parse_args(argc, argv, &a)) return 1;

    HotState hs;
    if (!init_hot_state(&hs, &a)) { destroy_hot_state(&hs); return 1; }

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
        HotWatcher *w = a.watch_mode ? hot_watcher_start(a.script_path) : NULL;
        if (a.watch_mode && !w) {
            fprintf(stderr, "Cannot start file watcher for %s\n", a.script_path);
            destroy_hot_state(&hs);
            return 1;
        }

        if (a.watch_mode)
            log_info("Hot reload: edit '%s' and save, press 'R', or `kill -USR1 %d`",
                     a.script_path, (int)getpid());

        hs.running = true;
        anim_run_interactive_hot(hs.platform, hs.gpu, hs.ren,
                                &hs.tl, &hs.scene, &hs.sc,
                                &hs.sopts, hs.opts, a.script_path,
                                w ? hot_watcher_poll : NULL, w,
                                ((a.lowres || a.ovr_fps) ? ANIM_HOT_OVERRIDE_FPS : 0u) |
                                ((a.lowres || a.ovr_blur) ? ANIM_HOT_OVERRIDE_BLUR : 0u) |
                                (a.transparent ? ANIM_HOT_OVERRIDE_TRANSPARENT : 0u));

        if (w) hot_watcher_stop(w);
    }

    gpu_wait_idle(hs.gpu);
    if (gpu_error(hs.gpu)[0] != '\0') { log_error("Vulkan error: %s", gpu_error(hs.gpu)); rc = 1; }

    destroy_hot_state(&hs);
    return rc;
}
