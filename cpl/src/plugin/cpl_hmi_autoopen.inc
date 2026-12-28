/* cpl_hmi_autoopen.inc: auto-open and its thread's loop (with the reconnects after a USB hang, the Wi-Fi dongle's
 * return, a failed wireless session and Clamp R), the owner's manual sync paused while CarPlay starts, Connect and
 * Disconnect, and Auto-open as the settings page sets it.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= auto-open ======================= */
/* A thread started at create (CPPlugin.cpp ao_thread) asks the starter for io-usb, waits CPL_AUTO_EARLY_DELAY_S when
 * that request was sent (else CPL_AUTO_DELAY_S), loads libcicplay, then:
 *  - stays off unless the HmiMain profile and the HMI executor checks passed
 *    (iba_profile_select(), iba_capture_pu()): Connect must run on the HMI thread;
 *  - stays off if autostart.off exists (Auto-open setting), or if CPPlugin left
 *    autostart.run there (a crash during an automatic start: sh_auto_crash());
 *  - waits for io-usb (CPL_IO_USB): at CIC boot io-usb comes up after this thread starts
 *    (~24 s with the early request; ~40 s if the starter could not be asked). If it goes away,
 *    the watch on it is dropped, and armed anew when it is back;
 *  - loads libcicplay and starts its USB watch (cicplay_watch_start, libusbdi
 *    insertion callback in usb_qnx.c: 05ac:12a8 / 12ac). Not while a session runs. An iPhone
 *    the watch already lists when it arms is looked at at once; otherwise the first look is
 *    CPL_AUTO_SETTLE_MS after io-usb came up. An Apple phone attached (or already there
 *    when it arms) and no session running, no other cicaalive running, at
 *    least CPL_AUTO_COOLDOWN_MS after the last session: write autostart.run
 *    (fsync), start libcicplay's session and auxsrc (ao_ahead()), post Connect to the HMI thread, which goes on with
 *    that session. The page opens when the picture runs
 *    (message("Player started.")); autostart.run goes CPL_AUTO_OK_MS after the first picture,
 *    CPL_AUTO_ALIVE_MS after the start without one (ao_alive()), or when the session has ended (ao_done()).
 *  - CPL_AUTO_MAX_FAILS automatic starts in a row without a picture pause it until
 *    Auto-open is set to On (a phone that fails every time would otherwise
 *    be retried at each re-enumeration). */
/* The automatic start's parts that need nothing of the HMI thread, ahead of its Connect there: that job can wait many
 * seconds for HmiMain's executor while the CIC starts, and the phone's side (the dongle's firmware, Bluetooth, Wi-Fi,
 * pairing) takes longer than everything else. cicplay_start only starts libcicplay's worker thread; do_connect then goes on
 * with the session (keys, poll thread, display), or ao_cancel ends it. Not while a display of the last session is still
 * closing: do_connect refuses then. auxsrc, the DSP link and the decoder probe (prep_start): the session's poll thread takes
 * their results. */
static void ao_ahead() {
    g_bye = 0;                           /* a Disconnect from here on is meant for this start */
    if (!g_cp_start || close_left()) return;
    aux_start(); g_aux_ahead = g_aux_pid != 0;
    if (g_logs) mkdir(CPL_LOGDIR, 0755);
    int rc = g_cp_start();
    if (rc != 0) { clog_val("auto-open: session not started ahead of Connect, rc", rc); return; }
    pthread_mutex_lock(g_auto_mtx); g_ao_ahead = 1; pthread_mutex_unlock(g_auto_mtx);
    clog("auto-open: session started ahead of Connect");
    prep_start();
}
static int g_clamp_off_said = 0;   /* "no automatic start with Clamp R off" said since Clamp R was last seen not off */
static void ao_trigger() {
    if (g_cp_polling || auto_busy_control()) return;
    /* The car's ignition is off (the CIC woken by the doors, or left on after switching off): no automatic start, it would
       only be cut off by the CIC's own power-off. Clamp R on starts it (CPL_CLAMP_DRIVE). */
    if (clamp_off_now()) {
        if (!g_clamp_off_said) { g_clamp_off_said = 1; clog("[cpl.clamp.no_start] Clamp R off: no automatic start until it is on"); }
        return;
    }
    g_clamp_off_said = 0;
    int other = foreign_live();
    if (other) { clog_val("auto-open: a cicaalive that is not ours runs, not starting; pid", other); return; }
    if (!auto_mark_write()) { clog("auto-open: cannot write the marker, not starting"); return; }
    g_ao_running = 1; g_ao_marked = 1; g_ao_trigger_ms = mono_ms();
    g_dongle_again = 0;   /* an automatic Connect, whoever asked for it, is the one the dongle's return wanted */
    ao_ahead();
    if (!hmi_post(JOB_CONNECT_AUTO)) ao_cancel("auto-open: HMI executor refused");
}
/* A phone waiting for an automatic start: dropped if it is our own session's re-enumeration,
   kept while the cooldown after the last session runs, else started (if still there). */
