/*
 * hot_common.h — shared hot-reload helpers for the mu_anim DSL runners.
 *
 * HotWatcher watches a .anim script and raises a flag the moment it changes on
 * disk. It is deliberately belt-and-suspenders:
 *
 *   1. inotify on the *containing directory* (not the file). Editors that do an
 *      atomic save (vim, gedit, VS Code, …) write to a temp file and rename it
 *      over the original, which replaces the inode; a watch on the file itself
 *      would then silently stop firing. Watching the directory catches the
 *      IN_MOVED_TO / IN_CLOSE_WRITE that the rename produces.
 *   2. A periodic mtime poll as a fallback for network filesystems and any event
 *      that inotify manages to miss.
 *
 * It also arms SIGUSR1 so `kill -USR1 <pid>` forces a reload.
 */
#ifndef MU_ANIM_HOT_COMMON_H
#define MU_ANIM_HOT_COMMON_H

#include <signal.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HotWatcher HotWatcher;

/* Start watching `script_path`. `*flag` is set to a non-zero value whenever the
 * file changes (or SIGUSR1 arrives). Returns NULL on allocation failure. */
HotWatcher *hot_watcher_start(const char *script_path, volatile sig_atomic_t *flag);

/* Stop the watcher thread and free its resources. Safe to call with NULL. */
void        hot_watcher_stop(HotWatcher *w);

/* Shared entry point for the `anim_dsl_hot` and `anim_dsl_watch` binaries:
 * parses arguments, builds the scene/timeline/renderer, and either exports a
 * frame/video or runs the interactive hot-reloading preview. */
int         anim_dsl_hot_run(int argc, char **argv);

#ifdef __cplusplus
}
#endif

#endif /* MU_ANIM_HOT_COMMON_H */
