/* cpl_hmi.cpp: HMI runtime for BMW CIC CarPlay, linked into libcicplay.so (HDD).
 *
 * Moved out of CPPlugin.so (NOR flash) so CPPlugin.so stays a small shim (~12-16 KB)
 * on tight /mnt/EFS_RO partitions. Contains everything that runs once libcicplay.so
 * is loaded. This file has the shared helpers, logging, the page language and the
 * status line, libcicplay's exports, the iDrive knob, page 410's focus and visibility,
 * and the ops CPPlugin.so calls. The rest is in the parts it includes, in order:
 * services, l1, voice, background, session, keys, dark, arrows, car, obc, cardata,
 * buttons, fullscreen, gps, clamp, autoopen and settings (cpl_hmi_<part>.inc; each
 * says what it holds). cpl_meta_hmi.cpp, included at the end, puts CarPlay's track on
 * the entertainment page.
 *
 * No bmw:: C++ types, no new/delete, no exceptions/RTTI: libcicplay.so keeps its
 * pure C runtime dependencies (libusbdi, libm, libc only). */
#include "cpl_messages.h"
#include "cpl_i18n.h"
#include "cpl_meta_hmi.h"
#include "cpl_meta.h"      /* the phone's Now Playing (Clamp R's pause): outside the anonymous namespace */
#include "asn_program.h"
#include "hmi_object.h"
#ifndef CPL_HMI_HOST_TEST
#include "cpl_paths.h"
#include "cpl_hmi_api.h"
#ifdef __QNX__
extern "C" {
int open(const char*, int, ...);
int write(int, const void*, unsigned int);
int close(int);
int read(int, void*, unsigned int);
long lseek(int, long, int);
int fsync(int);
int unlink(const char*);
int rename(const char*, const char*);
long lseek(int, long, int);
int mkdir(const char*, int);
int access(const char*, int);
struct timespec { long tv_sec; long tv_nsec; };
int clock_gettime(int, struct timespec*);
int nanosleep(const struct timespec*, struct timespec*);
unsigned int sleep(unsigned int);
int pthread_create(int*, const void*, void* (*)(void*), void*);
int pthread_detach(int);
int pthread_join(int, void**);
int pthread_self(void);
int pthread_mutex_init(void*, const void*);
int pthread_mutex_lock(void*);
int pthread_mutex_unlock(void*);
void* dlopen(const char*, int);
void* dlsym(void*, const char*);
int spawnl(int, const char*, const char*, ...);
int waitpid(int, int*, int);
int kill(int, int);
int shm_open(const char*, int, ...);
void* mmap(void*, unsigned int, int, int, int, long);
int munmap(void*, unsigned int);
int* __get_errno_ptr(void);
}
#define errno (*__get_errno_ptr())
#define ESRCH 3
#define ECHILD 10
#define EINTR 4
#define P_NOWAIT 1
#define WNOHANG 0x0040
#define O_WRONLY 0x0001
#define O_APPEND 0x0008
#define O_CREAT  0x0100
#define O_TRUNC  0x0200
#ifndef RTLD_NOW
#define RTLD_NOW 2
#endif
#ifndef O_RDONLY
#define O_RDONLY 0
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME 0
#endif
#ifndef MAP_SHARED
#define MAP_SHARED 1
#endif
#else
#include <errno.h>
#include <fcntl.h>
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifndef P_NOWAIT
#define P_NOWAIT 1
#endif
static int spawnl(int, const char*, const char*, ...) { return -1; }
static int host_mtx_init(void* m, const void* a) { return pthread_mutex_init((pthread_mutex_t*)m, (const pthread_mutexattr_t*)a); }
static int host_mtx_lock(void* m) { return pthread_mutex_lock((pthread_mutex_t*)m); }
static int host_mtx_unlock(void* m) { return pthread_mutex_unlock((pthread_mutex_t*)m); }
static int host_pth_create(int* t, const void* a, void* (*fn)(void*), void* arg) {
    pthread_t pt = 0; int rc = pthread_create(&pt, (const pthread_attr_t*)a, fn, arg);
    if (t) *t = (int)(unsigned long)pt;
    return rc;
}
static int host_pth_detach(int t) { return pthread_detach((pthread_t)(unsigned long)t); }
static int host_pth_join(int t, void** r) { return pthread_join((pthread_t)(unsigned long)t, r); }
static int host_pth_self(void) { return (int)(unsigned long)pthread_self(); }
#define pthread_mutex_init host_mtx_init
#define pthread_mutex_lock host_mtx_lock
#define pthread_mutex_unlock host_mtx_unlock
#define pthread_create host_pth_create
#define pthread_detach host_pth_detach
#define pthread_join host_pth_join
#define pthread_self host_pth_self
#endif

#if defined(__QNX__) || defined(__SH__) || defined(__i386__)
typedef char hmi_pointer_must_be_32_bits[sizeof(void*) == 4 ? 1 : -1];
#endif

extern "C" {
int cicplay_start(void);
int cicplay_busy(void);
int cicplay_video_ready(void);
const char* cicplay_status(void);
const char* cicplay_result(void);
int cicplay_input(int, int, int);
int cicplay_location(const struct cpl_location*);
int cicplay_video_route(int);
int cicplay_watch_start(void);
void cicplay_watch_stop(void);
int cicplay_arrivals(void);
int cicplay_apple_present(void);
int cicplay_wired_present(void);
int cicplay_usb_hung(void);
int cicplay_usb_replug_unseen(void);
int cicplay_dongle_lost(void);
int cicplay_last_end(void);
int cicplay_voice_wanted(void);
void cicplay_voice_connection(int);
void cicplay_voice_hsct(int, int, int);
int cicplay_prompt_wanted(void);
void cicplay_prompt_connection(int);
int cicplay_dra300_probe(void);
int cicplay_audio_state(void);
int cicplay_rgb_offered(void);
int cicplay_rgb_start(void);
int cicplay_rgb_poll(void);
void cicplay_rgb_stop(void);
int cicplay_l1_state(void);
int cicplay_l1_take(void);
void cicplay_l1_release(const char*);
void cicplay_l1_assert(const char*);
unsigned long cicplay_l1_hmi_shows(void);
void cicplay_l1_keep_list(int);
int cicplay_l1_arm(int (*)(int));
int cicplay_l1_auto_end(void);
int cicplay_take_request_ui(void);
int cicplay_call_state(void);
void cicplay_night(int);
int cicplay_guidance(struct cpl_guidance*);
int cicplay_phone_view(struct cpl_phone_view*);
int cicplay_queue_view(struct cpl_queue_view*);
void cicplay_car(int, int);
void cicplay_car_text(int, const char*, const char*);
int cp_proc_pids(int*, int);                     /* src/cic/proc_pids.c */
void cicplay_screen_visible(int);
}