static void ao_take(int* pending) {
    if (!*pending) return;
    if (g_cp_polling || g_ao_running || g_ao_need_unplug) *pending = 0;   /* our own session's re-enumeration */
    else if ((unsigned long)(mono_ms() - g_ao_last_end) >= (unsigned long)CPL_AUTO_COOLDOWN_MS || !g_ao_last_end) {
        *pending = 0;
        if (g_cp_present()) ao_trigger();
    }
}
static int ao_eval() {
    if (!iba_profile_select() || !g_iba_marshal_ok) return AO_NOHMI;
    if (g_ao_crash) return AO_CRASH;
    if (g_ao_off) return AO_OFF;
    if (g_ao_fails >= CPL_AUTO_MAX_FAILS) return AO_PAUSED;
    return AO_ON;
}

/* ---- the owner's manual sync, paused while CarPlay starts ---- */
/* In the first minutes after a CIC start, the media engine (MME) syncs the owner's manual store (CPL_MME_IBA_PATH) at
 * the priority of HmiMain's executor thread while the SH4 is near fully busy, and each HMI job of the display start can
 * wait seconds for that thread. While Auto-open is on and a CarPlay start is near (the armed watch lists an iPhone, an
 * automatic start runs, or a session has no picture yet), the auto-open thread pauses that sync: once per CIC start,
 * only within CPL_MME_WINDOW_MS of the thread's start, and only while the store is syncing. It resumes it on the first
 * of: the picture on for CPL_AUTO_OK_MS; an automatic start that ended without picture or was not made; the end of a
 * session; Auto-open off or disarmed; no CarPlay start CPL_MME_NO_START_MS after the pause; CPL_MME_MAX_MS after the
 * pause; the plugin's end. MME keeps nothing per client (closing the connection does not resume), so every way out
 * resumes explicitly; a CIC restart clears a pause.
 * libmme and libqdb are loaded at run time (HmiMain does not link libmme). MME's calls time out after
 * CPL_MME_API_TIMEOUT_MS. The store is the one row of MME's mediastores table whose mountpath is CPL_MME_IBA_PATH (with
 * or without a trailing slash); with none or several, nothing is paused. Nothing is shown on screen. */
#ifndef ETIMEDOUT
#define ETIMEDOUT 260
#endif
typedef void* (*mme_connect_t)(const char*, unsigned);
typedef int (*mme_hdl_t)(void*);
typedef int (*mme_timeout_t)(void*, unsigned);
typedef int (*mme_status_t)(void*, unsigned long long, void*);
typedef int (*mme_suspend_t)(void*, unsigned long long, int);
typedef int (*mme_resume_t)(void*, unsigned long long);
typedef void* (*qdb_connect_t)(const char*, int);
typedef void* (*qdb_query_t)(void*, int, const char*, ...);
typedef int (*qdb_int_t)(void*);
typedef void* (*qdb_cell_t)(void*, int, int);
enum { MF_CONNECT, MF_DISCONNECT, MF_TIMEOUT, MF_STATUS, MF_SUSPEND, MF_RESUME,
       QF_CONNECT, QF_QUERY, QF_ROWS, QF_CELL, QF_FREE, QF_DISCONNECT, MF_N };
