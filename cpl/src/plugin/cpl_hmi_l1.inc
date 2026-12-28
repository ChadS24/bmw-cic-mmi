/* cpl_hmi_l1.inc: the native 1280x480 picture route (L1), the native flow's steps (iba_do), our jobs on HmiMain's
 * HMI executor (iba_capture_pu, iba_queue), route_set, and the automatic flow's state and HMI job flags (its tick and
 * worker: cpl_hmi_background.inc).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= native 1280x480 route (L1) ======================= */
/* The only way to the screen.
 * libcicplay offers the phone 1280x480 when its mailbox is ready (cicplay_rgb_offered). At the show step (0x80 granted,
 * cicaalive spawned) cicplay_rgb_start() makes two UYVY surfaces on hardware layer L1 (gf 6) on this (HMI) thread and
 * gives the DSP their bus addresses through the mailbox; libcicplay's flip thread puts each DSP picture on L1. Here,
 * every tick (HMI thread):
 *  - first DSP picture (SHOWING): menu alpha 0, the show list {CPL_L1_CID_NONE} (re-asserted every 500 ms by
 *    menu_hold, each followed by cicplay_l1_assert), then cicplay_l1_take: the capture unbound, L1 ours. Until then
 *    nothing of ours is on screen and the capture is bound as always;
 *    The first picture does not wait for that tick, which can be seconds late while the CIC starts: cicplay_l1_arm at the
 *    show step, and libcicplay shows the list and takes L1 itself when it flips the first picture, if l1_auto allows it.
 *    The tick then does the rest (menu alpha, page guard);
 *  - while our picture is on screen libcicplay asks l1_auto every 20 ms and gives the screen back itself when a camera or
 *    parking view is there or the user left: a tick can be seconds late, and L1 covers everything of HmiMain's;
 *  - HmiMain shows cid 28 (camera, DVD/TV/AUX video: libcicplay's hook hands back before its list and BLOCKs) or the
 *    video layer 26 counter is on: our list released, the picture back once that is over (l1_lost, rgb_show);
 *  - every way the screen goes back to the HMI (menu_restore, cam_tick, destroy) hands L1 back first;
 *  - not offered, start failed (no L1), FAILED (no DSP picture within 8 s, an L1 error; the capture bound back by
 *    libcicplay), no picture within CPP_RGB_WAIT_MS, show list refused: the display stops with a status text and a
 *    log line. Nothing else is tried; the next start is the user's (Connect);
 *  - display stop: cicplay_rgb_stop() (L1 handed back, enable 0) and the HMI list back at once (rgb_hide), the
 *    surfaces freed later in cicplay_rgb_poll, after cicaalive ended and 0x80 is released, once the DSP is idle (kept
 *    ticking for it). */
#define CPP_RGB_IDLE_WAIT_MS 10000   /* a stop whose DSP is still busy this long after it: the surfaces kept (rgb_tick) */
#define CPP_RGB_WAIT_MS 20000   /* never shown this long after the start: libcicplay's 8 s do not run while it waits for the DSP of the last display */
static int rgb_lib() { return g_cp_rgb_offered && g_cp_rgb_start && g_cp_rgb_poll && g_cp_rgb_stop && g_cp_l1_state; }
static void rgb_stop_lib(const char* why) {
    clog(why);
    g_cp_rgb_stop();
    g_rgb_active = 0;
    g_rgb_pending = 1; g_rgb_pending_ms = mono_ms();
}
/* Why no display can start now; 0 if it can. */
static const char* rgb_missing() {
    if (!rgb_lib()) return CPL_MSG_PIC_LIB_OLD;
    if (g_cp_rgb_offered()) return 0;
    return CPL_MSG_PIC_NO_ROUTE;
}
/* The user has left the display (focus or page lost, MENU, RADIO): the poll thread hides or stops it. */
static int user_left() { return g_live_disp && !g_live_user; }
/* Why the display's session is over, 0 while it is on: Disconnect pressed (g_bye, set on the HMI thread, where our jobs
 * run too), the session's poll thread gone, or libcicplay's session ended (cicplay_busy, cleared by its worker). Flags
 * only: any thread. A job of ours can run many seconds after it was queued (HmiMain's executor held one 16 s in the CIC's
 * start-up load, past a Disconnect); it then starts, shows and takes nothing for that session (auto_tick, rgb_show). */
