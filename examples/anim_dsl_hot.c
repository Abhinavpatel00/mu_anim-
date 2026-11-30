/*
 * anim_dsl_hot.c — anim_dsl with real hot reloading.
 *
 *   ./build/bin/anim_dsl_hot script.anim --watch            interactive, live-reloads on save
 *   ./build/bin/anim_dsl_hot script.anim --watch --shot o.png --time 2.5
 *   ./build/bin/anim_dsl_hot script.anim --watch --video o.mp4
 *
 * Reloads are triggered by: saving the file (robust to atomic-rename editors),
 * pressing 'R' in the window, or `kill -USR1 <pid>`. The GPU context, window and
 * camera are preserved across reloads; a parse error keeps the last good frame.
 *
 * The actual implementation lives in hot_common.c (anim_dsl_hot_run).
 */
#include "hot_common.h"

int main(int argc, char **argv)
{
    return anim_dsl_hot_run(argc, argv);
}