static void* g_mme_fn[MF_N];
enum { MME_IDLE, MME_LOOKUP, MME_READY, MME_PAUSED, MME_DONE };
static volatile int g_mme = MME_IDLE;
static volatile int g_mme_quit = 0;            /* the plugin ends: no pause any more */
static unsigned long long g_mme_msid = 0;
static void* g_mme_h = 0;                      /* MME connection, under g_mme_mtx */
static long g_mme_t0 = 0, g_mme_paused_ms = 0;
static int g_mme_started = 0;                  /* a CarPlay start was seen since the pause */
static int g_mme_resume_fails = 0;
static int g_mme_said = 0;                     /* MME_SAID_*: repeated failures logged once */
/* mme_sync_status_t as u16 words: completed @8, current @10, pending @12 (mme_pass). */
enum { MME_ST_COMPLETED = 4, MME_ST_CURRENT = 5, MME_ST_PENDING = 6 };
enum { MME_SAID_QDB = 1, MME_SAID_QUERY = 2, MME_SAID_ROWS = 4, MME_SAID_STATUS = 8, MME_SAID_CTRL = 16 };
static unsigned long g_mme_mtx[16];
static volatile int g_mme_mtx_ready = 0;
static void mme_fail(const char* what, int rc, int err) {
    char b[160]; unsigned n = put_str(b, 0, "MME: "); n = put_str(b, n, what);
    n = put_str(b, n, " failed, rc="); n = put_int(b, n, rc); n = put_str(b, n, " errno="); n = put_int(b, n, err); b[n] = 0;
    clog(b);
}
/* libmme and libqdb with every function used. 0: something missing (said), nothing is paused in this CIC start. */
static int mme_load() {
    static const char* const kName[MF_N] = {
        "mme_connect", "mme_disconnect", "mme_set_api_timeout", "mme_sync_get_msid_status", "mme_sync_suspend",
        "mme_sync_resume", "qdb_connect", "qdb_query", "qdb_rows", "qdb_cell", "qdb_freeresult", "qdb_disconnect"};
    void* m = dlopen(CPL_MME_LIB, RTLD_NOW);
    if (!m) { clog("MME: " CPL_MME_LIB " not loaded: the owner's manual sync is not paused"); return 0; }
    void* q = dlopen(CPL_QDB_LIB, RTLD_NOW);
    if (!q) { clog("MME: " CPL_QDB_LIB " not loaded: the owner's manual sync is not paused"); return 0; }
    for (int i = 0; i < MF_N; ++i) {
        g_mme_fn[i] = dlsym(i < QF_CONNECT ? m : q, kName[i]);
        if (g_mme_fn[i]) continue;
        char b[112]; unsigned n = put_str(b, 0, "MME: no "); n = put_str(b, n, kName[i]);
        n = put_str(b, n, ": the owner's manual sync is not paused"); b[n] = 0; clog(b);
        return 0;
    }
    return 1;
}
/* MME's id of the owner's manual store, from its database. 1: found (logged with the mountpath). */
static int mme_lookup() {
    static const char kPath[] = CPL_MME_IBA_PATH;
    void* db = ((qdb_connect_t)g_mme_fn[QF_CONNECT])(CPL_MME_QDB, 0);
    if (!db) {
        int e = errno;
        if (!(g_mme_said & MME_SAID_QDB)) { g_mme_said |= MME_SAID_QDB; mme_fail("qdb_connect " CPL_MME_QDB, -1, e); }
        return 0;
    }
    /* qdb_query formats its text as printf does: "%%" is LIKE's "%". msid as text: no assumption on how qdb hands out
       an INTEGER cell. */
    void* r = ((qdb_query_t)g_mme_fn[QF_QUERY])(db, 0, "SELECT msid||'', mountpath FROM mediastores WHERE mountpath LIKE '"
                                                CPL_MME_IBA_PATH "%%' AND available=1");
    int e = errno;
    int rows = r ? ((qdb_int_t)g_mme_fn[QF_ROWS])(r) : -1;
    int matching = 0; unsigned long long id = 0; char seen[96]; seen[0] = 0;
    for (int i = 0; i < rows && i < 16; ++i) {
        const char* s = (const char*)((qdb_cell_t)g_mme_fn[QF_CELL])(r, i, 0);
        const char* mp = (const char*)((qdb_cell_t)g_mme_fn[QF_CELL])(r, i, 1);
        if (!s || !mp) continue;
        if (!seen[0]) copy_str(seen, mp, sizeof seen);
        unsigned k = 0; while (kPath[k] && mp[k] == kPath[k]) ++k;
        if (kPath[k] || !(mp[k] == 0 || (mp[k] == '/' && mp[k + 1] == 0))) continue;   /* another store below the same path */
        unsigned long long v = 0; unsigned d = 0;
        for (; d < 19 && s[d] >= '0' && s[d] <= '9'; ++d) v = v * 10 + (unsigned)(s[d] - '0');
        if (!d || s[d] || !v) continue;   /* msid 0 means every store to MME */
        ++matching; id = v; copy_str(seen, mp, sizeof seen);
    }
    if (r) ((qdb_int_t)g_mme_fn[QF_FREE])(r);
    ((qdb_int_t)g_mme_fn[QF_DISCONNECT])(db);
    char b[240]; unsigned n;   /* the longest line: ~90 + the mountpath (< 96) */
    if (matching == 1) {
        g_mme_msid = id;
        n = put_str(b, 0, "MME: owner's manual store msid="); n = put_int(b, n, (int)id);
        n = put_str(b, n, " mountpath="); n = put_str(b, n, seen); b[n] = 0; clog(b);
        return 1;
    }
    if (rows < 0) {
        if (!(g_mme_said & MME_SAID_QUERY)) { g_mme_said |= MME_SAID_QUERY; mme_fail("mediastores query", -1, e); }
    } else if (!(g_mme_said & MME_SAID_ROWS)) {
        g_mme_said |= MME_SAID_ROWS;
        n = put_str(b, 0, "MME: no single owner's manual store (yet), tried each second: rows="); n = put_int(b, n, rows);
        n = put_str(b, n, " matching="); n = put_int(b, n, matching);
        n = put_str(b, n, " mountpath="); n = put_str(b, n, seen); b[n] = 0; clog(b);
    }
    return 0;
}
static void mme_close_locked() {
    if (g_mme_h) ((mme_hdl_t)g_mme_fn[MF_DISCONNECT])(g_mme_h);
    g_mme_h = 0;
}
/* Under g_mme_mtx, paused. 1: done with it (resumed, or given up after CPL_MME_RESUME_TRIES failures). */
static int mme_resume_locked(const char* why) {
    int rc = ((mme_resume_t)g_mme_fn[MF_RESUME])(g_mme_h, g_mme_msid);
    if (rc != 0) {
        mme_fail("sync_resume", rc, errno);
        if (++g_mme_resume_fails < CPL_MME_RESUME_TRIES) return 0;
        clog_val("MME: sync_resume failed every time, the owner's manual sync stays paused until the CIC restarts; tries",
                 g_mme_resume_fails);
    } else {
        char b[160]; unsigned n = put_str(b, 0, "MME: sync resumed ("); n = put_str(b, n, why); n = put_str(b, n, ")"); b[n] = 0;
        clog(b);
    }
    mme_close_locked();
    g_mme = MME_DONE;
    return 1;
}
/* Paused: the reason to resume now, or 0. */
static const char* mme_why(int armed, long now) {
    if (!armed) return "Auto-open off or disarmed";
    if (g_live_disp && g_session_shown && (unsigned long)(now - g_live_disp_ms) > (unsigned long)CPL_AUTO_OK_MS) return "picture on";
    int end = g_mme_ao_end;
    if (end == MME_AO_SHOWN) return "picture on";
    if (end == MME_AO_NO_PICTURE) return "automatic start without picture";
    if (end == MME_AO_NOT_MADE && !g_cp_polling) return "automatic start not made";
    if (g_ao_last_end && g_ao_last_end - g_mme_paused_ms >= 0) return "session ended";
    if (g_cp_polling || g_ao_running) g_mme_started = 1;
    unsigned long since = (unsigned long)(now - g_mme_paused_ms);
    if (!g_mme_started && since >= (unsigned long)CPL_MME_NO_START_MS) return "no CarPlay start";
    if (since >= (unsigned long)CPL_MME_MAX_MS) return "time cap";
    return 0;
}
/* Each pass of the auto-open thread. on: Auto-open is on (ao_eval); watching: the USB watch is armed. */
static void mme_pass(int on, int watching) {
    if (g_mme == MME_DONE || g_mme_quit || !g_mme_mtx_ready) return;
    long now = mono_ms();
    if (g_mme == MME_PAUSED) {
        const char* why = mme_why(on && watching, now);
        if (!why) return;
        pthread_mutex_lock(g_mme_mtx);
        if (g_mme == MME_PAUSED) mme_resume_locked(why);
        pthread_mutex_unlock(g_mme_mtx);
        return;
    }
    if (!on) return;                                   /* Auto-open off or paused: MME is not touched */
    if ((unsigned long)(now - g_mme_t0) > (unsigned long)CPL_MME_WINDOW_MS) {
        if (g_mme_said & MME_SAID_CTRL && !g_mme_h && g_mme == MME_READY) clog("MME: no " CPL_MME_CTRL " in the start window: the owner's manual sync is not paused");
        else if (g_mme == MME_LOOKUP) clog("MME: owner's manual store not found in the start window: its sync is not paused");
        else if (g_mme == MME_READY) clog("MME: start window over, the owner's manual sync was not paused (not syncing while a CarPlay start was near)");
        pthread_mutex_lock(g_mme_mtx); mme_close_locked(); g_mme = MME_DONE; pthread_mutex_unlock(g_mme_mtx);
        return;
    }
    if (g_mme == MME_IDLE && !watching) { g_mme_t0 = now; return; }   /* nothing of MME before io-usb is there: a slow answer would hold up the arming */
    if (g_mme == MME_IDLE) { if (!mme_load()) { g_mme = MME_DONE; return; } g_mme = MME_LOOKUP; }
    if (g_mme == MME_LOOKUP) { if (!mme_lookup()) return; g_mme = MME_READY; }
    /* a CarPlay start is near: a session without its picture yet, an automatic start, or an iPhone the watch lists
       that is not the one a session already ran with */
    int near = g_cp_polling ? !g_session_shown
                            : g_ao_running || (!g_ao_need_unplug && g_cp_present && g_cp_present());
    if (!watching || !near) return;
    if (!g_mme_h) {
        void* h = ((mme_connect_t)g_mme_fn[MF_CONNECT])(CPL_MME_CTRL, 0);
        if (!h) {   /* not there yet: MME makes it after its database answers. Tried again in each pass of the window. */
            int e = errno;
            if (!(g_mme_said & MME_SAID_CTRL)) { g_mme_said |= MME_SAID_CTRL; mme_fail("mme_connect " CPL_MME_CTRL " (tried each second)", -1, e); }
            return;
        }
        clog("MME: connected to " CPL_MME_CTRL);
        int rc = ((mme_timeout_t)g_mme_fn[MF_TIMEOUT])(h, CPL_MME_API_TIMEOUT_MS);
        if (rc != 0) { mme_fail("mme_set_api_timeout", rc, errno); ((mme_hdl_t)g_mme_fn[MF_DISCONNECT])(h); g_mme = MME_DONE; return; }
        pthread_mutex_lock(g_mme_mtx);
        if (g_mme_quit) ((mme_hdl_t)g_mme_fn[MF_DISCONNECT])(h);
        else g_mme_h = h;
        pthread_mutex_unlock(g_mme_mtx);
    }
    pthread_mutex_lock(g_mme_mtx);
    if (g_mme_h && !g_mme_quit && g_mme == MME_READY) {
        /* mme_sync_status_t: u64 msid, u16 completed @8, current @10, pending @12 (24 bytes); zeros: not syncing */
        unsigned short st[16];
        for (int i = 0; i < 16; ++i) st[i] = 0;
        int rc = ((mme_status_t)g_mme_fn[MF_STATUS])(g_mme_h, g_mme_msid, st);
        int e = errno;
        if (rc != 0) {
            if (!(g_mme_said & MME_SAID_STATUS)) { g_mme_said |= MME_SAID_STATUS; mme_fail("sync_get_msid_status", rc, e); }
        } else if (st[MME_ST_CURRENT]) {
            rc = ((mme_suspend_t)g_mme_fn[MF_SUSPEND])(g_mme_h, g_mme_msid, 0);
            e = errno;
            /* A timeout leaves it unknown whether MME took it: taken as paused, so that it is resumed. */
            if (rc == 0 || e == ETIMEDOUT || e == EINTR) {
                g_mme = MME_PAUSED; g_mme_paused_ms = mono_ms(); g_mme_ao_end = MME_AO_NONE; g_mme_resume_fails = 0;
                g_mme_started = g_cp_polling || g_ao_running;
                if (rc != 0) mme_fail("sync_suspend (taken as suspended)", rc, e);
                char b[160]; unsigned n = put_str(b, 0, "MME: sync suspended (completed "); n = put_int(b, n, st[MME_ST_COMPLETED]);
                n = put_str(b, n, ", current "); n = put_int(b, n, st[MME_ST_CURRENT]); n = put_str(b, n, ", pending "); n = put_int(b, n, st[MME_ST_PENDING]);
                n = put_str(b, n, ")"); b[n] = 0; clog(b);
            } else {
                mme_fail("sync_suspend", rc, e);
                mme_close_locked(); g_mme = MME_DONE;
            }
        }
    }
    pthread_mutex_unlock(g_mme_mtx);
}
/* The plugin ends (hmi_destroy, or the auto-open thread's end): a pause is resumed now, nothing is paused after. */
static void mme_stop(const char* why) {
    if (!g_mme_mtx_ready) return;
    pthread_mutex_lock(g_mme_mtx);
    g_mme_quit = 1;
    while (g_mme == MME_PAUSED && !mme_resume_locked(why)) {}
    mme_close_locked(); g_mme = MME_DONE;
    pthread_mutex_unlock(g_mme_mtx);
}