static const char* session_over() {
    if (g_bye) return "Disconnect pressed";
    if (!g_cp_polling || !g_cp_busy || !g_cp_busy()) return "the session ended";
    return 0;
}
/* The one line for a job that found its session over: why, what it did instead, and the command it carried (-1: none
 * given). */
static void clog_over(const char* why, const char* did, int command) {
    if (!g_logs) return;
    char b[200]; unsigned n = put_str(b, 0, "[cpl.display.after_session_end] display job after the session's end (");
    n = put_str(b, n, why); n = put_str(b, n, ") -> "); n = put_str(b, n, did);
    if (command >= 0) { n = put_str(b, n, "; its command (0 none, 1 start, 5 hide, 6 show)="); n = put_int(b, n, command); }
    b[n] = 0; clog(b);
}
/* HMI thread: a show (rgb_show, disp_show) found the session over: nothing was shown, and auto_tick stops the display at
 * the end of this tick. */
static int g_over_stop = 0;
/* 1 if the session is over: the show is not done, the display stops (logged once). */
static int show_refused_over() {
    const char* over = session_over();
    if (!over) return 0;
    if (!g_over_stop) clog_over(over, "picture not shown, L1 not taken, stop display", -1);
    g_over_stop = 1;
    return 1;
}
/* libcicplay's flip thread (cicplay_l1_arm), its L1 mutex held: no call into libcicplay, no log, only memory read. May
 * our picture be on screen now: what rgb_tick and rgb_show check, without L1's own state (libcicplay's). Asked at the
 * first picture and from then on every 20 ms: a no gives the screen back at once, however late our next job comes.
 * After Disconnect (g_bye, until the next Connect) always no: libcicplay shows its own picture again when this says yes,
 * so a session the user ended would otherwise stay on screen until a stalled job of ours runs. */
static int l1_auto(int ev) {
    if (ev == CPL_L1AUTO_SHOWN) { g_session_shown = 1; return 1; }
    if (g_bye) return 0;
    if (g_cam_b && cam_view_mem()) {
        if (!g_cam_seen) { g_cam_seen_app = cam_app(); g_cam_seen = 1; }
        return 0;
    }
    if (!g_iba_layer || g_disp_hidden || *(volatile unsigned long*)iba_a(kIbaVideoLayerCounter) != 0) return 0;
    return !(user_left() || (g_cam_b && (g_cam || (g_cam_left && !g_live_user))));
}
static int rgb_show() {
    if (show_refused_over()) return 1;
    if (user_left() || (g_cam_b && (g_cam || cam_view() || (g_cam_left && !g_live_user)))) return 1;   /* shown later: rgb_tick tries every tick */
    int l1 = g_cp_l1_state();
    /* not while HmiMain shows the camera / video (cid 28) or the video layer 26 is on, nor without a running route:
       later, by rgb_tick */
    if (l1 == CPL_L1ST_OFF || l1 == CPL_L1ST_BLOCKED || *(unsigned long*)iba_a(kIbaVideoLayerCounter) != 0) return 1;
    if (menu_hide() != 0) return 0;
    g_rgb_shown = 1; g_session_shown = 1;
    /* popups.on: each of HmiMain's lists while the picture is up garbled it for a frame or two; ours stays instead */
    if (g_cp_l1_keep_list) g_cp_l1_keep_list(g_hmi_alpha ? CPL_L1_CID_MENU : 0);
    int rc = g_cp_l1_take();
    clog_val("L1: take (0 taken: capture unbound, picture on L1; 1 later by libcicplay; -1 failed -> display stops)", rc);
    /* the take hands libcicplay's checks on if an earlier session (without popups.on) armed them; they would put {29} back */
    if (g_hmi_alpha && g_cp_l1_auto_end) g_cp_l1_auto_end();
    return 1;   /* a failed take: libcicplay's route FAILED at its next poll (capture bound), rgb_tick stops the display */
}
/* L1 taken from us by HmiMain (cid 28: camera, video) or the video layer 26 on: our list goes, the menu alpha back,
 * no list of ours (HmiMain's own is on screen); the picture comes back by rgb_show once that is over. */
