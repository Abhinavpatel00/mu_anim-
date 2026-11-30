/*
 * tests/bench_snapshot.c — measured snapshot storage / restore / seek costs.
 *
 * This is intentionally a benchmark, not a unit test: it prints RSS, clone and
 * restore timings, and random-seek latency for a representative scene.  Run
 * with `make bench` (or `make bench_snapshot && ./build/tests/bench_snapshot`).
 */
#include "../third_party/mugfx/desktop/external/mu_lib/mu/mu_macros.h"
#include "../third_party/mugfx/desktop/vk.h"
#include "../anim.h"
#include "../anim_internal.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1.0e6;
}

static long rss_kb(void)
{
    FILE *f = fopen("/proc/self/statm", "r");
    long  total = 0, resident = 0;
    if (!f)
        return 0;
    if (fscanf(f, "%ld %ld", &total, &resident) != 2)
        resident = 0;
    fclose(f);
    return resident * (long)(sysconf(_SC_PAGESIZE) / 1024);
}

static void build_scene(AnimScene *s, uint32_t n)
{
    uint32_t i;
    for (i = 0u; i < n; ++i)
    {
        float  x = ((float)(i % 64u) - 32.0f) * 0.22f;
        float  y = ((float)(i / 64u) - 8.0f) * 0.22f;
        AnimId m = anim_circle(s, 0.08f + 0.0002f * (float)(i % 17u));
        anim_move_to(s, m, ANIM_V3(x, y, 0.0f));
        anim_set_fill(s, m, anim_hex(0x58C4DD), false);
        anim_set_stroke(s, m, anim_hex(0xFFFFFF), 1.0f, false);
        anim_add(s, m);
    }
}

static void build_timeline(AnimTimeline *tl, AnimScene *s, uint32_t steps, uint32_t mobs, AnimId *ids)
{
    uint32_t i;
    for (i = 0u; i < steps; ++i)
    {
        AnimSpec sp[4];
        uint32_t k;
        for (k = 0u; k < 4u; ++k)
        {
            AnimId m = ids[(i * 4u + k) % mobs];
            sp[k] = (i & 1u) ? anim_anim_shift(m, ANIM_V3(0.0f, 0.05f, 0.0f))
                             : anim_anim_set_opacity(m, 0.4f + 0.1f * (float)(i % 6u));
        }
        anim_play(tl, s, sp, 4u, 0.1f, ANIM_RATE_LINEAR);
    }
}