/* ---- the auto-open thread's loop (hmi_ao_loop) ---- */
/* The auto-open thread's second, cut short as soon as io-usb is there (waiting for it: usb_ms 0) or the settle is over. */
static int ao_settled(long armed, long usb_ms) {
    long now = mono_ms();
    /* After a session the phone comes back as a new device, seconds later: then the whole settle from the arming on. */
    if (g_ao_last_end || g_ao_need_unplug) usb_ms = armed;
    return (unsigned long)(now - usb_ms) >= (unsigned long)CPL_AUTO_SETTLE_MS && (unsigned long)(now - armed) >= (unsigned long)CPL_AUTO_ARMED_MS;
}
enum { AO_STEPS = 5, AO_STEP_NS = 200000000 };   /* the auto-open thread's second, in steps */
static void ao_wait(int for_usb, int for_settle, long armed, long usb_ms) {
    if (!for_usb && !for_settle) { sleep(1); return; }
    for (int i = 0; i < AO_STEPS; ++i) {
        struct timespec t = {0, AO_STEP_NS}; nanosleep(&t, 0);
        if (for_usb ? file_exists(CPL_IO_USB) : ao_settled(armed, usb_ms)) return;
    }
}
static void hmi_ao_loop(volatile int* quit_flag) {
    if (!quit_flag || *quit_flag || !g_app) return;
    g_ao_off = file_exists(CPL_AUTO_OFF);
    g_ao_crash = file_exists(CPL_AUTO_MARK);
    if (g_ao_crash) clog("auto-open: autostart.run is there (CPPlugin took it for a crash) -> off");
    /* early: the watch listed an iPhone when it armed, so it is looked at before the settle; io-usb's
       own reports of that phone, if they come during the settle, are then not a new plug-in. */
    int watching = 0, pending = 0, last = 0, waiting = 0, early = 0;
    long armed = 0, tried = 0, usb_ms = 0;   /* usb_ms: io-usb first seen (again), 0 not there */
    int first = 1, said_wait = 0;
    /* An unplugged Wi-Fi dongle's return (g_dongle_again). dwatch: a USB watch of its own, when auto-open has none.
       dw_on: dw_arr (the arrivals count) taken from the watch running now; dw_seen: an arrival since, dw_gone: the dongle
       seen not listed; dw_ms: the last change. */
    int dwatch = 0, dw_on = 0, dw_arr = 0, dw_seen = 0, dw_gone = 0;
    long dw_ms = 0;
    void* self = dlopen(0, RTLD_NOW);
    if (!g_mme_mtx_ready) g_mme_mtx_ready = pthread_mutex_init(g_mme_mtx, 0) == 0;
    g_mme_t0 = mono_ms();
    while (!(*quit_flag) && g_app) {
        int st = ao_eval();
        int on = st == AO_ON;
        int usb = file_exists(CPL_IO_USB);
        if (!usb) { g_ao_usb_tries = 0; usb_ms = 0; }      /* io-usb's next start counts anew */
        else if (!usb_ms) {
            usb_ms = mono_ms(); if (!usb_ms) usb_ms = 1;
            if (!first) clog("[cpl.iousb.up] io-usb up");   /* there at the loop's start: CPPlugin has said it */
        }
        first = 0;
        /* Auto-open on while the dongle's own watch runs: it takes that watch over (one watch at a time). */
        if (dwatch && st == AO_ON) {
            dwatch = 0; watching = 1; g_ao_usb_tries = 0; armed = mono_ms();
            last = g_cp_arrivals(); pending = early = 0; clog("auto-open armed (on the Wi-Fi dongle's watch)");
        }
        if (dwatch && !usb && !g_cp_polling) { g_cp_watch_stop(); dwatch = dw_on = 0; clog("Wi-Fi dongle: io-usb gone, watch stopped"); }
        if (st == AO_ON && !watching && !g_ao_lib_failed && !g_cp_polling && usb &&
            (!g_ao_usb_tries || (unsigned long)(mono_ms() - tried) >= (unsigned long)CPL_AUTO_USB_RETRY_MS)) {
            if (!load_lib(0) || !g_cp_watch_start) { g_ao_lib_failed = 1; clog("auto-open: libcicplay not usable"); }
            else if (g_cp_watch_start() != 0) {
                tried = mono_ms();
                clog_val("auto-open: io-usb is up but no USB watch, attempt", ++g_ao_usb_tries);
                if (g_ao_usb_tries >= CPL_AUTO_USB_TRIES) g_ao_lib_failed = 1;
            } else {
                watching = 1; g_ao_usb_tries = 0; armed = mono_ms();
                last = g_cp_arrivals(); pending = g_cp_present(); clog_val("auto-open armed, iPhone present", pending);
                /* Only a cabled iPhone is started early: with just the wireless dongle listed, the cabled phone's
                   report may still come during the settle, and a Connect before it would go wireless. */
                early = pending && g_cp_wired && g_cp_wired();
            }
        } else if (watching && st != AO_ON) { g_cp_watch_stop(); watching = 0; pending = early = 0; clog("auto-open disarmed"); }
        /* io-usb gone: the connection to it is dead (a Connect would reuse it). Not under a session. */
        else if (watching && !usb && !g_cp_polling && !g_ao_ahead) { g_cp_watch_stop(); watching = 0; pending = early = 0; clog("auto-open: io-usb gone, disarmed"); }
        if (st == AO_ON && !watching && !usb) { if (!waiting) { waiting = 1; clog("auto-open: waiting for io-usb"); } }
        else waiting = 0;
        if (st == AO_ON && g_ao_lib_failed) st = AO_NOLIB;
        else if (st == AO_ON && !watching) st = AO_WAIT;
        if (st != g_ao_state) { g_ao_state = st; set_auto_changed(); }
        /* Connect posted but not run: while the CIC starts the job can wait longer than the phone takes to connect, so its
           session is kept while it lives. Given up when there is none, or HmiMain's executor never answers. The marker
           goes as in a session without a picture (ao_alive). */
        if (g_ao_running && !g_cp_polling) {
            unsigned long since = (unsigned long)(mono_ms() - g_ao_trigger_ms);
            if (g_ao_marked && since > (unsigned long)CPL_AUTO_ALIVE_MS) {
                g_ao_marked = 0; unlink(CPL_AUTO_MARK); unlink(CPL_AUTO_RETRY); clog("auto-open: marker removed, Connect still waits");
            }
            if (since > (unsigned long)(ao_waits() ? CPL_AUTO_JOB_MAX_MS : CPL_AUTO_JOB_MS)) ao_cancel("auto-open: Connect did not run on the HMI thread");
            else if (since > (unsigned long)CPL_AUTO_JOB_MS && !said_wait) { said_wait = 1; clog("auto-open: Connect still waits for the HMI thread; the phone's session goes on"); }
        } else said_wait = 0;
        int settled = watching && ao_settled(armed, usb_ms);
        /* The phone was there when the watch armed: start it now, not after the settle. */
        if (watching && !settled && early) ao_take(&pending);
        if (settled) {
            int n = g_cp_arrivals();
            /* Arrivals counted during the settle after an early look are io-usb reporting the phone it
               already listed (or our session's re-enumeration): that phone has had its one look. */
            if (n != last && early) { last = n; clog("auto-open: iPhone reported again after arming, taken as seen"); }
            else if (n != last) { last = n; pending = 1; clog("auto-open: iPhone attached"); }
            early = 0;
            /* After a session (also after Disconnect) only a new plug-in counts: the phone
               re-enumerates when a session switches it to CarPlay mode or lets it go. */
            if (g_ao_need_unplug && !g_cp_polling && !g_cp_present()) { g_ao_need_unplug = 0; clog("auto-open: iPhone unplugged"); }
            ao_take(&pending);
        }
        /* After a USB hang. Tried each second while the old picture is still closing, then given up. */
        if (g_usb_again && !g_cp_polling && !g_ao_running) {
            unsigned long since = (unsigned long)(mono_ms() - g_usb_again_ms);
            if (since > (unsigned long)CPL_USB_AGAIN_GIVE_UP_MS) { g_usb_again = 0; clog("USB hang: not reconnected, press Connect"); }
            else if (since >= (unsigned long)CPL_AUTO_COOLDOWN_MS) {
                ao_trigger();
                if (g_ao_running) { g_usb_again = 0; ++g_usb_agains; clog("USB hang: connecting again"); }
            }
        }
        /* After a USB hang the phone was unplugged and plugged in again, and io-usb reported neither (libcicplay reads
           the port; only while the hang is not settled). Connected, whatever Auto-open says: the open switches the
           port off and on. Within the same count as the reconnects after a hang; not after Disconnect. */
        if (g_cp_usb_replug && !g_cp_polling && !g_ao_running && !g_usb_again && !g_bye &&
            g_usb_agains < CPL_USB_AGAIN_MAX && g_cp_usb_replug()) {
            ao_trigger();
            if (g_ao_running) { ++g_usb_agains; clog("USB hang: plugged in again, io-usb did not see it: connecting"); }
        }
        /* The Wi-Fi dongle unplugged in a session: connect again once it is back (seen gone, or a new arrival) and has
           stayed CPL_DONGLE_SETTLE_MS. Not while a cabled iPhone is listed: that Connect would go wired. */
        if (g_dongle_again && !g_cp_polling && !g_ao_running) {
            long now = mono_ms();
            if ((unsigned long)(now - g_dongle_again_ms) > (unsigned long)CPL_DONGLE_AGAIN_MS) {
                g_dongle_again = 0; clog("Wi-Fi dongle: not back in 10 min, press Connect");
            } else if (!watching && !dwatch && usb) {
                if (g_cp_watch_start && g_cp_watch_start() == 0) { dwatch = 1; dw_on = 0; clog("Wi-Fi dongle: watching for its return"); }
                else { g_dongle_again = 0; clog("Wi-Fi dongle: no USB watch, press Connect"); }
            }
            if (g_dongle_again && (watching || dwatch)) {
                int arr = g_cp_arrivals();
                if (!dw_on) { dw_on = 1; dw_arr = arr; dw_seen = dw_gone = 0; dw_ms = now; }
                if (arr != dw_arr) { dw_arr = arr; dw_seen = 1; dw_ms = now; clog_val("Wi-Fi dongle: plugged in, arrivals", arr); }
                if (!g_cp_present()) { if (!dw_gone) { dw_gone = 1; clog("Wi-Fi dongle: gone"); } dw_ms = now; }
                else if (g_cp_wired && g_cp_wired()) dw_ms = now;
                else if ((dw_seen || dw_gone) && (unsigned long)(now - dw_ms) >= (unsigned long)CPL_DONGLE_SETTLE_MS) {
                    ao_trigger();
                    if (g_ao_running) clog("Wi-Fi dongle back: connecting again");
                }
            }
        }
        /* A wireless session that failed (g_wl_again): once more after the cooldown, only while Auto-open is on, the watch
           armed, the dongle listed and no cabled iPhone (that Connect would go wired). */
        if (g_wl_again && !g_cp_polling && !g_ao_running) {
            unsigned long since = (unsigned long)(mono_ms() - g_wl_again_ms);
            if (since > (unsigned long)CPL_WL_AGAIN_GIVE_UP_MS) { g_wl_again = 0; clog("[cpl.wl.again_given_up] wireless session failed: not reconnected, press Connect"); }
            else if (ao_eval() != AO_ON) { g_wl_again = 0; clog("[cpl.wl.again_off] wireless session failed: Auto-open is off or paused, CarPlay waits for Connect"); }
            else if (watching && since >= (unsigned long)CPL_AUTO_COOLDOWN_MS && g_cp_present() && !(g_cp_wired && g_cp_wired())) {
                ao_trigger();
                if (g_ao_running) { g_wl_again = 0; clog("[cpl.wl.again] wireless session failed: connecting again"); }
            }
        }
        if (!g_dongle_again) dw_on = 0;
        if (dwatch && !g_dongle_again && !g_cp_polling && !g_ao_running) { g_cp_watch_stop(); dwatch = 0; }
        /* Clamp R: a session held for a call ends with the call; Clamp R on after its disconnect connects once more. The
           phone is still there, so there is no unplug to wait for. */
        clamp_install(self);
        clamp_tick();
        if (g_clamp_again && !g_cp_polling && !g_ao_running) {
            unsigned long since = (unsigned long)(mono_ms() - g_clamp_again_ms);
            /* asked anew: Clamp R on reset g_ao_fails (a paused Auto-open is on again) after this pass's ao_eval */
            if (ao_eval() != AO_ON) { g_clamp_again = 0; clog("[cpl.clamp.no_auto] Clamp R on: Auto-open is off, CarPlay waits for Connect"); }
            else if (since > (unsigned long)CPL_CLAMP_AGAIN_GIVE_UP_MS) { g_clamp_again = 0; clog("Clamp R on: not reconnected, press Connect"); }
            else if (watching && (unsigned long)(mono_ms() - g_ao_last_end) >= (unsigned long)CPL_AUTO_COOLDOWN_MS &&
                     g_cp_present && g_cp_present()) {
                g_clamp_again = 0;
                ao_trigger();
                clog(g_ao_running ? "Clamp R on: connecting again" : "Clamp R on: the automatic Connect did not start");
            }
        }
        /* after this pass's Connect: the database lookup must not delay it */
        mme_pass(on, watching);
        ao_wait(st == AO_WAIT && on && !watching && !usb_ms, watching && !ao_settled(armed, usb_ms), armed, usb_ms);
    }
    mme_stop("plugin quit");
    if ((watching || dwatch) && g_cp_watch_stop) g_cp_watch_stop();
}