namespace {
enum {
    MODEL_STATUS = 382,
    MODEL_PHONE_LIST = 621,
    MODEL_PHONE_CONNECT = 628, MODEL_PHONE_MAIN = 629 /* raBoolModel */, MODEL_PHONE_REMOVE = 630,
    MODEL_PHONE_MAIN_TEXT = 636, MODEL_PHONE_DEL_LINE = 637, MODEL_PHONE_DEL_YES = 639, MODEL_PHONE_DEL_NO = 641,
    MODEL_PHONE_TITLE = 666,   /* the Phone page's title: the phone's name */
    MODEL_PAIR_TEXT = 653 /* an Info label: wraps */, MODEL_PAIR_CODE = 654, MODEL_PAIR_YES = 656, MODEL_PAIR_NO = 657,
    MODEL_ADD_TEXT = 661 /* an Info label: wraps */, MODEL_ADD_NEXT = 662,
    EVENT_OPEN_CP = 402, EVENT_MAIN = 406, EVENT_PHONES = 634, EVENT_PHONE = 635, EVENT_PHONE_DEL = 642,
    EVENT_PAIR = 658, EVENT_ADD = 664
};
#else
extern "C" void cicplay_night(int);   /* the test's, in place of libcicplay's */
#endif /* !CPL_HMI_HOST_TEST */
/* enum airplay_button values (src/airplay/airplay.h), passed through cicplay_input. */
enum { AP_BUTTON_SELECT = 0, AP_BUTTON_HOME = 1, AP_BUTTON_BACK = 2,
       AP_BUTTON_PLAY = 3, AP_BUTTON_PAUSE = 4, AP_BUTTON_PLAY_PAUSE = 5,
       AP_BUTTON_NEXT = 6, AP_BUTTON_PREVIOUS = 7,
       AP_BUTTON_CALL_ACCEPT = 8, AP_BUTTON_CALL_END = 9,
       AP_BUTTON_MUTE = 10,
       AP_BUTTON_SIRI = 11 /* sent as requestSiri (down / up) */ };

/* ---------------- small helpers (no printf in the plugin) ---------------- */
static unsigned int put_int(char* buf, unsigned int pos, int v) {
    char tmp[12]; unsigned int n = 0;
    unsigned int u = v < 0 ? (unsigned int)(-v) : (unsigned int)v;
    if (v < 0) buf[pos++] = '-';
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) buf[pos++] = tmp[--n];
    return pos;
}
static unsigned int put_str(char* buf, unsigned int pos, const char* s) {
    while (*s) buf[pos++] = *s++;
    return pos;
}
static unsigned int put_hex(char* b, unsigned int n, unsigned long v) {
    static const char d[] = "0123456789abcdef";
    for (int s = 28; s >= 0; s -= 4) b[n++] = d[(v >> s) & 15];
    return n;
}
static unsigned int str_eq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
static void copy_str(char* to, const char* from, unsigned cap) {
    unsigned i = 0; for (; from && from[i] && i + 1 < cap; ++i) to[i] = from[i]; to[i] = 0;
}
static long mono_ms() {
    struct timespec t; clock_gettime(2 /* CLOCK_MONOTONIC */, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}
static int file_exists(const char* p) { return access(p, 0) == 0; }
#include "cpl_auto_mark.h"
static int touch(const char* p, int sync) {
    int f = open(p, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (f < 0) return 0;
    if (sync) { if (write(f, "1\n", 2) != 2) { close(f); return 0; } fsync(f); }
    close(f); return 1;
}
static const char* snap(const char* src, char* buf, unsigned int cap) {
    unsigned int i = 0;
    if (src) for (; i + 1 < cap && src[i]; ++i) buf[i] = src[i];
    buf[i] = 0; return buf;
}

/* ---------------- logging: only while logs.on exists ---------------- */
#include "log_turn.h"
static volatile int g_logs = 0;
static int clog(const char* s) {
    if (!g_logs) return 1;
    int f = open(CPL_LOGDIR "/plugin.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (f >= 0 && lseek(f, 0, SEEK_END) > CPL_LOG_MAX && cpl_log_aside(CPL_LOGDIR "/plugin.log")) {
        close(f); f = open(CPL_LOGDIR "/plugin.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
    }
    if (f < 0) return 1;
    /* monotonic ms first so display steps can be lined up with cicaalive's log,
       which counts from its spawn (logged here as "cicaalive pid") */
    char t[24]; unsigned k = put_int(t, 0, (int)mono_ms()); t[k++] = ' ';
    if (write(f, t, k) < 0) { close(f); return 1; }
    unsigned n = 0; while (s[n]) ++n;
    if (write(f, s, n) >= 0) { (void)!write(f, "\n", 1); }
    close(f);
    return 1;
}
static void clog_val(const char* tag, int value) {
    if (!g_logs) return;
    char b[112]; unsigned n = put_str(b, 0, tag); n = put_str(b, n, "="); n = put_int(b, n, value); b[n] = 0; clog(b);
}

/* ---------------- host shim bridge (CPPlugin.so) ---------------- */
static cpl_hmi_host g_host;
static void* g_app = 0;
static int g_hmi_tid = -1;

/* ---------------- page texts: the page language (cpl_i18n.h), the status line, host calls ---------------- */
/* CPPlugin.so tells us the CIC's mmi.language number (cicplay_hmi_lang). Everything inside keeps working with the
 * English texts; tr_append() swaps them for the page only. The status line is made of parts joined by " | ", each
 * looked up on its own. */
static volatile int g_lang = CPL_LANG_EN;
static unsigned long g_ui_mtx[16];
static volatile int g_ui_mtx_ready = 0;
/* The newest status line in English, whoever sent it (this library or CPPlugin.so through cicplay_hmi_status), so a
 * language change re-sends the line that is on the page and never an older one. Under g_ui_mtx. */
static char g_ui_status[480];
static int g_ui_status_sent = 0;
static int g_ui_status_lang = -1;
static void* g_ui_status_app = 0;
static unsigned int put_cap(char* buf, unsigned int pos, unsigned int cap, const char* s) {
    while (*s && pos + 1 < cap) buf[pos++] = *s++;
    return pos;
}
static const cpl_tr* tr_lookup(const char* en) { return cpl_tr_row(kCplTr, sizeof kCplTr / sizeof kCplTr[0], en); }
/* en in the page language, appended to buf. */
static unsigned int tr_append(char* buf, unsigned int pos, unsigned int cap, const char* en) {
    int lang = g_lang;
    const cpl_tr* r = lang != CPL_LANG_EN ? tr_lookup(en) : 0;
    return r ? cpl_tr_put(buf, pos, cap, r, lang) : put_cap(buf, pos, cap, en);
}
/* One status part. No row of its own: a row "prefix%s" whose prefix starts the part is used, with the rest of the
 * part (itself looked up) put where the %s is. */
static unsigned int tr_status_part(char* buf, unsigned int pos, unsigned int cap, const char* part) {
    if (tr_lookup(part)) return tr_append(buf, pos, cap, part);
    for (const cpl_tr* r = kCplTr; r < kCplTr + sizeof kCplTr / sizeof kCplTr[0]; ++r) {
        unsigned k = 0;
        while (r->en[k] && r->en[k] != '%' && r->en[k] == part[k]) ++k;
        if (r->en[k] != '%' || r->en[k + 1] != 's' || r->en[k + 2]) continue;
        char tmpl[192];
        unsigned m = cpl_tr_put(tmpl, 0, sizeof tmpl, r, g_lang), i = 0;
        tmpl[m] = 0;
        for (; tmpl[i] && !(tmpl[i] == '%' && tmpl[i + 1] == 's'); ++i)
            if (pos + 1 < cap) buf[pos++] = tmpl[i];
        pos = tr_append(buf, pos, cap, part + k);
        return tmpl[i] ? put_cap(buf, pos, cap, tmpl + i + 2) : pos;
    }
    return put_cap(buf, pos, cap, part);
}
static void status_remember(const char* v) {
    if (g_ui_mtx_ready) {
        pthread_mutex_lock(g_ui_mtx);
        copy_str(g_ui_status, v, sizeof g_ui_status);
        g_ui_status_sent = 0;
        pthread_mutex_unlock(g_ui_mtx);
    }
}
/* remember 0: a re-send of the remembered line, which must not replace a newer one sent meanwhile. */
static void ui_send(void* a, unsigned m, const char* v, int remember) {
    if (!a || !g_host.ui) return;
    if (!v) v = "";
    int lang = g_lang;
    if (m == MODEL_STATUS && g_ui_mtx_ready) {
        if (remember) {
            int same = 0;
            pthread_mutex_lock(g_ui_mtx);
            if (g_ui_status_sent && g_ui_status_app == a && g_ui_status_lang == lang && str_eq(g_ui_status, v))
                same = 1;
            else {
                copy_str(g_ui_status, v, sizeof g_ui_status);
                g_ui_status_sent = 1;
                g_ui_status_app = a;
                g_ui_status_lang = lang;
            }
            pthread_mutex_unlock(g_ui_mtx);
            if (same) return;
        } else {
            pthread_mutex_lock(g_ui_mtx);
            g_ui_status_sent = 1;
            g_ui_status_app = a;
            g_ui_status_lang = lang;
            pthread_mutex_unlock(g_ui_mtx);
        }
    }
    char line[sizeof g_ui_status], part[200], out[640];
    if (m == MODEL_STATUS && !*v) { out[cpl_word_put(out, 0, sizeof out, CPL_W_IDLE, lang)] = 0; g_host.ui(a, m, out); return; }
    if (m != MODEL_STATUS || lang == CPL_LANG_EN) { g_host.ui(a, m, v); return; }
    copy_str(line, v, sizeof line);
    unsigned n = 0;
    for (const char* p = line; ; ) {
        const char* sep = p;
        while (*sep && !(sep[0] == ' ' && sep[1] == '|' && sep[2] == ' ')) ++sep;
        unsigned len = (unsigned)(sep - p) < sizeof part ? (unsigned)(sep - p) : sizeof part - 1;
        for (unsigned i = 0; i < len; ++i) part[i] = p[i];
        part[len] = 0;
        n = tr_status_part(out, n, sizeof out, part);
        if (!*sep) break;
        n = put_cap(out, n, sizeof out, " | ");
        p = sep + 3;
    }
    out[n] = 0;
    g_host.ui(a, m, out);
}
static void ui(void* a, unsigned m, const char* v) { ui_send(a, m, v, 1); }
static inline int host_tick(void* a, unsigned m, int on) { return a && g_host.tick && g_host.tick(a, m, on); }
static inline void host_trigger(void* a, unsigned e) { if (a && g_host.trigger_event) g_host.trigger_event(a, e); }
static inline void location_activate(void* a) { if (a && g_host.location_activate) g_host.location_activate(a); }
static int spawn(void* (*fn)(void*)) {
    int tid = 0;
    int rc = pthread_create(&tid, 0, fn, 0);
    if (rc == 0) pthread_detach(tid);
    return rc;
}
/* The newest status line again (page opened, language changed); again if another thread sent a newer one meanwhile. */
static void status_resend(void* app) {
    if (!app || !g_ui_mtx_ready) return;
    char sent[sizeof g_ui_status], now[sizeof g_ui_status];
    pthread_mutex_lock(g_ui_mtx); copy_str(now, g_ui_status, sizeof now); pthread_mutex_unlock(g_ui_mtx);
    do {
        copy_str(sent, now, sizeof sent);
        ui_send(app, MODEL_STATUS, sent, 0);
        pthread_mutex_lock(g_ui_mtx); copy_str(now, g_ui_status, sizeof now); pthread_mutex_unlock(g_ui_mtx);
    } while (!str_eq(now, sent));
}
static void set_auto_changed();
/* ---------------- libcicplay's exports ---------------- */
typedef int (*fn_int)(void);
typedef void (*fn_void)(void);
typedef int (*fn_int1)(int);
typedef const char* (*fn_str)(void);
typedef int (*fn_input)(int, int, int);
typedef int (*fn_location)(const struct cpl_location*);
static fn_int g_cp_start = 0, g_cp_busy = 0, g_cp_video = 0;
static fn_str g_cp_status = 0, g_cp_result = 0;
static fn_input g_cp_input = 0;
static fn_location g_cp_location = 0;
static fn_int1 g_cp_route = 0;
typedef void (*fn_car)(int, int);
static fn_car g_cp_car = 0;            /* cicplay_car (optional export): values for the status page */
typedef void (*fn_car_text)(int, const char*, const char*);
static fn_car_text g_cp_car_text = 0;  /* cicplay_car_text (optional export): HmiMain's CarData texts for /cardata */
/* USB watch for auto-open; optional (auto-open is off without them). */
static fn_int g_cp_watch_start = 0, g_cp_arrivals = 0, g_cp_present = 0;
static fn_int g_cp_usb_hung = 0;         /* optional: no reconnect after a USB hang without it */
static fn_int g_cp_usb_replug = 0;       /* optional: no Connect for a replug io-usb missed after a hang without it */
static fn_int g_cp_dongle_lost = 0;      /* optional: no reconnect when an unplugged Wi-Fi dongle is back without it */
static fn_int g_cp_last_end = 0;         /* optional: CICPLAY_END_* of the last session; without it no reconnect after a
                                            wireless session's failure */
static fn_int g_cp_wired = 0;            /* optional: without it auto-open always waits CPL_AUTO_SETTLE_MS */
static fn_void g_cp_watch_stop = 0;
/* Voice (Siri, calls); optional: without both, no audio connection 0x31 and no
 * steering-wheel voice key (see the voice section). */
typedef void (*fn_void1)(int);
static fn_int g_cp_voice_wanted = 0;
static fn_void1 g_cp_voice_conn = 0;
typedef void (*fn_void3)(int, int, int);
static fn_void3 g_cp_voice_hsct = 0;
/* Prompts (stream 101 on FABNavi); optional: without both, no audio connection 0x58 and the prompts are not heard. */
static fn_int g_cp_prompt_wanted = 0;
static fn_void1 g_cp_prompt_conn = 0;
/* CarPlay's sound, the DRA300's decoder 3 (required: without both the library is refused as incompatible; there is
 * no other media sound path). Prompts play separately on FABNavi under 0x58 (prompt_tick). */
static fn_int g_cp_dra_probe = 0, g_cp_audio_state = 0;
/* Native 1280x480 route on L1 (libcicplay rgb_route.c, l1_layer.c): without all eight no display start
 * (rgb_missing()). See the native route section below. */
typedef void (*fn_vstr)(const char*);
static fn_int g_cp_rgb_offered = 0, g_cp_rgb_start = 0, g_cp_rgb_poll = 0;
static fn_void g_cp_rgb_stop = 0;
static fn_int g_cp_l1_state = 0, g_cp_l1_take = 0;
static fn_vstr g_cp_l1_release = 0, g_cp_l1_assert = 0;
typedef unsigned long (*fn_ulong)();
static fn_ulong g_cp_l1_hmi_shows = 0;   /* optional: HmiMain's show lists so far; menu_hold re-shows only after one */
static fn_void1 g_cp_l1_keep_list = 0;   /* optional: popups.on, HmiMain's lists kept off while the picture is up */
typedef int (*fn_arm)(int (*)(int));
static fn_arm g_cp_l1_arm = 0;           /* optional, with the next: the first picture without our next job (l1_auto) */
static fn_int g_cp_l1_auto_end = 0;
static fn_int g_cp_take_request_ui = 0;  /* optional: phone -> car requestUI (OEM exit icon) */
static fn_int g_cp_call_state = 0;       /* optional: CPL_CALL_* for steering-wheel telephone button */
static fn_void1 g_cp_screen_vis = 0;     /* optional: tell libcicplay when CarPlay's picture is visible/hidden */
#ifdef CPL_HMI_HOST_TEST
static unsigned long g_lib_mtx[16];
static int g_lib_ready = 0;
#endif
/* ---------------- the display's state, and another audio source taking over ---------------- */
static volatile int g_cp_polling = 0;
static volatile int g_live_disp = 0;      /* CarPlay video on screen */
static void fs_off();                     /* page 410 back in its frame (popups.on); HMI thread */
static void fs_page_open();               /* the picture is on: page 410 full screen if it shows already; HMI thread */
static int g_page410_vis = -1;            /* page 410's last visibility event: 1 shown, 0 hidden, -1 none yet */
static volatile int g_live_user = 0;      /* user wants CarPlay on screen */
static volatile int g_screen_vis = -1;    /* last visibility sent to libcicplay (-1 = not sent yet) */
static void screen_visible_sync() {
    int vis = g_live_user != 0;
    if (vis == g_screen_vis) return;
    g_screen_vis = vis;
    if (g_cp_screen_vis) g_cp_screen_vis(vis);
    clog_val("screen visible", vis);
}
static volatile int g_focus_left = 0;     /* picture left by a focus loss (MENU, PDC...) */
static long g_live_disp_ms = 0;
static volatile int g_session_shown = 0;  /* a DSP picture was on screen in this session */
static volatile int g_bye = 0;            /* Disconnect pressed since the last Connect */
static int g_cam = 0;                         /* camera guard: a camera / PDC view has the screen, nothing of ours is shown */
/* Background audio (MENU keeps the sound). See "background audio" (cpl_hmi_background.inc). */
static volatile int g_disp_hidden = 0;    /* HMI thread: picture hidden, route, 0x80 and cicaalive kept */
static volatile int g_disp_closed = 0;    /* HMI thread -> poll thread: the player ended (any reason) */
/* The user left CarPlay for another audio source: the stock RADIO key on the CarPlay page, or another source picked
 * while the picture was hidden. For CPL_SRC_AWAY_MS after it, page 410 shown again or a focus gain is HmiMain's own
 * doing, not the user coming back: HmiMain was seen showing page 410 again 0.5 s after the radio took 0x80, and taken
 * as a return that left a black page and started CarPlay again, which took the audio back from the radio. A key on the
 * page, the CarPlay entry or Connect still bring CarPlay back. */
enum { CPL_SRC_AWAY_MS = 8000 };
/* A focus or visibility loss this soon after the picture came on is not a leave (visible_event: but a hide after a show). */
enum { CPL_LEAVE_GRACE_MS = 2000 };
static volatile long g_src_away_ms = 0;   /* mono_ms() of it, 0 none */
static volatile int g_src_app_pre = -1;   /* HmiMain's active application at the RADIO press, -1 not known */
static volatile int g_src_app = -1;       /* the one RADIO switched to (read after the stock handler), -1 not known */
static volatile int g_src_back_sent = 0;  /* page 410 came back in this window: the application was set again once */
static int src_away() {
    long t = g_src_away_ms;
    return t != 0 && (unsigned long)(mono_ms() - t) < (unsigned long)CPL_SRC_AWAY_MS;
}
static void src_away_mark(const char* why) {
    long now = mono_ms();
    g_src_away_ms = now ? now : 1; g_src_back_sent = 0;
    g_live_user = 0; g_focus_left = 1;
    screen_visible_sync();
    clog(why);
}
static void src_away_clear() { g_src_away_ms = 0; g_src_app_pre = -1; g_src_app = -1; g_src_back_sent = 0; }
static void src_page_back();   /* page 410 shown again while away: the application RADIO picked set again (HMI job) */


/* ---------------- libcicplay bound (hmi_bind_cicplay; load_lib in the host test) ---------------- */
#ifdef CPL_HMI_HOST_TEST
/* app = 0: no status text (auto-open thread before the page was ever shown). */
static int load_lib(void* app) {
    if (g_lib_ready) pthread_mutex_lock(g_lib_mtx);
    int ok = g_cp_start != 0;
    if (!ok) {
        if (!file_exists(CPL_LIB)) { clog("install: " CPL_LIB " missing"); ui(app, MODEL_STATUS, CPL_MSG_LIB_MISSING); }
        else {
            void* h = dlopen(CPL_LIB, RTLD_NOW);
            if (!h) { clog("install: dlopen " CPL_LIB " failed"); ui(app, MODEL_STATUS, CPL_MSG_LIB_LOAD_FAILED); }
            else {
                fn_int start = (fn_int)dlsym(h, "cicplay_start");
                g_cp_busy = (fn_int)dlsym(h, "cicplay_busy");
                g_cp_video = (fn_int)dlsym(h, "cicplay_video_ready");
                g_cp_status = (fn_str)dlsym(h, "cicplay_status");
                g_cp_result = (fn_str)dlsym(h, "cicplay_result");
                g_cp_input = (fn_input)dlsym(h, "cicplay_input");
                g_cp_location = (fn_location)dlsym(h, "cicplay_location");
                g_cp_car = (fn_car)dlsym(h, "cicplay_car");
                g_cp_car_text = (fn_car_text)dlsym(h, "cicplay_car_text");
                g_cp_route = (fn_int1)dlsym(h, "cicplay_video_route");
                g_cp_watch_start = (fn_int)dlsym(h, "cicplay_watch_start");
                g_cp_watch_stop = (fn_void)dlsym(h, "cicplay_watch_stop");
                g_cp_arrivals = (fn_int)dlsym(h, "cicplay_arrivals");
                g_cp_present = (fn_int)dlsym(h, "cicplay_apple_present");
                g_cp_usb_hung = (fn_int)dlsym(h, "cicplay_usb_hung");
                g_cp_usb_replug = (fn_int)dlsym(h, "cicplay_usb_replug_unseen");
                g_cp_dongle_lost = (fn_int)dlsym(h, "cicplay_dongle_lost");
                g_cp_last_end = (fn_int)dlsym(h, "cicplay_last_end");
                g_cp_wired = (fn_int)dlsym(h, "cicplay_wired_present");
                if (!(g_cp_watch_start && g_cp_watch_stop && g_cp_arrivals && g_cp_present))
                    g_cp_watch_start = 0;
                g_cp_voice_wanted = (fn_int)dlsym(h, "cicplay_voice_wanted");
                g_cp_voice_conn = (fn_void1)dlsym(h, "cicplay_voice_connection");
                g_cp_voice_hsct = (fn_void3)dlsym(h, "cicplay_voice_hsct");
                if (!(g_cp_voice_wanted && g_cp_voice_conn)) {
                    g_cp_voice_wanted = 0; g_cp_voice_conn = 0;
                    clog("voice: libcicplay has no cicplay_voice_wanted/cicplay_voice_connection -> no 0x31, no voice key");
                } else clog("voice: libcicplay voice exports found");
                g_cp_prompt_wanted = (fn_int)dlsym(h, "cicplay_prompt_wanted");
                g_cp_prompt_conn = (fn_void1)dlsym(h, "cicplay_prompt_connection");
                if (!(g_cp_prompt_wanted && g_cp_prompt_conn)) {
                    g_cp_prompt_wanted = 0; g_cp_prompt_conn = 0;
                    clog("prompts: libcicplay has no cicplay_prompt_wanted/cicplay_prompt_connection -> no 0x58, prompts not heard");
                }
                g_cp_dra_probe = (fn_int)dlsym(h, "cicplay_dra300_probe");
                g_cp_audio_state = (fn_int)dlsym(h, "cicplay_audio_state");
                int dra_ok = g_cp_dra_probe && g_cp_audio_state;
                if (!dra_ok) {
                    g_cp_dra_probe = 0; g_cp_audio_state = 0;
                    clog("[cpl.lib.no_dra300] libcicplay has no cicplay_dra300_probe/audio_state: "
                         "incompatible (CarPlay's sound is the DRA300's only)");
                }
                g_cp_rgb_offered = (fn_int)dlsym(h, "cicplay_rgb_offered");
                g_cp_rgb_start = (fn_int)dlsym(h, "cicplay_rgb_start");
                g_cp_rgb_poll = (fn_int)dlsym(h, "cicplay_rgb_poll");
                g_cp_rgb_stop = (fn_void)dlsym(h, "cicplay_rgb_stop");
                g_cp_l1_state = (fn_int)dlsym(h, "cicplay_l1_state");
                g_cp_l1_take = (fn_int)dlsym(h, "cicplay_l1_take");
                g_cp_l1_release = (fn_vstr)dlsym(h, "cicplay_l1_release");
                g_cp_l1_assert = (fn_vstr)dlsym(h, "cicplay_l1_assert");
                g_cp_l1_hmi_shows = (fn_ulong)dlsym(h, "cicplay_l1_hmi_shows");
                g_cp_l1_keep_list = (fn_void1)dlsym(h, "cicplay_l1_keep_list");
                g_cp_l1_arm = (fn_arm)dlsym(h, "cicplay_l1_arm");
                g_cp_l1_auto_end = (fn_int)dlsym(h, "cicplay_l1_auto_end");
                if (!(g_cp_l1_arm && g_cp_l1_auto_end)) { g_cp_l1_arm = 0; g_cp_l1_auto_end = 0; }
                g_cp_take_request_ui = (fn_int)dlsym(h, "cicplay_take_request_ui");
                g_cp_call_state = (fn_int)dlsym(h, "cicplay_call_state");
                g_cp_screen_vis = (fn_void1)dlsym(h, "cicplay_screen_visible");
                if (!g_cp_call_state)
                    clog("[cpl.lib.no_call_state] libcicplay has no cicplay_call_state -> steering-wheel tel opens Phone only");
                clog_val("L1: menu hold only after HmiMain's lists (cicplay_l1_hmi_shows; 0: every 500 ms)",
                         g_cp_l1_hmi_shows != 0);
                if (!(g_cp_rgb_offered && g_cp_rgb_start && g_cp_rgb_poll && g_cp_rgb_stop && g_cp_l1_state && g_cp_l1_take &&
                      g_cp_l1_release && g_cp_l1_assert)) {
                    g_cp_rgb_offered = 0; g_cp_rgb_start = 0; g_cp_rgb_poll = 0; g_cp_rgb_stop = 0;
                    g_cp_l1_state = 0; g_cp_l1_take = 0; g_cp_l1_release = 0; g_cp_l1_assert = 0;
                    clog("L1: libcicplay has no cicplay_rgb_* / cicplay_l1_* exports -> no picture");
                } else clog("L1: libcicplay native route exports found");
                if (start && g_cp_busy && g_cp_video && g_cp_status && g_cp_result && g_cp_input && g_cp_route && dra_ok) {
                    g_cp_start = start; ok = 1;
                } else { clog("install: libcicplay lacks an export this plugin needs (other version)"); ui(app, MODEL_STATUS, CPL_MSG_LIB_INCOMPATIBLE); }
            }
        }
    }
    if (g_lib_ready) pthread_mutex_unlock(g_lib_mtx);
    return ok;
}

#else
static void hmi_bind_cicplay() {
    g_cp_start = &cicplay_start;
    g_cp_busy = &cicplay_busy;
    g_cp_video = &cicplay_video_ready;
    g_cp_status = &cicplay_status;
    g_cp_result = &cicplay_result;
    g_cp_input = &cicplay_input;
    g_cp_location = &cicplay_location;
    g_cp_route = &cicplay_video_route;
    g_cp_watch_start = &cicplay_watch_start;
    g_cp_watch_stop = &cicplay_watch_stop;
    g_cp_arrivals = &cicplay_arrivals;
    g_cp_present = &cicplay_apple_present;
    g_cp_usb_hung = &cicplay_usb_hung;
    g_cp_usb_replug = &cicplay_usb_replug_unseen;
    g_cp_dongle_lost = &cicplay_dongle_lost;
    g_cp_last_end = &cicplay_last_end;
    g_cp_wired = &cicplay_wired_present;
    g_cp_voice_wanted = &cicplay_voice_wanted;
    g_cp_voice_conn = &cicplay_voice_connection;
    g_cp_voice_hsct = &cicplay_voice_hsct;
    g_cp_prompt_wanted = &cicplay_prompt_wanted;
    g_cp_prompt_conn = &cicplay_prompt_connection;
    g_cp_dra_probe = &cicplay_dra300_probe;
    g_cp_audio_state = &cicplay_audio_state;
    g_cp_rgb_offered = &cicplay_rgb_offered;
    g_cp_rgb_start = &cicplay_rgb_start;
    g_cp_rgb_poll = &cicplay_rgb_poll;
    g_cp_rgb_stop = &cicplay_rgb_stop;
    g_cp_l1_state = &cicplay_l1_state;
    g_cp_l1_take = &cicplay_l1_take;
    g_cp_l1_release = &cicplay_l1_release;
    g_cp_l1_assert = &cicplay_l1_assert;
    g_cp_l1_hmi_shows = &cicplay_l1_hmi_shows;
    g_cp_l1_keep_list = &cicplay_l1_keep_list;
    g_cp_l1_arm = &cicplay_l1_arm;
    g_cp_l1_auto_end = &cicplay_l1_auto_end;
    g_cp_take_request_ui = &cicplay_take_request_ui;
    g_cp_call_state = &cicplay_call_state;
    g_cp_screen_vis = &cicplay_screen_visible;
    /* The car's values for the status page and CarData's texts for /cardata. These two were bound in the host test's
     * loader only, so in a car they stayed 0: car_install() gave up ("not read in this HmiMain") and cds_install()
     * returned without a word, in every HmiMain. */
    g_cp_car = &cicplay_car;
    g_cp_car_text = &cicplay_car_text;
    clog("voice: libcicplay voice exports found");
    clog_val("L1: menu hold only after HmiMain's lists (cicplay_l1_hmi_shows; 0: every 500 ms)", 1);
    clog("L1: libcicplay native route exports found");
}
static int load_lib(void*) { return g_cp_start != 0; }
#endif
/* ---------------- iDrive -> CarPlay knob ---------------- */
/* The direction key (9..12) whose tilt the phone was told to hold, 0 = none. The phone holds it until the release,
 * so whatever can swallow the key-up releases it: tilt_release(). Nothing limits how long it is held. HMI thread. */
static int g_tilt_key = 0;
static void tilt_release(const char* why) {
    if (!g_tilt_key) return;
    g_tilt_key = 0;
    int rc = g_cp_input ? g_cp_input(CICPLAY_IN_TILT, 0, 0) : -1;
    if (!g_logs) return;
    char b[80]; unsigned n = put_str(b, 0, "tilt released ("); n = put_str(b, n, why); n = put_str(b, n, "), rc"); b[n] = 0; clog_val(b, rc);
}
static void tui_keys_release(const char* why);
/* Down tilts (another direction replaces the held one), repeats of the held key send nothing, its up releases. */
static void tilt_key(int key, int down) {
    static const int tx[4] = {0, 0, -1, 1}, ty[4] = {-1, 1, 0, 0};
    if (!down) { if (key == g_tilt_key) tilt_release("key up"); return; }
    if (key == g_tilt_key) return;
    int rc = g_cp_input(CICPLAY_IN_TILT, tx[key - CIC_KEY_NORTH], ty[key - CIC_KEY_NORTH]);
    if (rc == 0) g_tilt_key = key;
    else clog_val("tilt not taken, rc", rc);
}
/* TerminalUI (car-verified in AAPlugin): field11 low16 = key, high16 = detents;
 * field12 != 0 = down. CIC keys: 8 push, 9 north, 10 south, 11 west, 12 east,
 * 13/14 rotary, 2 back. CarPlay takes them as its knob device. A direction is a held tilt (full
 * deflection from its down to its up); without field 12 it is not a down. buttons.txt can give each another action. */
static int page_key(unsigned key, int steps, int down);      /* buttons.txt, beside the steering-wheel buttons */
static void cp_forward_key(const unsigned* v, unsigned valid) {
    unsigned key = (valid & (1u << TUI_FIELD_KEY)) ? v[TUI_FIELD_KEY] & TUI_KEY_MASK : 0;
    int dir = key >= CIC_KEY_NORTH && key <= CIC_KEY_EAST;
    if (g_cam) { tilt_release("camera view"); tui_keys_release("camera view"); return; }   /* nothing of ours is on screen */
    if (!g_live_disp || !g_cp_input || !(valid & (1u << TUI_FIELD_KEY))) {
        if (dir) clog_val("KEY not sent, display off", (int)key);
        const char* why = (valid & (1u << TUI_FIELD_KEY)) ? "display off" : "key not decoded";
        tilt_release(why);
        tui_keys_release(why);
        return;
    }
    unsigned steps = v[TUI_FIELD_KEY] >> TUI_DETENTS_SHIFT; if (!steps) steps = 1;
    unsigned f12 = (valid & (1u << TUI_FIELD_DOWN)) ? v[TUI_FIELD_DOWN] : !dir;
    int down = f12 != 0;
    if (g_logs) {
        char b[80]; unsigned n = put_str(b, 0, "KEY "); n = put_int(b, n, (int)key);
        n = put_str(b, n, " steps="); n = put_int(b, n, (int)steps); n = put_str(b, n, " down="); n = put_int(b, n, down); b[n] = 0; clog(b);
    }
    if (page_key(key, (int)steps, down)) return;
    if (key == CIC_KEY_ROTARY_PLUS) g_cp_input(CICPLAY_IN_KNOB, (int)steps, 0);
    else if (key == CIC_KEY_ROTARY_MINUS) g_cp_input(CICPLAY_IN_KNOB, -(int)steps, 0);
    else if (key == CIC_KEY_PUSH) g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_SELECT, down);
    else if (key == CIC_KEY_BACK) g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_BACK, down);
    else if (dir) tilt_key((int)key, down);
}

/* ---------------- page 410's focus and visibility ---------------- */
static int cam_page_event(int shown, int is_vis);
static void focus_event(int gained, int has_val) {
    if (g_logs && has_val) clog_val("focus event, gained", gained);
    if (cam_page_event(gained, 0)) return;
    tilt_release("focus event");   /* the key-up may go to another page */
    tui_keys_release("focus event");
    /* Parameter 4 (bool): 1 gained, 0 lost. Only the Map path uses it outside a view (not B1009). B1107's HmiMain
       withholds focus events around camera views and repeats "gained" afterwards: gained while shown is not a loss,
       lost while hidden is not a return. Without it: any event while shown is a loss. */
    if (has_val && (g_live_disp ? gained != 0 : gained == 0)) return;
    /* MENU / leaving our page while CarPlay is shown -> back to the car UI (session keeps running). */
    if (g_live_disp) {
        if ((unsigned long)(mono_ms() - g_live_disp_ms) > (unsigned long)CPL_LEAVE_GRACE_MS) { g_live_user = 0; g_focus_left = 1; screen_visible_sync(); clog("focus lost -> leave CarPlay display"); }
        return;
    }
    /* Focus came back to the CarPlay page (end of PDC, BACK from the menu...): resume. */
    if (g_focus_left && g_cp_polling) {
        if (src_away()) { clog("focus back right after another audio source took over -> not a return, CarPlay stays off"); src_page_back(); return; }
        g_focus_left = 0; g_live_user = 1; screen_visible_sync(); clog("focus back -> resume CarPlay display");
    }
}
static void key_event(int focus, const unsigned* values, unsigned valid) {
    if (!focus) {
        /* First key on the (empty) CarPlay page after a focus loss: bring the picture
           back instead of sending the key to the phone (as AAPlugin). */
        if (g_focus_left && !g_live_user && g_cp_polling) {
            tilt_release("key resumes the display");
            tui_keys_release("key resumes the display");
            src_away_clear();
            g_live_user = 1; g_focus_left = 0; screen_visible_sync(); clog("key -> resume CarPlay display"); return;
        }
        cp_forward_key(values, valid);
        return;
    }
    int has_val = (valid & (1u << TUI_FIELD_FOCUS)) != 0;
    focus_event(has_val ? (values[TUI_FIELD_FOCUS] != 0) : -1, has_val);
}
/* Visibility of page 410 (component 410, event 11, parameter 23 = bool visible).
 * Emitted by CAbstractContainer::onContainerVisible on both B1009 (1-byte Parcel) and B1107 (Map Variant 19),
 * and NOT withheld on B1107 while videoBuildUp is blocked (unlike event 1 focus). */
static void visible_event(int vis) {
    static int shown;
    if (g_logs) clog_val("page 410 visible (-1 not known)", vis);
    if (vis < 0) return;
    int hidden_now = shown && !vis;   /* a real leave, however soon after the picture came */
    shown = vis;
    if (!vis) { tilt_release("page hidden"); tui_keys_release("page hidden"); }
    if (cam_page_event(vis, 1)) return;
    if (g_live_disp) {
        if (!vis && (hidden_now || (unsigned long)(mono_ms() - g_live_disp_ms) > (unsigned long)CPL_LEAVE_GRACE_MS)) { g_live_user = 0; g_focus_left = 1; screen_visible_sync(); clog("page 410 hidden -> leave CarPlay display"); }
        return;
    }
    if (vis && g_focus_left && g_cp_polling) {
        if (src_away()) { clog("page 410 visible right after another audio source took over -> not a return, CarPlay stays off"); src_page_back(); return; }
        g_focus_left = 0; g_live_user = 1; screen_visible_sync(); clog("page 410 visible -> resume CarPlay display");
    }
}
/* The rest of the runtime, by subsystem: one translation unit, in this order (each file is part of this one and is
 * not built on its own). */
#include "cpl_hmi_services.inc"
#include "cpl_hmi_l1.inc"
#include "cpl_hmi_voice.inc"
#include "cpl_hmi_background.inc"
#include "cpl_hmi_session.inc"
#include "cpl_hmi_keys.inc"
#include "cpl_hmi_dark.inc"
#include "cpl_hmi_arrows.inc"
#include "cpl_hmi_car.inc"
#include "cpl_hmi_obc.inc"
#include "cpl_hmi_cardata.inc"
#include "cpl_hmi_buttons.inc"
#include "cpl_hmi_fullscreen.inc"
#include "cpl_hmi_gps.inc"
#include "cpl_hmi_clamp.inc"
#include "cpl_hmi_autoopen.inc"
#include "cpl_hmi_settings.inc"
/* ---------------- the ops CPPlugin.so calls, destroy, cicplay_hmi_bind ---------------- */
static void hmi_on_keys(const unsigned* values, unsigned valid) {
    key_event(0, values, valid);
}
static void hmi_on_focus(int gained, int has_val) {
    focus_event(gained, has_val);
}
static void hmi_on_visible(int vis) {
    if (vis >= 0) g_page410_vis = vis;
    visible_event(vis);
    fs_visible(vis);
}
static void hmi_destroy() {
    g_prep_stop = 1;
    mme_stop("plugin quit");   /* first: a paused owner's manual sync is not left paused */
    keys_restore();
    fs_unhook();
    clamp_restore();
    tilt_release("plugin destroyed");
    tui_keys_release("plugin destroyed");
    auto_runtime_shutdown();
    /* As with 0x80, no connection request is sent from destroy (its answer would come
       to a listener target that is destroyed below). */
    if (g_v.st != V_IDLE) {
        clog_val("destroy: audio 0x31 not released, state", g_v.st);
        if (g_cp_voice_conn) g_cp_voice_conn(0);
        g_v.st = V_IDLE;
    }
    if (g_p.st != P_IDLE) {
        clog_val("destroy: audio 0x58 not released, state", g_p.st);
        if (g_cp_prompt_conn) g_cp_prompt_conn(0);
        g_p.st = P_IDLE;
    }
    route_set(0);
    /* L1 first: the capture bound back before anything else (libcicplay's atexit and signal handlers cover HmiMain's own
       end); idempotent. */
    if (g_cp_l1_release) { clog("destroy: L1 released, capture bound back"); g_cp_l1_release("plugin destroyed"); }
    /* DSP told to stop writing; the surfaces are not freed (it may still be mid-picture), they go with HmiMain. */
    if (g_cp_rgb_stop && (g_rgb_active || g_rgb_pending)) { clog("destroy: native route enable 0"); g_cp_rgb_stop(); }
    if (g_iba_target_live && pthread_self() == g_iba_tid) {
        typedef void (*Dtor)(void*); ((Dtor)iba_a(kIbaTargetDtor))(g_iba_target); g_iba_target_live = 0;
    }
    cpl_meta_hmi_stop();   /* the entertainment page's and status bar's texts put back */
    g_app = 0;
}

static const cpl_hmi_ops kHmiOps = {
    CPL_HMI_API_VERSION,
    &hmi_on_connect,
    &hmi_on_disconnect,
    &hmi_on_logs,
    &hmi_on_page_open,
    &hmi_on_phones,
    &hmi_on_dark,
    &hmi_on_keys,
    &hmi_on_focus,
    &hmi_on_visible,
    &hmi_on_location,
    &hmi_ao_loop,
    &hmi_destroy
};
#ifndef CPL_HMI_HOST_TEST
} /* anonymous namespace */
#endif