static void l1_lost(const char* why) {
    l1_release(why);
    g_rgb_shown = 0;
    if (!g_menu_hidden) return;
    g_menu_hidden = 0;
    if (g_cam_b) cam_give_back();
    else if (g_menu_idx >= 0 && g_iba_mgr) {
        unsigned long* vt = *(unsigned long**)g_iba_mgr;
        typedef void (*SetAlpha)(void*, unsigned, unsigned);
        ((SetAlpha)vt[lm_slot(LM_SLOT_SET_ALPHA)])(g_iba_mgr, (unsigned)g_menu_idx, g_menu_saved); g_menu_idx = -1;
    }
    clog_val("L1: our list released, HmiMain's on screen; re-asserts", g_menu_reasserts);
    g_menu_reasserts = 0; g_menu_last = 0;
}
/* HMI list and menu alpha back (the route itself goes on). */
static void rgb_hide() { menu_restore(); g_rgb_shown = 0; }
/* Show step (HMI thread). 0 ok, else why not (status text). */
static const char* rgb_begin() {
    g_rgb_shown = 0; g_rgb_seen = 0; g_rgb_last = -9; g_rgb_begin_ms = mono_ms();
    g_cam_app = -1; g_cam_left = 0;
    const char* why = rgb_missing();
    if (why) return why;
    if (!lmgr_show_fn()) return CPL_MSG_PIC_NO_LAYERMGR;
    int rc = g_cp_rgb_start();
    clog_val("RGB: cicplay_rgb_start rc (0 ok; cicplay.log has the steps)", rc);
    if (rc != 0) return CPL_MSG_PIC_SETUP_FAILED;
    g_rgb_active = 1; g_rgb_pending = 0;   /* shown at the first DSP picture */
    /* libcicplay's own show puts up {29}, without the HMI: with popups.on our job shows the picture, with {0x100} */
    if (g_cp_l1_arm && file_exists(CPL_POPUPS_ON)) clog("L1: popups.on: our next job shows the first picture (libcicplay's own show not armed)");
    else if (g_cp_l1_arm) clog_val("L1: libcicplay shows the first picture itself (0 armed, -1 our next job does)", g_cp_l1_arm(&l1_auto));
    return 0;
}
/* 0, or why the display has to stop (status text). */
static const char* rgb_tick() {
    if (!rgb_lib() || (!g_rgb_active && !g_rgb_pending)) return 0;
    int st = g_cp_rgb_poll();
    if (st != g_rgb_last) { clog_val("RGB: state (-1 failed, 0 idle, 1 wait, 2 showing, 3 stopping)", st); g_rgb_last = st; }
    if (g_rgb_active) {
        if (st == CPL_RGBST_FAILED)
            return g_rgb_seen ? CPL_MSG_PIC_LOST : CPL_MSG_PIC_NONE;
        int l1 = g_cp_l1_state();
        if (l1 != g_l1_last) { clog_val("L1: state (0 off, 1 ready, 2 taken, 3 blocked by cid 28, 4 paused: DSP stall, 5 given back by libcicplay)", l1); g_l1_last = l1; }
        if (g_rgb_shown) {
            if (l1 == CPL_L1ST_BLOCKED) l1_lost("L1: HmiMain shows cid 28 (camera / video) -> capture bound back (libcicplay)");
            else if (*(unsigned long*)iba_a(kIbaVideoLayerCounter) != 0) l1_lost("L1: video layer 26 on -> capture bound back");
            else if (l1 == CPL_L1ST_GIVEN) l1_lost("L1: libcicplay gave the screen back (the user left, or video) -> HmiMain's own list");
        }
        if (st == CPL_RGBST_SHOWING) {
            g_rgb_seen = 1;
            if (!g_rgb_shown && !g_disp_hidden && g_iba_layer && !rgb_show()) return CPL_MSG_PIC_LAYER_REFUSED;
        } else if (!g_rgb_seen && (unsigned long)(mono_ms() - g_rgb_begin_ms) > (unsigned long)CPP_RGB_WAIT_MS)
            return CPL_MSG_PIC_TIMEOUT;
        return 0;
    }
    if (st == CPL_RGBST_FAILED) { g_cp_rgb_stop(); return 0; }   /* failed after our stop: stop it too */
    if (st == CPL_RGBST_IDLE) { g_rgb_pending = 0; clog("RGB: L1 surfaces freed (DSP idle)"); return 0; }
    if ((unsigned long)(mono_ms() - g_rgb_pending_ms) > (unsigned long)CPP_RGB_IDLE_WAIT_MS) {
        g_rgb_pending = 0;
        clog("RGB: DSP still busy 10 s after the stop: L1 surfaces kept (the next start reuses them)");
    }
    return 0;
}
/* Display stop (or the player ended): L1 handed back and enable 0 now, the surfaces freed when the DSP is idle. */
static void rgb_end(const char* why) { if (g_rgb_active) rgb_stop_lib(why); }

