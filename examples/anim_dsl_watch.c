/*
 * anim_dsl_watch.c — in-process hot reload for mu_anim DSL.
 *
 * Keeps Platform, Gpu and AnimRenderer alive across reloads; only the parsed
 * script/scene/timeline are swapped. Behaviour is identical to anim_dsl_hot:
 *
 *   ./anim_dsl_watch script.anim --watch
 *
 * Reloads on file save, 'R' in the window, or `kill -USR1 <pid>`.
 *
 * The actual implementation lives in hot_common.c (anim_dsl_hot_run).
 */
#include "hot_common.h"

int main(int argc, char **argv)
{
    return anim_dsl_hot_run(argc, argv);
}