/* CarPlay's track on the entertainment page, "CarPlay" in the status bar (cpl_meta_hmi.cpp; its own host test, meta_hmi_test). */
#include "cpl_meta_hmi.cpp"
#ifndef CPL_HMI_HOST_TEST
static void meta_sleep_ms(unsigned ms) {
    struct timespec t; t.tv_sec = ms / 1000; t.tv_nsec = (long)(ms % 1000) * 1000000L; nanosleep(&t, 0);
}
static int meta_audio_ours() { return g_route_on; }
static void meta_hmi_bind() {
    CplMetaHmiHost h;
    h.profile = g_iba_profile ? g_iba_profile->name : 0;
    h.xlat = &iba_a;
    h.hmi_pu = g_iba_marshal_ok ? g_iba_pu : 0;
    h.hmi_exec_off = g_iba_pu_exec;
    h.log = &clog;
    h.spawn = &spawn;
    h.sleep_ms = &meta_sleep_ms;
    h.now_playing = &cpl_meta_get_now_playing;
    h.audio_ours = &meta_audio_ours;
    cpl_meta_hmi_start(&h);
}
#endif

extern "C" const cpl_hmi_ops* cicplay_hmi_bind(const cpl_hmi_host* host) {
    if (!host || host->version != CPL_HMI_API_VERSION) return 0;
    g_host = *host;
    g_app = host->app;
    g_hmi_tid = host->hmi_tid;
    g_logs = host->logs_on;
    if (!g_gps_mtx_ready) g_gps_mtx_ready = (pthread_mutex_init(g_gps_mtx, 0) == 0);
    if (!g_ui_mtx_ready) g_ui_mtx_ready = (pthread_mutex_init(g_ui_mtx, 0) == 0);
    if (g_ui_mtx_ready) {
        pthread_mutex_lock(g_ui_mtx);
        g_ui_status_sent = 0; g_ui_status_lang = -1; g_ui_status_app = 0;
        pthread_mutex_unlock(g_ui_mtx);
    }
    auto_runtime_init();
#ifndef CPL_HMI_HOST_TEST
    hmi_bind_cicplay();
    iba_capture_pu();
    meta_hmi_bind();
    /* without popups.on nothing of HmiMain's is patched */
    if (!g_fs.looked && file_exists(CPL_POPUPS_ON)) fs_lookup();
#else
    if (!g_iba_marshal_ok) iba_capture_pu();
#endif
    /* A Bluetooth pairing waits for the code to be confirmed on the pairing page, which opens through the HMI executor.
     * Without the executor the page cannot open: phones pair without a code, as before. */
    bt_phones_pairing_ui(g_iba_marshal_ok);
    if (!g_iba_marshal_ok) clog("pairing: no HMI executor, so no code page: Bluetooth pairs without a code");
    return &kHmiOps;
}

