/*
 * examples/anim_dsl_cli.c — Standalone CLI runner for mu_anim (.anim) DSL scripts.
 *
 * Usage:
 *   ./build/bin/anim_dsl script.anim                       (interactive window)
 *   ./build/bin/anim_dsl script.anim --shot out.png --time 2.5
 *   ./build/bin/anim_dsl script.anim --lowres --video out.mp4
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
        "  --check-layout      CPU-only overlap/out-of-frame check (no GPU)\n"
        "  --samples <n>       Number of timestamps for --check-layout (default: 5)\n"
        "  --margin <f>        Safe-frame margin for --check-layout (default: 0.25)\n"
        "  --json              Emit JSON report for --check-layout\n"
        "  --lint              CPU-only AST/scene lint with fix hints\n"
        "  --sheet <CxR> <png> Render storyboard contact sheet PNG with timestamps\n"
        "  --hash <t1,t2,...>  Print JSON frame hashes for regression baseline\n"
        "  --diff <base.json>  Compare rendered frame hashes vs baseline JSON\n",
        argv0);
}

int main(int argc, char **argv)
{
    const char    *script_path = NULL;
    const char    *shot_path     = NULL;
    const char    *video_path    = NULL;
    const char    *gif_path      = NULL;
    const char    *sections_dir  = NULL;
    const char    *audio_path    = NULL;
    const char    *sheet_spec    = NULL;
    const char    *sheet_path    = NULL;
    const char    *hash_times    = NULL;
    const char    *diff_path     = NULL;
    float          shot_time     = -1.0f;
    uint32_t       ovr_w         = 0u;
    uint32_t       ovr_h         = 0u;
    uint32_t       ovr_fps       = 0u;
    uint32_t       ovr_blur      = 0u;
    bool           lowres        = false;
    bool           transparent   = false;
    bool           validate      = false;
    bool           check_layout  = false;
    bool           lint_mode     = false;
    bool           json_out      = false;
    uint32_t       samples       = 5u;
    float          margin        = 0.25f;
    int            i, rc = 0;

    AnimScene     *scene;
    AnimTimeline  *tl;
    AnimScript    *sc;
    AnimScriptOpts sopts;
    AnimRenderOpts opts;
    Platform      *platform;
    Gpu           *gpu;
    AnimRenderer  *ren;

    for (i = 1; i < argc; ++i)
    {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0)
        {
            print_usage(argv[0]);
            return 0;
        }
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc)     shot_path    = argv[++i];
        else if (strcmp(argv[i], "--video") == 0 && i + 1 < argc)    video_path   = argv[++i];
        else if (strcmp(argv[i], "--gif") == 0 && i + 1 < argc)      gif_path     = argv[++i];
        else if (strcmp(argv[i], "--sections") == 0 && i + 1 < argc) sections_dir = argv[++i];
        else if (strcmp(argv[i], "--transparent") == 0)              transparent  = true;
        else if (strcmp(argv[i], "--audio") == 0 && i + 1 < argc)    audio_path   = argv[++i];
        else if ((strcmp(argv[i], "--time") == 0 || strcmp(argv[i], "--t") == 0) && i + 1 < argc)
            shot_time = (float)atof(argv[++i]);
        else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc)    ovr_w      = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc)   ovr_h      = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--fps") == 0 && i + 1 < argc)      ovr_fps    = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--blur") == 0 && i + 1 < argc)     ovr_blur   = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--lowres") == 0)                   lowres     = true;
        else if (strcmp(argv[i], "--validate") == 0 && i + 1 < argc) validate   = atoi(argv[++i]) != 0;
        else if (strcmp(argv[i], "--check-layout") == 0)             check_layout = true;
        else if (strcmp(argv[i], "--lint") == 0)                     lint_mode    = true;
        else if (strcmp(argv[i], "--sheet") == 0 && i + 2 < argc)    { sheet_spec = argv[++i]; sheet_path = argv[++i]; }
        else if (strcmp(argv[i], "--hash") == 0 && i + 1 < argc)     hash_times   = argv[++i];
        else if (strcmp(argv[i], "--diff") == 0 && i + 1 < argc)     diff_path    = argv[++i];
        else if (strcmp(argv[i], "--samples") == 0 && i + 1 < argc)  samples      = (uint32_t)atoi(argv[++i]);
        else if (strcmp(argv[i], "--margin") == 0 && i + 1 < argc)   margin       = (float)atof(argv[++i]);
        else if (strcmp(argv[i], "--json") == 0)                     json_out     = true;
        else if (argv[i][0] != '-' && !script_path)                  script_path = argv[i];
    }

    if (!script_path)
    {
        print_usage(argv[0]);
        return 1;
    }

    if (lint_mode)
    {
        AnimLintReport lrep;
        bool           ok = anim_script_lint_file(script_path, margin, &lrep);
        uint32_t       li;
        if (json_out)
        {
            printf("{\"script\":\"%s\",\"ok\":%s,\"errors\":%u,\"warnings\":%u,\"issues\":[",
                   script_path, ok ? "true" : "false", lrep.error_count, lrep.warn_count);
            for (li = 0u; li < lrep.count; ++li)
            {
                const AnimLintIssue *it = &lrep.issues[li];
                if (li > 0u) putchar(',');
                printf("{\"severity\":\"%s\",\"code\":\"%s\",\"line\":%d,\"message\":\"%s\",\"fix\":\"%s\"}",
                       it->severity, it->code, it->line, it->message, it->fix);
            }
            printf("]}\n");
        }
        else if (lrep.count == 0u)
        {
            printf("LINT OK (%s)\n", script_path);
        }
        else
        {
            for (li = 0u; li < lrep.count; ++li)
            {
                const AnimLintIssue *it = &lrep.issues[li];
                printf("%s:%d: [%s %s] %s\n  fix: %s\n",
                       script_path, it->line, it->severity, it->code, it->message, it->fix);
            }
        }
        anim_lint_report_free(&lrep);
        return ok ? 0 : 1;
    }

    scene = anim_scene_create();
    tl    = anim_timeline_create();
    sc    = anim_script_create();
    if (!anim_script_exec_file(sc, scene, tl, script_path, &sopts))
    {
        fprintf(stderr, "DSL Error: %s\n", anim_script_error(sc));
        anim_script_destroy(sc);
        anim_timeline_destroy(tl);
        anim_scene_destroy(scene);
        return 1;
    }

    opts = sopts.render;
    if (lowres) { opts.width = 854u; opts.height = 480u; opts.fps = 30u; opts.motion_blur_samples = 1u; }
    if (ovr_w > 0u)    opts.width  = ovr_w;
    if (ovr_h > 0u)    opts.height = ovr_h;
    if (ovr_fps > 0u)  opts.fps    = ovr_fps;
    if (ovr_blur > 0u) opts.motion_blur_samples = ovr_blur;
    if (transparent)   opts.transparent_bg = true;

    if (check_layout)
    {
        float    dur   = anim_timeline_duration(tl);
        uint32_t n_pts = (shot_time >= 0.0f) ? 1u : (dur > 1e-4f ? (samples > 0u ? samples : 5u) : 1u);
        uint32_t s_i;
        uint32_t total_overlaps = 0u, total_oof = 0u, total_degen = 0u;
        bool     all_ok = true;

        if (ovr_w > 0u && ovr_h > 0u)
            anim_scene_set_aspect(scene, (float)ovr_w / (float)ovr_h);
        if (json_out)
            printf("{\"script\":\"%s\",\"duration\":%.4f,\"margin\":%.3f,\"samples\":[",
                   script_path, (double)dur, (double)margin);
        for (s_i = 0u; s_i < n_pts; ++s_i)
        {
            float            t = (shot_time >= 0.0f) ? shot_time :
                                 (n_pts > 1u ? dur * ((float)s_i / (float)(n_pts - 1u)) : 0.0f);
            AnimLayoutReport rep;
            bool             ok;
            uint32_t         k;

            anim_seek(tl, scene, t);
            ok = anim_layout_check(scene, margin, &rep);
            if (!ok) all_ok = false;
            total_overlaps += rep.overlap_count;
            total_oof      += rep.out_of_frame_count;
            total_degen    += rep.degenerate_count;

            if (json_out)
            {
                if (s_i > 0u) putchar(',');
                printf("{\"time\":%.4f,\"checked\":%u,\"ok\":%s,\"issues\":[",
                       (double)t, rep.checked_count, ok ? "true" : "false");
                for (k = 0u; k < rep.issue_count; ++k)
                {
                    const AnimLayoutIssue *iss = &rep.issues[k];
                    const char *kn = iss->kind == ANIM_LAYOUT_OVERLAP ? "overlap" :
                                     iss->kind == ANIM_LAYOUT_OUT_OF_FRAME ? "out_of_frame" : "degenerate";
                    if (k > 0u) putchar(',');
                    printf("{\"kind\":\"%s\",\"a\":%u,\"b\":%u,\"tag_a\":\"%s\",\"tag_b\":\"%s\",\"amount\":%.4f}",
                           kn, iss->a.index, iss->b.index, iss->tag_a, iss->tag_b, (double)iss->amount);
                }
                printf("]}");
            }
            else if (!ok || rep.degenerate_count > 0u)
            {
                printf("[t=%.2fs] checked=%u overlaps=%u out_of_frame=%u degenerate=%u\n",
                       (double)t, rep.checked_count, rep.overlap_count, rep.out_of_frame_count, rep.degenerate_count);
                for (k = 0u; k < rep.issue_count; ++k)
                {
                    const AnimLayoutIssue *iss = &rep.issues[k];
                    if (iss->kind == ANIM_LAYOUT_OVERLAP)
                        printf("  OVERLAP      id=%u('%s') <-> id=%u('%s') depth=%.3f\n",
                               iss->a.index, iss->tag_a, iss->b.index, iss->tag_b, (double)iss->amount);
                    else if (iss->kind == ANIM_LAYOUT_OUT_OF_FRAME)
                        printf("  OUT_OF_FRAME id=%u('%s') by=%.3f\n",
                               iss->a.index, iss->tag_a, (double)iss->amount);
                    else
                        printf("  DEGENERATE   id=%u('%s')\n", iss->a.index, iss->tag_a);
                }
            }
            anim_layout_report_free(&rep);
        }
        if (json_out)
            printf("],\"ok\":%s,\"overlaps\":%u,\"out_of_frame\":%u,\"degenerate\":%u}\n",
                   all_ok ? "true" : "false", total_overlaps, total_oof, total_degen);
        else if (all_ok)
            printf("LAYOUT OK (%u samples, margin=%.2f, degenerate=%u)\n", n_pts, (double)margin, total_degen);

        anim_script_destroy(sc);
        anim_timeline_destroy(tl);
        anim_scene_destroy(scene);
        return all_ok ? 0 : 1;
    }

    log_info("Loaded '%s': duration = %.2f s (%ux%u @ %u fps)",
             script_path, (double)anim_timeline_duration(tl), opts.width, opts.height, opts.fps);

    platform = platform_create(&(PlatformDesc){
        .title    = script_path,
        .width    = opts.width,
        .height   = opts.height,
        .headless = (shot_path != NULL || video_path != NULL || gif_path != NULL || sections_dir != NULL ||
                     sheet_path != NULL || hash_times != NULL || diff_path != NULL),
    });
    gpu = gpu_create(&(GpuDesc){
        .name                 = "anim_dsl",
        .width                = opts.width,
        .height               = opts.height,
        .enable_validation    = validate,
        .size_of_cpu_pool     = MU_MB(32),
        .size_of_gpu_pool     = MU_MB(32),
        .size_of_staging_pool = MU_MB(48),
        .vsync                = true,
    });
    if (!shot_path && !video_path && !gif_path && !sections_dir && !sheet_path && !hash_times && !diff_path)
        gpu_set_surface(gpu, platform_create_surface(platform, gpu_raw_instance(gpu)));

    ren = anim_renderer_create(gpu, opts.width, opts.height);

    if (shot_path)
    {
        float t = (shot_time >= 0.0f) ? shot_time : 0.5f * anim_timeline_duration(tl);
        anim_seek(tl, scene, t);
        if (!anim_export_png(ren, scene, &opts, shot_path)) rc = 1;
    }
    else if (video_path)
    {
        if (!anim_export_video(ren, tl, scene, &opts, video_path, audio_path)) rc = 1;
    }
    else if (gif_path)
    {
        if (!anim_export_gif(ren, tl, scene, &opts, gif_path)) rc = 1;
    }
    else if (sheet_path)
    {
        uint32_t scols = 4u, srows = 3u;
        if (sheet_spec)
            sscanf(sheet_spec, "%ux%u", &scols, &srows);
        if (!anim_export_contact_sheet(ren, tl, scene, &opts, scols, srows, sheet_path)) rc = 1;
    }
    else if (hash_times || diff_path)
    {
        if (hash_times)
        {
            const char *p = hash_times;
            int         idx = 0;
            printf("{\"script\":\"%s\",\"frames\":[", script_path);
            while (*p)
            {
                char    *end = NULL;
                float    tv  = (float)strtod(p, &end);
                uint64_t hv;
                if (end == p) break;
                hv = anim_frame_hash(ren, tl, scene, &opts, tv);
                if (idx++ > 0) putchar(',');
                printf("{\"time\":%.4f,\"hash\":\"%016llx\"}", (double)tv, (unsigned long long)hv);
                p = end;
                while (*p == ',' || *p == ' ') p++;
            }
            printf("]}\n");
        }
        else
        {
            FILE *bf = fopen(diff_path, "r");
            if (!bf)
            {
                fprintf(stderr, "Cannot open baseline '%s'\n", diff_path);
                rc = 1;
            }
            else
            {
                char     buf[16384];
                size_t   nr = fread(buf, 1u, sizeof buf - 1u, bf);
                const char *p = buf;
                uint32_t mismatches = 0u, checked = 0u;
                fclose(bf);
                buf[nr] = '\0';
                while ((p = strstr(p, "\"time\"")) != NULL)
                {
                    float    tv = 0.0f;
                    char     exp[32] = { 0 };
                    char     got[32] = { 0 };
                    const char *tp = strchr(p, ':');
                    const char *hp = strstr(p, "\"hash\"");
                    if (!tp || !hp) break;
                    tv = (float)atof(tp + 1);
                    hp = strchr(hp, ':');
                    if (!hp) break;
                    hp = strchr(hp, '"');
                    if (!hp) break;
                    snprintf(exp, sizeof exp, "%.16s", hp + 1);
                    snprintf(got, sizeof got, "%016llx", (unsigned long long)anim_frame_hash(ren, tl, scene, &opts, tv));
                    checked++;
                    if (strcmp(exp, got) != 0)
                    {
                        printf("DIFF t=%.4fs expected=%s got=%s\n", (double)tv, exp, got);
                        mismatches++;
                    }
                    p = hp + 1;
                }
                if (checked == 0u)
                {
                    fprintf(stderr, "No frames parsed from baseline '%s'\n", diff_path);
                    rc = 1;
                }
                else if (mismatches == 0u)
                    printf("DIFF OK (%u frames match baseline)\n", checked);
                else
                    rc = 1;
            }
        }
    }
    else if (sections_dir)
    {
        if (!anim_export_sections(ren, tl, scene, &opts, sections_dir)) rc = 1;
    }
    else
    {
        anim_run_interactive(platform, gpu, ren, tl, scene, opts);
    }

    gpu_wait_idle(gpu);
    if (gpu_error(gpu)[0] != '\0')
    {
        log_error("Vulkan error: %s", gpu_error(gpu));
        rc = 1;
    }

    anim_renderer_destroy(ren);
    gpu_destroy(gpu);
    platform_destroy(platform);
    anim_script_destroy(sc);
    anim_timeline_destroy(tl);
    anim_scene_destroy(scene);
    return rc;
}