/* ---------------- one step of the native flow: 0x80, picture, release (iba_do) ---------------- */
/* One step of the native flow (HMI thread only). */
static void iba_do(void* app, int stopping) {
    if (pthread_self() != g_iba_tid) { iba_ui(app, CPL_MSG_ACTION_THREAD); return; }
    if (!g_iba.ready) { if (!stopping) iba_check(app); return; }
    if (g_iba_suspended) { iba_ui(app, CPL_MSG_CALLBACK_THREAD); return; }
    g_iba.expire(mono_ms());
    if (stopping) g_iba.stopping = 1;
    CplOp op = g_iba.next();
    /* Stop order: RGB route stopped and HMI list back (hide step), cicaalive reaped, 0x80
       released; the unregister follows in rgb_tick. */
    if (g_iba.stopping && op != CPL_OP_HIDE && !live_reap()) return;
    if (op >= CPL_OP_WAIT) return;
    if (op == CPL_OP_AUDIO) {
        if (!file_exists(CPL_LIVE)) { clog("install: " CPL_LIVE " missing"); iba_ui(app, CPL_MSG_LIVE_MISSING); return; }
        int other = foreign_live();   /* ours runs already when 0x80 comes after the picture */
        if (other && other != g_dsp_pid) { g_iba.failed = 1; iba_ui(app, CPL_MSG_LIVE_OTHER); return; }
    }
    if (op == CPL_OP_SHOW) {
        /* LayerToolkit's count of clients that have layer 26 (the CIC's video layer) on; we never enable it. */
        if (*(unsigned long*)iba_a(kIbaVideoLayerCounter) != 0) { g_iba.failed = 1; iba_ui(app, CPL_MSG_LAYER_BUSY); return; }
        if (!live_prepare(app)) return;
        if (!iba_before("show picture")) return;
        typedef void* (*Draw)(); void* draw = ((Draw)iba_a(kIbaDrawGetter))();
        if (!draw) { g_iba.failed = 1; return; }
        unsigned long* vt = *(unsigned long**)draw;
        if (vt[DRAW_SLOT_LAYER_MGR] != iba_a(kIbaLayerManagerGetter)) { g_iba.failed = 1; return; }
        typedef void* (*Manager)(void*); g_iba_mgr = ((Manager)vt[DRAW_SLOT_LAYER_MGR])(draw);
        if (!g_iba_mgr) { g_iba.failed = 1; return; }
        vt = *(unsigned long**)g_iba_mgr;
        if (vt[lm_slot(LM_SLOT_SET_ALPHA)] != iba_a(kIbaLmSetAlpha) || vt[lm_slot(LM_SLOT_GET_ALPHA)] != iba_a(kIbaLmGetAlpha)) { g_iba.failed = 1; return; }
        cam_arm();   /* always returns 1 (degrades with status note if checks fail); a start under a view waits for its end */
        g_iba.issue(op, 0, mono_ms());
        g_iba_layer = 1;
        /* Our L1 surfaces, shown at their first DSP picture; a failure ends the display. */
        const char* why = rgb_begin();
        g_iba.ack(op, 0, why == 0);
        if (why) iba_ui(app, why);
        return;
    }
    if (op == CPL_OP_HIDE) {
        if (!iba_before("hide picture")) return;
        slog_dump("stop");
        rgb_end("RGB: display stop -> enable 0, unregister once the DSP is idle");
        if (!g_disp_hidden) rgb_hide();   /* hidden: disp_hide() already gave the screen back */
        g_iba_layer = 0; g_disp_hidden = 0;
        g_iba.issue(op, 0, mono_ms());
        g_iba.ack(op, 0, 1);
        return;
    }
    if (!iba_before(kIbaNames[op])) return;
    unsigned h = iba_handle();
    if (!g_iba.issue(op, h, mono_ms())) return;
    int rc = 0;
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    if (op == CPL_OP_RELEASE && ent_taken()) {   /* another source has it already: nothing to remove */
        clog("release audio: 0x80 is not in the connection table any more, nothing sent");
        g_iba.ack(op, h, 1); voice_media_released();
        return;
    }
    if (op == CPL_OP_AUDIO) rc = ((Connection)iba_a(kIbaCmBuild))(iba_cm(CM_BUILD), (unsigned short)h, CONN_ENT);
    else if (op == CPL_OP_RELEASE) rc = ((Connection)iba_a(kIbaCmRemove))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_ENT);
    clog_media(op == CPL_OP_AUDIO ? "requested, rc" : "release requested, rc", rc);
    clog_val(kIbaNames[op], rc);
    /* A release that was not even sent stays unanswered: media_unanswered sends it again. */
    if (!rc && !(op == CPL_OP_RELEASE && g_iba.stopping)) g_iba.ack(op, h, 0);
}
static void iba_restart() {
    if (g_dsp_pid || g_iba_layer || g_iba_suspended) return;
    if (!g_iba.restart()) return;
    g_dsp_attempted = 0;
    g_iba_msg = "";   /* the last display's reason is not this one's */
}

