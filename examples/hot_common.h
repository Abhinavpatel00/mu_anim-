#ifndef MU_ANIM_HOT_COMMON_H
#define MU_ANIM_HOT_COMMON_H
#ifdef __cplusplus
extern "C" {
#endif
typedef struct HotWatcher HotWatcher;
/* Poll from the window thread. Return value uses ANIM_HOT_RELOAD. */
HotWatcher *hot_watcher_start(const char *script_path);
int hot_watcher_poll(void *watcher);
void hot_watcher_stop(HotWatcher *watcher);
int anim_dsl_hot_run(int argc, char **argv);
#ifdef __cplusplus
}
#endif
#endif