/* ---- Connect and Disconnect; Auto-open as the settings page sets it ---- */
static void hmi_on_connect(void* app) {
    do_connect(app, 0);
}
static void hmi_on_disconnect(void* app) {
    g_bye = 1; g_usb_again = 0; g_dongle_again = 0; g_wl_again = 0;
    clamp_user();
    if (g_cp_busy && g_cp_busy() && g_cp_input) { g_cp_input(CICPLAY_IN_BYEBYE, 0, 0); clog("Disconnect pressed"); }
    else if (!g_cp_polling) close_retry(app);
}
/* Auto-open as the settings page sees it: off also after a crash or while paused. */
static int ao_is_off() {
    int s = g_ao_state;
    return s == AO_WAIT ? file_exists(CPL_AUTO_OFF) || file_exists(CPL_AUTO_MARK)
         : s == AO_NOHMI ? g_ao_off || g_ao_crash
                         : s == AO_OFF || s == AO_CRASH || s == AO_PAUSED;
}
/* 1 ok; 0 its files could not be changed: auto-open then stays as it is. */
static int ao_set(int on) {
    if (on) {
        if (!g_ao_running) unlink(CPL_AUTO_MARK);
        unlink(CPL_AUTO_RETRY); unlink(CPL_AUTO_OFF);
        if (file_exists(CPL_AUTO_OFF) || (!g_ao_running && file_exists(CPL_AUTO_MARK))) return 0;
        g_ao_off = 0; g_ao_crash = 0; g_ao_fails = 0; g_ao_usb_tries = 0; g_ao_lib_failed = 0;
        g_ao_state = AO_WAIT;   /* the auto-open thread tells within a second how it is */
        clog("Auto-open on");
        return 1;
    }
    if (!touch(CPL_AUTO_OFF, 1)) return 0;
    g_ao_off = 1; g_ao_state = AO_OFF;
    clog("Auto-open off");
    return 1;
}