/* Optional exports, found by CPPlugin.so with dlsym (with an older CPPlugin.so they are just not called). */

/* The CIC's mmi.language number. On a change the settings page and the newest status line go out again. */
extern "C" void cicplay_hmi_lang(int cic_lang) {
    int lang = cpl_lang_from_cic(cic_lang);
    if (lang == g_lang) return;
    g_lang = lang;
    if (g_cp_car) g_cp_car(CP_CAR_LANG, lang);
    clog_val("texts: page language (0 en, 1 de, 2 fr, 3 it, 4 es, 5 nl, 6 pt, 7 pl, 8 ru, 9 zh)", lang);
    void* app = g_app;
    if (!app) return;
    if (g_set_shown) set_show(app);
    status_resend(app);
}

/* A status text of CPPlugin.so's own (English): shown translated, and remembered as the newest status line. With
 * app 0 it is only remembered (what the page showed before this library was loaded). */
extern "C" void cicplay_hmi_status(void* app, const char* en) {
    if (app) ui(app, MODEL_STATUS, en);
    else status_remember(en);
}

/* The Settings button and its rows (CPPlugin.so's onSetting, HMI thread): i = action id - 520, 3 for 525, 4 for 526. Returns 1 when
 * CPPlugin.so is to switch logging on or off itself (it owns logs.on and its own flag). */
extern "C" int cicplay_hmi_settings(void* app, int i) {
    return app && i >= 0 && i < SET_ACTIONS ? set_action(app, i) : 0;
}

/* Run a one-shot callback on HmiMain's HMI thread through the executor (used by CPPlugin.so to load its HDD XML
 * when the HDD mounted after CHmiGenMain::start()). Returns 1 if posted, 0 if the executor is not usable. */
extern "C" int cicplay_hmi_run(void (*fn)(void*), void* arg) {
    if (!fn || !g_auto_ready || !g_iba_marshal_ok || auto_is_shutdown()) return 0;
    pthread_mutex_lock(g_auto_mtx);
    g_run_fn = fn;
    g_run_arg = arg;
    g_hmi_jobs |= JOB_RUN;
    pthread_mutex_unlock(g_auto_mtx);
    return auto_request(0);
}
