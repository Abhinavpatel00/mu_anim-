/* CPU-only microbenchmark of repeated seeks with a reactive vector tuple. */
#include "anim.h"
#include "anim_script.h"
#include <stdio.h>
#include <sys/resource.h>
#include <time.h>

static double seconds(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
int main(void)
{
    const char *src = "x := 0\na = dot()\na.pos := (x, 0)\nshow(a)\nplay(1s, linear) { x -> 2 }\n";
    AnimScene *s = anim_scene_create();
    AnimTimeline *tl = anim_timeline_create();
    AnimScript *sc = anim_script_create();
    struct rusage usage;
    double start, elapsed;
    if (!anim_script_exec_string(sc, s, tl, src, "bench.anim", NULL)) {
        fprintf(stderr, "%s\n", anim_script_error(sc));
        anim_script_destroy(sc); anim_timeline_destroy(tl); anim_scene_destroy(s); return 1;
    }
    start = seconds();
    for (unsigned i = 0; i < 100000u; ++i)
        anim_seek(tl, s, (float)(i % 1000u) / 1000.0f);
    elapsed = seconds() - start;
    getrusage(RUSAGE_SELF, &usage);
    printf("100000 seeks: %.3f s; peak RSS: %ld (KiB on Linux, bytes on macOS)\n", elapsed, usage.ru_maxrss);
    anim_script_destroy(sc); anim_timeline_destroy(tl); anim_scene_destroy(s);
    return 0;
}