/* ---------------- HmiMain's HMI executor: our jobs on the HMI thread ---------------- */
/* HmiMain services are per thread: every native step is queued to the HMI ProcUnit
 * of the thread that ran plugin create, through the factory executor (as IBA does). */
static int g_iba_marshal_ok = 0;   /* g_iba_pu: above iba_handle */
static volatile int g_iba_pending = 0;
static unsigned long g_iba_queue_mtx[16];
static int g_iba_queue_ready = 0;
static unsigned long g_iba_epoch = 0;
static unsigned long g_iba_run[16];
static void iba_run_noop(void*) {}
static unsigned long g_iba_run_vt[12];
static const unsigned long kExecVptr = 0x0922d2b8UL, kExecLoop = 0x08d5fce4UL;
enum { EXEC_SLOT_LOOP = 5 };   /* the executor loop: slot 5 of the executor's vtable */
typedef void* (*IbaCurrentPU)();
/* Where the executor sits in the ProcUnit: try 0x3c8 first, else scan
 * PU_SCAN_FROM..PU_SCAN_TO for the executor vtable with the executor loop in
 * slot 5 (handles builds such as B1009-500-1019C where the offset differs),
 * logging each outcome. */
static const unsigned PU_EXEC_AT = 0x3c8;   /* where it is tried first */
static unsigned g_iba_pu_exec = PU_EXEC_AT;
static const unsigned PU_SCAN_FROM = 0x100, PU_SCAN_TO = 0x800;
static int iba_is_exec(void* pu, unsigned off) {
    unsigned long* ex = *(unsigned long**)iba_off(pu, off);
    return (unsigned long)ex == iba_a(kExecVptr) && ex[EXEC_SLOT_LOOP] == iba_a(kExecLoop);
}
/* No profile for this HmiMain build: no display is possible, so Connect is refused with CPL_MSG_UNSUPPORTED_VERSION. */
static int g_iba_no_profile = 0;
static void iba_capture_pu() {
    if (g_iba_marshal_ok) return;
    g_iba_no_profile = !iba_profile_select();
    if (g_iba_no_profile) { clog("IBA: no HmiMain profile matched: display steps off"); return; }
    unsigned long cur_fn = iba_a(kIbaCurPu);
    void* pu = 0;
    if (g_host.hmi_pu && g_host.hmi_pu_fn == cur_fn) pu = g_host.hmi_pu;
    else if (pthread_self() == g_hmi_tid) pu = ((IbaCurrentPU)cur_fn)();
    if (!pu) { clog("IBA: no HMI ProcUnit on the loading thread: display steps off"); return; }
    unsigned off = PU_EXEC_AT;
    if (!iba_is_exec(pu, off)) {
        clog_val("IBA: no executor at ProcUnit+0x3c8, word there", (int)*(unsigned long*)iba_off(pu, PU_EXEC_AT));
        for (off = PU_SCAN_FROM; off < PU_SCAN_TO && !iba_is_exec(pu, off); off += 4) {}
        if (off >= PU_SCAN_TO) { clog("IBA: executor vtable not found in the ProcUnit: display steps off"); return; }
    }
    clog_val("IBA: executor at ProcUnit offset", (int)off);
    g_iba_pu_exec = off;
    g_iba_pu = pu; g_iba_marshal_ok = 1;
}
/* How long each of our jobs waited in HmiMain's executor queue (queued -> run) and how long our tick then ran (HMI
 * thread), separating a starved executor from a slow tick. Logs one summary line per minute while jobs run, and
 * immediately on a wait >= 5 s or run >= 1 s. */