int main(int argc, char **argv)
{
    const uint32_t n_mobs  = (argc > 1) ? (uint32_t)atoi(argv[1]) : 512u;
    const uint32_t n_snaps = (argc > 2) ? (uint32_t)atoi(argv[2]) : 64u;
    const uint32_t n_steps = (argc > 3) ? (uint32_t)atoi(argv[3]) : 120u;
    AnimScene    *scene;
    AnimScene   **snaps;
    AnimId       *ids;
    uint32_t      i;
    long          rss0, rss1;
    double        t0, t1;

    scene = anim_scene_create();
    build_scene(scene, n_mobs);
    ids = (AnimId *)malloc((size_t)n_mobs * sizeof *ids);
    MU_ASSERT(ids != NULL);
    {
        uint32_t c = 0u;
        for (i = 1u; i < scene->mob_used && c < n_mobs; ++i)
            if (scene->hot[i].alive)
                ids[c++] = (AnimId){ i, scene->hot[i].gen };
    }

    rss0 = rss_kb();
    snaps = (AnimScene **)malloc((size_t)n_snaps * sizeof *snaps);
    MU_ASSERT(snaps != NULL);
    t0 = now_ms();
    for (i = 0u; i < n_snaps; ++i)
        snaps[i] = anim__snapshot_clone(scene);
    t1 = now_ms();
    rss1 = rss_kb();

    printf("== snapshot benchmark ==\n");
    printf("mobjects=%u snapshots=%u timeline_steps=%u\n", n_mobs, n_snaps, n_steps);
    printf("snapshot_clone_total_ms=%.3f per_snapshot_us=%.1f\n",
           t1 - t0, (t1 - t0) * 1000.0 / (double)n_snaps);
    printf("rss_kb_before=%ld rss_kb_after=%ld rss_delta_kb=%ld per_snapshot_kb=%.1f\n",
           rss0, rss1, rss1 - rss0, (double)(rss1 - rss0) / (double)n_snaps);
    printf("snapshot_payload_bytes_hot=%zu cold=%zu cubic=%zu subpath=%zu\n",
           sizeof(VMobHot), sizeof(VMobCold), sizeof(AnimCubic), sizeof(SubpathMeta));

    t0 = now_ms();
    for (i = 0u; i < n_snaps * 64u; ++i)
        anim__snapshot_restore(scene, snaps[i % n_snaps]);
    t1 = now_ms();
    printf("restore_total_ms=%.3f per_restore_us=%.2f\n",
           t1 - t0, (t1 - t0) * 1000.0 / (double)(n_snaps * 64u));

    for (i = 0u; i < n_snaps; ++i)
        anim__snapshot_free(snaps[i]);
    free(snaps);

    {
        AnimTimeline *tl = anim_timeline_create();
        double        dur;
        build_timeline(tl, scene, n_steps, n_mobs, ids);
        dur = anim_timeline_duration(tl);
        t0  = now_ms();
        for (i = 0u; i < 400u; ++i)
        {
            float t = dur * ((float)((i * 37u) % 400u) / 400.0f);
            anim_seek(tl, scene, t);
        }
        t1 = now_ms();
        printf("random_seek_total_ms=%.3f per_seek_us=%.1f duration_s=%.2f\n",
               t1 - t0, (t1 - t0) * 1000.0 / 400.0, (double)dur);
        printf("seek_throughput_per_sec=%.0f\n", 400.0 / ((t1 - t0) / 1000.0));
        anim_timeline_destroy(tl);
    }

    free(ids);
    anim_scene_destroy(scene);

    /* Reveal cost guard: a plain create() must not pay for advanced reveal
     * layers.  Both scenes animate the same number of circles; the second adds
     * a three-layer compose() (path + fade + wavefront mask). */
    {
        const uint32_t n = 64u;
        AnimScene      *plain = anim_scene_create();
        AnimScene      *rich  = anim_scene_create();
        AnimTimeline   *t1tl  = anim_timeline_create();
        AnimTimeline   *t2tl  = anim_timeline_create();
        AnimSpec        s1[64], s2[64];
        AnimReveal      layers[3];
        uint32_t        k;
        double          plain_us, rich_us;

        layers[0] = anim_reveal_default(ANIM_REVEAL_KIND_PATH);
        layers[0].channels = ANIM_REVEAL_CHANNEL_STROKE;
        layers[1] = anim_reveal_default(ANIM_REVEAL_KIND_FILL_FADE);
        layers[1].channels = ANIM_REVEAL_CHANNEL_FILL;
        layers[1].start    = 0.35f;
        layers[2] = anim_reveal_default(ANIM_REVEAL_KIND_WAVEFRONT);
        layers[2].channels = ANIM_REVEAL_CHANNEL_FILL;

        for (k = 0u; k < n; ++k)
        {
            AnimId a = anim_circle(plain, 0.2f);
            AnimId b = anim_circle(rich, 0.2f);
            anim_move_to(plain, a, ANIM_V3((float)k * 0.05f - 1.6f, 0.0f, 0.0f));
            anim_move_to(rich, b, ANIM_V3((float)k * 0.05f - 1.6f, 0.0f, 0.0f));
            anim_set_fill(plain, a, anim_hex(0x58C4DD), false);
            anim_set_fill(rich, b, anim_hex(0x58C4DD), false);
            anim_set_stroke(plain, a, anim_hex(0xFFFFFF), 1.0f, false);
            anim_set_stroke(rich, b, anim_hex(0xFFFFFF), 1.0f, false);
            anim_add(plain, a);
            anim_add(rich, b);
            s1[k] = anim_anim_create(a);
            s2[k] = anim_anim_reveal_layers(b, layers, 3u);
        }
        anim_play(t1tl, plain, s1, n, 2.0f, ANIM_RATE_LINEAR);
        anim_play(t2tl, rich, s2, n, 2.0f, ANIM_RATE_LINEAR);

        t0 = now_ms();
        for (k = 0u; k < 600u; ++k)
            anim_seek(t1tl, plain, 2.0f * ((float)((k * 29u) % 600u) / 600.0f));
        t1 = now_ms();
        plain_us = (t1 - t0) * 1000.0 / 600.0;

        t0 = now_ms();
        for (k = 0u; k < 600u; ++k)
            anim_seek(t2tl, rich, 2.0f * ((float)((k * 29u) % 600u) / 600.0f));
        t1 = now_ms();
        rich_us = (t1 - t0) * 1000.0 / 600.0;

        printf("reveal_seek_us create=%.2f compose3=%.2f overhead_x=%.2f (mobs=%u)\n",
               plain_us, rich_us, rich_us / (plain_us > 1e-6 ? plain_us : 1.0), n);
        anim_timeline_destroy(t1tl);
        anim_timeline_destroy(t2tl);
        anim_scene_destroy(plain);
        anim_scene_destroy(rich);
    }

    return 0;
}
