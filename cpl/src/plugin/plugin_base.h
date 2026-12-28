/* plugin_base.h: the small helpers and the plugin.log writer that both binaries of this folder use: libcicplay's
 * cpl_hmi.cpp and CPPlugin.cpp (CPPlugin.so). No printf in the plugin. C++ only; included after the libc functions are
 * declared (qnx_libc.h, or cpl_hmi.cpp's host headers) and after cpl_paths.h. Each binary keeps its own gate on the
 * writer (libcicplay's g_logs, CPPlugin's sh_logs): plugin_log_line itself always writes.
 *
 * The guard keeps the host-test build, where CPPlugin.cpp includes cpl_hmi.cpp into one translation unit, from reading
 * it twice: both then use cpl_hmi.cpp's copy. */
#ifndef PLUGIN_BASE_H
#define PLUGIN_BASE_H

#include "log_turn.h"

static unsigned int put_int(char* buf, unsigned int pos, int v) {
    char tmp[12]; unsigned int n = 0;
    unsigned int u = v < 0 ? 0u - (unsigned int)v : (unsigned int)v;   /* INT_MIN too, without a signed overflow */
    if (v < 0) buf[pos++] = '-';
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) buf[pos++] = tmp[--n];
    return pos;
}
static unsigned int put_str(char* buf, unsigned int pos, const char* s) {
    while (*s) buf[pos++] = *s++;
    return pos;
}
static long mono_ms() {
    struct timespec t; clock_gettime(2 /* CLOCK_MONOTONIC */, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}
static int file_exists(const char* p) { return access(p, 0) == 0; }
/* 1: p is there (with sync: "1\n" written in full and fsync'ed). 0: it could not be opened, or the write failed. */
static int touch(const char* p, int sync) {
    int f = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (f < 0) return 0;
    if (sync) { if (write(f, "1\n", 2) != 2) { close(f); return 0; } fsync(f); }
    close(f); return 1;
}
static int spawn(void* (*fn)(void*)) {
    int tid = 0;
    int rc = pthread_create(&tid, 0, fn, 0);
    if (rc == 0) pthread_detach(tid);
    return rc;
}

/* One line of plugin.log: "<monotonic ms> <s>\n". A log past CPL_LOG_MAX is turned first (log_turn.h). The message only
 * after the time was written, the newline only after the message. Monotonic ms first so display steps can be lined up
 * with cicaalive's log, which counts from its spawn (logged as "cicaalive pid"). */
static void plugin_log_line(const char* s) {
    int f = open(CPL_LOGDIR "/plugin.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (f >= 0 && lseek(f, 0, SEEK_END) > CPL_LOG_MAX && cpl_log_aside(CPL_LOGDIR "/plugin.log")) {
        close(f); f = open(CPL_LOGDIR "/plugin.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    }
    if (f < 0) return;
    char t[24]; unsigned k = put_int(t, 0, (int)mono_ms()); t[k++] = ' ';
    if (write(f, t, k) < 0) { close(f); return; }
    unsigned n = 0; while (s[n]) ++n;
    if (write(f, s, n) >= 0) { (void)!write(f, "\n", 1); }
    close(f);
}
/* "<tag>=<value>" and a 0 into b (PLUGIN_LOG_VAL_CAP bytes). A tag too long for it is cut, the value never. */
enum { PLUGIN_LOG_VAL_CAP = 112 };
static void plugin_log_val_line(char* b, const char* tag, int value) {
    char v[12]; unsigned k = put_int(v, 0, value), n = 0;
    while (tag[n] && n + k + 2 < PLUGIN_LOG_VAL_CAP) { b[n] = tag[n]; ++n; }
    b[n++] = '=';
    for (unsigned i = 0; i < k; ++i) b[n++] = v[i];
    b[n] = 0;
}

#endif /* PLUGIN_BASE_H */