static long g_iba_queued_ms = 0;   /* under g_iba_queue_mtx */
static int g_in_auto_tick = 0;     /* HMI thread: auto_tick is running (ptt_hook must not tick inside it) */
static struct { long since; unsigned jobs, over2s; long wait_sum, wait_max, run_max; } g_ex;
static void exec_line(const char* head, long a, const char* mid, long b, const char* tail) {
    if (!g_logs) return;
    char t[160]; unsigned n = put_str(t, 0, head); n = put_int(t, n, (int)a); n = put_str(t, n, mid); n = put_int(t, n, (int)b);
    n = put_str(t, n, tail); t[n] = 0; clog(t);
}
/* a / b without libgcc: a division by a variable is __sdivsi3_i4 / __udivsi3_i4, sfuncs that bind to HmiMain's PLT
 * stub on B1107-501-1121A (r0/r1 clobbered); build.py refuses the import. */
static unsigned long udiv(unsigned long a, unsigned long b) {
    unsigned long q = 0, r = 0;
    if (!b) return 0;
    for (int i = 31; i >= 0; --i) {
        r = (r << 1) | ((a >> i) & 1);
        if (r >= b) { r -= b; q |= 1UL << i; }
    }
    return q;
}
enum { EXEC_LONG_WAIT_MS = 2000, EXEC_SLOW_WAIT_MS = 5000, EXEC_SLOW_RUN_MS = 1000, EXEC_LOG_EVERY_MS = 60000 };
static void exec_timing(long queued, long start, long end) {
    long wait = queued && start > queued ? start - queued : 0, run = end - start;
    if (!g_ex.since) g_ex.since = start;
    ++g_ex.jobs; g_ex.wait_sum += wait;
    if (wait > g_ex.wait_max) g_ex.wait_max = wait;
    if (run > g_ex.run_max) g_ex.run_max = run;
    if (wait >= EXEC_LONG_WAIT_MS) ++g_ex.over2s;
    if (wait >= EXEC_SLOW_WAIT_MS || run >= EXEC_SLOW_RUN_MS) exec_line("HMI executor: our job waited ", wait, " ms in the queue, our tick ran ", run, " ms");
    long span = end - g_ex.since;
    if (span < EXEC_LOG_EVERY_MS) return;
    if (g_logs) {
        char t[200]; unsigned n = put_str(t, 0, "HMI executor ");
        n = put_int(t, n, (int)(span / 1000)); n = put_str(t, n, " s: "); n = put_int(t, n, (int)g_ex.jobs);
        n = put_str(t, n, " jobs, wait avg "); n = put_int(t, n, (int)udiv((unsigned long)g_ex.wait_sum, g_ex.jobs));
        n = put_str(t, n, " max "); n = put_int(t, n, (int)g_ex.wait_max);
        n = put_str(t, n, " ms, waits of 2 s or more "); n = put_int(t, n, (int)g_ex.over2s);
        n = put_str(t, n, "; our tick max "); n = put_int(t, n, (int)g_ex.run_max); n = put_str(t, n, " ms");
        t[n] = 0; clog(t);
    }
    g_ex.since = end; g_ex.jobs = g_ex.over2s = 0; g_ex.wait_sum = g_ex.wait_max = g_ex.run_max = 0;
}
static void iba_cb(void* epoch, int, void* runnable) {
    long start = mono_ms();
    pthread_mutex_lock(g_iba_queue_mtx);
    long queued = g_iba_queued_ms;
    if ((unsigned long)epoch != g_iba_epoch || auto_is_shutdown()) { g_iba_pending = 0; pthread_mutex_unlock(g_iba_queue_mtx); return; }
    pthread_mutex_unlock(g_iba_queue_mtx);
    int pu_ok = pthread_self() == g_hmi_tid && runnable == (void*)g_iba_run && ((IbaCurrentPU)iba_a(kIbaCurPu))() == g_iba_pu;
    if (!pu_ok) { g_iba_msg = CPL_MSG_HMI_THREAD; auto_fail_control(CPL_MSG_CIC_THREAD); }
    else { g_iba_tid = pthread_self(); g_in_auto_tick = 1; auto_tick(g_app); g_in_auto_tick = 0; exec_timing(queued, start, mono_ms()); }
    pthread_mutex_lock(g_iba_queue_mtx); g_iba_pending = 0; pthread_mutex_unlock(g_iba_queue_mtx);
}
static int iba_queue() {
    static int told_marshal = 0, told_ready = 0, told_pending = 0;
    if (!g_iba_marshal_ok) { if (!told_marshal++) clog("IBA: queue refused: HMI executor not captured (see IBA: lines at load)"); return 0; }
    if (!g_iba_queue_ready) { if (!told_ready++) clog("IBA: queue refused: queue mutex not ready"); return 0; }
    pthread_mutex_lock(g_iba_queue_mtx);
    if (g_iba_pending) {
        pthread_mutex_unlock(g_iba_queue_mtx);
        if (!told_pending++) clog("IBA: queue refused: the last job has not run on the HMI thread yet");
        return 0;
    }
    for (unsigned i = 0; i < IBA_N(g_iba_run); ++i) g_iba_run[i] = 0;
    for (unsigned i = 0; i < IBA_N(g_iba_run_vt); ++i) g_iba_run_vt[i] = (unsigned long)&iba_run_noop;
    g_iba_run[0] = (unsigned long)g_iba_run_vt;
    g_iba_pending = 1; g_iba_queued_ms = mono_ms();
    typedef int (*Add)(void*, void*, void*, int, void*);
    int id = ((Add)iba_a(kIbaExecAdd))(iba_off(g_iba_pu, g_iba_pu_exec), (void*)g_iba_epoch, (void*)&iba_cb, 0, (void*)g_iba_run);
    if (id == -1) g_iba_pending = 0;
    pthread_mutex_unlock(g_iba_queue_mtx);
    if (id == -1) clog("IBA: the HMI executor refused the job (add returned -1)");
    return id != -1;
}

