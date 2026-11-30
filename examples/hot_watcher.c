/* Main-thread file watcher: directory inotify plus content polling fallback. */
#include "hot_common.h"
#include "../anim.h"
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/inotify.h>
#endif

struct HotWatcher {
    char *path, *dir, *base;
    int fd, wd, signal_pipe[2];
    struct sigaction previous_signal;
    int signal_installed;
    uint64_t hash;
    int exists, pending;
    double last_scan, last_change;
};
/* The handler may run on any thread. Keep one pipe alive until process exit so
 * a handler already in flight can never write to a closed/reused descriptor. */
_Static_assert(ATOMIC_INT_LOCK_FREE == 2, "signal descriptor must be lock-free");
static atomic_int signal_write_fd = ATOMIC_VAR_INIT(-1);
static int shared_signal_pipe[2] = { -1, -1 };
static void on_usr1(int sig)
{
    int saved_errno = errno;
    int fd = atomic_load_explicit(&signal_write_fd, memory_order_relaxed);
    char c = 'r';
    (void)sig;
    if (fd >= 0) (void)write(fd, &c, 1);
    errno = saved_errno;
}
static double now_seconds(void)
{
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0.0;
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
/* Content hashing catches coarse timestamps, replacements and missed events. */
static uint64_t file_hash(const char *path, int *exists)
{
    FILE *f = fopen(path, "rb");
    uint64_t h = UINT64_C(14695981039346656037);
    unsigned char buf[8192];
    size_t n, i;
    if (!f) { *exists = 0; return 0; }
    while ((n = fread(buf, 1, sizeof buf, f)) != 0)
        for (i = 0; i < n; ++i) { h ^= buf[i]; h *= UINT64_C(1099511628211); }
    if (ferror(f)) { fclose(f); *exists = 0; return 0; }
    fclose(f); *exists = 1; return h;
}
static int nonblock(int fd)
{
    int f = fcntl(fd, F_GETFL, 0);
    return f >= 0 && fcntl(fd, F_SETFL, f | O_NONBLOCK) == 0 &&
           fcntl(fd, F_SETFD, FD_CLOEXEC) == 0;
}
HotWatcher *hot_watcher_start(const char *path)
{
    HotWatcher *w;
    char *slash;
    struct sigaction sa;
    if (!path || atomic_load_explicit(&signal_write_fd, memory_order_relaxed) >= 0) return NULL;
    w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->fd = w->wd = w->signal_pipe[0] = w->signal_pipe[1] = -1;
    w->path = strdup(path);
    w->dir = strdup(path);
    if (!w->path || !w->dir) goto fail;
    slash = strrchr(w->dir, '/');
    if (slash) {
        w->base = strdup(slash + 1);
        if (slash == w->dir) slash[1] = '\0'; else *slash = '\0';
    } else {
        w->base = strdup(w->dir);
        free(w->dir); w->dir = strdup(".");
    }
    if (!w->dir || !w->base || !*w->base) goto fail;
    if (shared_signal_pipe[0] < 0) {
        int p[2];
        if (pipe(p) != 0) goto fail;
        if (!nonblock(p[0]) || !nonblock(p[1])) { close(p[0]); close(p[1]); goto fail; }
        shared_signal_pipe[0] = p[0]; shared_signal_pipe[1] = p[1];
    }
    w->signal_pipe[0] = shared_signal_pipe[0]; w->signal_pipe[1] = shared_signal_pipe[1];
    { char discard[128]; while (read(w->signal_pipe[0], discard, sizeof discard) > 0) {} }
    memset(&sa, 0, sizeof sa); sa.sa_handler = on_usr1; sigemptyset(&sa.sa_mask);
    atomic_store_explicit(&signal_write_fd, w->signal_pipe[1], memory_order_relaxed);
    if (sigaction(SIGUSR1, &sa, &w->previous_signal) != 0) {
        atomic_store_explicit(&signal_write_fd, -1, memory_order_relaxed); goto fail;
    }
    w->signal_installed = 1;
#ifdef __linux__
    w->fd = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
#endif
    w->hash = file_hash(path, &w->exists);
    w->last_scan = now_seconds();
    return w;
fail:
    hot_watcher_stop(w);
    return NULL;
}
int hot_watcher_poll(void *ptr)
{
    HotWatcher *w = ptr;
    double now = now_seconds();
    int immediate = 0, changed = 0;
    char signal_buf[128];
    if (!w) return 0;
    while (read(w->signal_pipe[0], signal_buf, sizeof signal_buf) > 0) immediate = 1;
#ifdef __linux__
    if (w->fd >= 0) {
        /* Re-arm if the directory was moved/deleted and later recreated. */
        if (w->wd < 0) w->wd = inotify_add_watch(w->fd, w->dir,
            IN_MODIFY | IN_MOVED_TO | IN_CLOSE_WRITE | IN_CREATE | IN_DELETE |
            IN_DELETE_SELF | IN_MOVE_SELF);
        union { char bytes[8192]; struct inotify_event align; } buf;
        ssize_t n;
        while ((n = read(w->fd, buf.bytes, sizeof buf.bytes)) > 0) {
            size_t off = 0;
            while (off + sizeof(struct inotify_event) <= (size_t)n) {
                struct inotify_event *e = (struct inotify_event *)(void *)(buf.bytes + off);
                if (e->mask & (IN_IGNORED | IN_DELETE_SELF | IN_MOVE_SELF)) {
                    if (w->wd >= 0 && !(e->mask & IN_IGNORED)) inotify_rm_watch(w->fd, w->wd);
                    w->wd = -1; changed = 1;
                }
                if ((e->mask & IN_Q_OVERFLOW) || (e->len && strcmp(e->name, w->base) == 0)) changed = 1;
                off += sizeof *e + e->len;
            }
        }
    }
#endif
    if (changed || now - w->last_scan >= 0.20) {
        int exists;
        uint64_t h = file_hash(w->path, &exists);
        if (exists != w->exists || h != w->hash) changed = 1;
        w->exists = exists; w->hash = h; w->last_scan = now;
    }
    if (changed) { w->pending = 1; w->last_change = now; }
    if (w->pending && now - w->last_change >= 0.15) {
        w->pending = 0; return ANIM_HOT_RELOAD;
    }
    return immediate ? ANIM_HOT_RELOAD : 0;
}
void hot_watcher_stop(HotWatcher *w)
{
    if (!w) return;
    if (w->signal_installed) {
        /* The pipe stays open in case another thread is still in the handler. */
        sigset_t set, old;
        sigemptyset(&set); sigaddset(&set, SIGUSR1);
        sigprocmask(SIG_BLOCK, &set, &old);
        sigaction(SIGUSR1, &w->previous_signal, NULL);
        atomic_store_explicit(&signal_write_fd, -1, memory_order_relaxed);
        sigprocmask(SIG_SETMASK, &old, NULL);
    }
    if (w->fd >= 0) close(w->fd);
    free(w->path); free(w->dir); free(w->base); free(w);
}