/* libcicplay writes the ring that cicaalive reads, and decoder 3, only while the route is ours:
 * from the audio 0x80 request (after the busy checks) until the player stops. The
 * lock file says the same to anything else that looks (AAPlugin does not). */
static int g_route_on = 0;
static void route_set(int on) {
    if (on == g_route_on) return;
    g_route_on = on;
    if (on) touch(CPL_ROUTE_LOCK, 0); else unlink(CPL_ROUTE_LOCK);
    if (g_cp_route) g_cp_route(on);
    clog_val("route ours", on);
}

/* ---------------- automatic flow: its state and the HMI jobs (auto_tick: cpl_hmi_background.inc) ---------------- */
#include "auto_player.h"
#include "auto_wait.h"
static unsigned long g_auto_mtx[16];
static int g_auto_ready = 0, g_auto_shutdown = 1, g_auto_worker = 0, g_auto_joinable = 0, g_auto_tid = 0;
static int g_auto_command = 0, g_auto_need_tick = 0, g_auto_abort = 0;
/* The player's phase as of the last tick (under g_auto_mtx): the worker does not give up while it was playing. */
static int g_auto_phase_seen = 0;
/* Work for the HMI thread besides the player (posted by hmi_post()). */
enum { JOB_CONNECT_AUTO = 1, JOB_VOICE = 2 /* only a tick: voice_tick() runs in every one */,
       JOB_CIC_HOME = 4 /* MFL button mapped to cic_home: switch to CIC Main Menu on HMI thread */,
       JOB_PREP = 8 /* the display start's steps that need nothing of the phone, during its handshake (display_prep) */,
       JOB_SRC_APP = 16 /* after the stock RADIO key: read which application HmiMain switched to (src_app_job) */,
       JOB_SRC_BACK = 32 /* page 410 shown again right after it: that application set again (src_back_job) */,
       JOB_RUN = 64 /* one-shot callback from CPPlugin.so to run on the HMI thread (cicplay_hmi_run) */,
       JOB_PAIR = 128 /* a Bluetooth pairing code came, or went: the pairing page (pair_job) */ };
static void pair_job(void* app);
static void pair_poll();
static int g_hmi_jobs = 0;
static void (*g_run_fn)(void*) = 0;
static void* g_run_arg = 0;
static char g_auto_text[160];
static AutoPlayer g_auto_player;
static int auto_is_shutdown() {
    if (!g_auto_ready) return 1;
    pthread_mutex_lock(g_auto_mtx); int v = g_auto_shutdown; pthread_mutex_unlock(g_auto_mtx); return v;
}
static int auto_busy_control() {
    if (!g_auto_ready) return 0;
    pthread_mutex_lock(g_auto_mtx); int v = g_auto_worker; pthread_mutex_unlock(g_auto_mtx); return v;
}
static void auto_publish(const char* s) {
    pthread_mutex_lock(g_auto_mtx);
    int changed = !str_eq(g_auto_text, s);
    copy_str(g_auto_text, s, sizeof g_auto_text);
    pthread_mutex_unlock(g_auto_mtx);
    if (changed) clog(s);
}
/* The worker's text is taken back when what it said is no longer so (it stays if another text has replaced it). */
static void auto_retract(const char* s) {
    pthread_mutex_lock(g_auto_mtx);
    if (str_eq(g_auto_text, s)) g_auto_text[0] = 0;
    pthread_mutex_unlock(g_auto_mtx);
}
static void auto_fail_control(const char* s) {
    pthread_mutex_lock(g_auto_mtx); g_auto_abort = 1; g_auto_need_tick = 0; g_auto_command = 0; g_hmi_jobs = 0; g_auto_phase_seen = AUTO_IDLE; pthread_mutex_unlock(g_auto_mtx);
    auto_publish(s);
}
static int auto_pending() {
    pthread_mutex_lock(g_iba_queue_mtx); int p = g_iba_pending; pthread_mutex_unlock(g_iba_queue_mtx); return p;
}

