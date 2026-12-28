/* cpl_hmi_background.inc: the player's backend and the executor's tick: background audio (picture hidden, sound
 * kept), 0x80 requests and releases without an answer, another source or an aborted sleep taking 0x80, the display's
 * prep and start, the phone's requestUI, auto_tick and its worker (auto_worker, auto_request, hmi_post).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= background audio ======================= */
/* MENU (any focus loss) hides only the picture (HMI list and menu layer back) while 0x80 is ours and listed: the RGB
 * route, 0x80 and cicaalive stay, and the sound goes on, until another audio source is picked (0x80 gone from the
 * connection table: bg_tick ends the display) or the session ends. Without that (0x80 not listed yet or gone) MENU stops
 * the display. */
static int bg_audio_ok() { return media_held() && g_ent_seen && !ent_taken(); }
/* HMI thread, player playing: picture off, everything else kept. */
static int disp_hide() {
    if (!g_iba_layer || !g_iba_mgr || g_disp_hidden) return 0;
    if (!iba_before("hide picture, audio kept")) return 0;
    rgb_hide();
    g_disp_hidden = 1; g_cam_left = 0;
    g_live_disp = 0;
    tilt_release("picture hidden");
    tui_keys_release("picture hidden");
    clog("display hidden: route, 0x80 and cicaalive kept (background audio)");
    return 1;
}
/* HMI thread: picture back (as the show step, without asking for anything new). */
static int disp_show(void* app, long now) {
    if (!g_disp_hidden) return 1;
    if (show_refused_over()) return 1;   /* stays hidden: nothing more to show */
    if (!iba_before("show picture again")) return 0;
    /* Shown again before the take: from the take on, libcicplay's flip thread asks l1_auto every 20 ms, and "hidden"
       there gives the screen back at once (the camera guard then took it up again a second later). */
    g_disp_hidden = 0;
    g_live_disp = 1; g_live_disp_ms = now;
    /* The RGB route went on (the flip thread kept flipping while hidden): its list again at
       once, or at its first picture (rgb_tick, which also ends the display if it fails). */
    if (g_rgb_active && g_rgb_last == CPL_RGBST_SHOWING) rgb_show();
    src_away_clear();
    clog("display ON again (from background audio)");
    cam_event(app, EVENT_OPEN_CP);
    fs_page_open();
    return 1;
}
/* ---- the player's backend (NativeBackend, auto_player.h) ---- */
struct NativeBackend {
    void* app;
    explicit NativeBackend(void* a) : app(a) {}
    CplState& state() { return g_iba; }
    bool held() { return g_dsp_pid || g_iba_layer || g_iba.owns_resources() || g_iba.pending(); }
    bool busy() { return held() || g_iba_suspended; }
    bool unlimited() { return true; }
    bool preflight(int) {
        if (!file_exists(CPL_LIVE)) { clog("install: " CPL_LIVE " missing"); message(CPL_MSG_LIVE_MISSING); return false; }
        if (foreign_live()) { message(CPL_MSG_LIVE_OTHER); return false; }
        const char* why = rgb_missing();
        if (why) { message(why); return false; }
        if (g_ent_stray && ent_listed() == 1) {   /* connected after all: a Build would change nothing, its input would stay */
            typedef int (*Connection)(void*, unsigned short, unsigned short);
            unsigned h = iba_handle();
            if (iba_before("release a late 0x80")) clog_val("late 0x80 released, rc", ((Connection)iba_a(kIbaCmRemove))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_ENT));
            message(CPL_MSG_SOURCE_LATE); return false;
        }
        g_ent_stray = 0;
        g_ent_seen = 0; g_ent_gone_ms = 0; g_ent_other = 0;
        /* CarPlay's sound is 0x80 on the DRA300's decoder 3, the only path. A failed decoder 3 does not stop the start
           (the page says so, the picture goes on: aux_ensure); a failed auxsrc does (AuxIn would play the analog socket). */
        if (!iba_check(app)) { message(last_message()); return false; }
        hsct_subscribe(1);
        int disc = g_ent_conns_n ? hsct_has(kDiscConns, sizeof kDiscConns / sizeof kDiscConns[0], 0) : -1;
        if (disc < 0) { message(CPL_MSG_SOURCE_NOT_POSSIBLE); return false; }
        if (disc) { message(CPL_MSG_DISC_PLAYING); return false; }
        /* Listed although ent_clear() released it: a Build would change nothing (already in the table), its input would stay. */
        if (ent_listed() == 1) { message(CPL_MSG_SOURCE_IN_USE); return false; }
        if (g_aux <= 0) {
            message(g_aux ? CPL_MSG_INPUT_FAILED : CPL_MSG_INPUT_NOT_READY);
            return false;
        }
        hsct_log("display start, entertainment source");
        clog("audio: DRA300 decoder 3 over 0x80 (AuxIn DEC2), prompts on FABNavi under 0x58");
        return true;
    }
    void select(int) {}
    void prepare() { iba_check(app); }
    bool restart() { iba_restart(); return g_iba.untouched() != 0; }
    /* One audio connection request at a time: a voice request in flight holds the player's next step. */
    void step(int stopping, long) { if (!voice_in_flight() && !prompt_in_flight()) iba_do(app, stopping); }
    const char* last_message() { return g_iba_msg[0] ? g_iba_msg : CPL_MSG_OPERATION_FAILED; }
    void message(const char* s) {
        /* CarPlay video on screen -> open our TerminalUI page (iDrive keys come to us).
           HMI thread: message() is only called from auto_tick(). */
        if (str_eq(s, CPL_MSG_PLAYER_STARTED)) {
            g_live_disp = 1; g_live_disp_ms = mono_ms();
            src_away_clear();
            clog("display ON");
            cam_event(app, EVENT_OPEN_CP);
            fs_page_open();
        } else if (g_live_disp && (str_eq(s, CPL_MSG_PLAYER_STOPPED) || str_eq(s, CPL_MSG_PLAYER_ERROR) || str_eq(s, CPL_MSG_PLAYER_STOPPING))) {
            g_live_disp = 0; clog("display OFF");
            fs_off();
            tilt_release("display off");
            tui_keys_release("display off");
            if (g_live_user) cam_event(app, EVENT_MAIN);
        }
        auto_publish(s);
    }
    int helper_status() {
        if (!g_dsp_pid) return HELPER_FAILED;
        int st = 0; int r = waitpid(g_dsp_pid, &st, WNOHANG); int error = r < 0 ? errno : 0;
        if (r == 0) return HELPER_RUNNING;
        if (r < 0 && error != ECHILD) return HELPER_RUNNING;
        g_dsp_pid = 0; clog_val("cicaalive exit", st);
        if (r > 0) live_exit_seen(st);
        return r < 0 || st != 0 ? HELPER_FAILED : HELPER_ENDED;
    }
};
/* ---- 0x80 requests and releases without an answer; a close left over ---- */
/* HMI thread, every executor tick while the player runs (background audio). */
static int g_show_pending = 0;   /* show asked (command 1 / 6) */
/* The state machine keeps an unanswered or refused request indefinitely, and while it holds audio Connect is refused.
 * Every wait is bounded and resolved here on the HMI thread,
 * before the player's tick, so before its 10 s expiry and before it sees a refused release as the end of the close.
 *  - request, 8 s: listed -> taken as granted; else taken back (Remove, its answer is nobody's) and counted as refused;
 *  - release, refused or 5 s without an answer: not listed any more -> released; else sent again, REL_TRIES times;
 *    then dropped. A connection that is still up after that does no harm to the next start: 0x80 is released first or
 *    the start is refused with a text (ent_clear, preflight). */
enum { REL_TRIES = 2, REL_WAIT_MS = 5000, MEDIA_ANSWER_MS = 8000 };
static int g_rel_tries = 0;
static int media_listed() { return ent_listed(); }
static void media_unanswered(long now) {
    if (!g_iba.ready || pthread_self() != g_iba_tid) return;
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    if (g_iba.sent[CPL_OP_AUDIO] && !g_iba.result[CPL_OP_AUDIO] && (unsigned long)(now - g_iba.issued_at[CPL_OP_AUDIO]) > (unsigned long)MEDIA_ANSWER_MS) {
        int in = media_listed();
        clog_media("no answer in 8 s, listed (1 taken as granted, else as refused)", in);
        if (in == 1) { iba_event(CPL_OP_AUDIO, g_iba.handles[CPL_OP_AUDIO], 1); return; }
        unsigned h = iba_handle(); g_ent_stray = 1;
        if (iba_before("take back the media audio"))
            clog_media("taken back, rc", ((Connection)iba_a(kIbaCmRemove))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_ENT));
        if (iba_event(CPL_OP_AUDIO, g_iba.handles[CPL_OP_AUDIO], 0))
            g_iba_msg = CPL_MSG_SOURCE_NO_ANSWER;
    }
    if (!g_iba.sent[CPL_OP_RELEASE]) { g_rel_tries = 0; return; }
    if (g_iba.result[CPL_OP_RELEASE] == 1) return;
    int refused = g_iba.result[CPL_OP_RELEASE] == -1;
    int late = (unsigned long)(now - g_iba.issued_at[CPL_OP_RELEASE]) > (unsigned long)REL_WAIT_MS;
    if (!refused && !late && !g_rel_tries) return;
    if (media_listed() == 0) {
        clog_media(refused ? "release refused, not listed any more: released" : "release not answered, not listed any more: released", 1);
        g_iba.release_drop(); voice_media_released(); return;
    }
    if (g_auto_player.phase != AUTO_STOPPING || (!refused && !late) || voice_in_flight() || prompt_in_flight()) return;
    if (g_rel_tries < REL_TRIES) {
        ++g_rel_tries;
        clog_media(refused ? "release refused, sent again, attempt" : "release not answered, sent again, attempt", g_rel_tries);
        unsigned h = iba_handle();
        if (!iba_before("release audio again")) return;
        g_iba.release_again(h, now);
        clog_media("release requested, rc", ((Connection)iba_a(kIbaCmRemove))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_ENT));
        return;
    }
    clog_media("release given up (the CIC does not confirm it); listed", media_listed());
    g_iba.release_drop(); voice_media_released();
}
/* Something of the last display is still held. Why Connect is refused then: the log line and the status text. */
static int close_left() { return g_dsp_pid || g_iba_layer || g_iba.owns_resources() || g_iba.pending() || g_auto_player.active(); }
static const char* close_left_text() {
    if (g_dsp_pid && g_iba.stopping && !g_iba_layer) return CPL_MSG_CLOSING_LIVE;
    if (g_iba.sent[CPL_OP_RELEASE]) return CPL_MSG_CLOSING_AUDIO;
    return CPL_MSG_CLOSING;
}
static int auto_request(int);
/* HMI thread, Connect or Disconnect with no session running: the close goes on, or is tried again if it had ended without
 * success (phase blocked), its worker had gone, or its stop request was lost. 1 if something was left to close. */
static int close_retry(void* app) {
    if (!close_left()) return 0;
    clog_val("close left over: player phase (0 idle, 1 starting, 2 playing, 3 stopping, 4 blocked)", g_auto_player.phase);
    clog_val("close left over: cicaalive pid", g_dsp_pid);
    clog_val("close left over: picture", g_iba_layer);
    clog_val("close left over: audio request sent/answer", g_iba.sent[CPL_OP_AUDIO] * 10 + g_iba.result[CPL_OP_AUDIO]);
    clog_val("close left over: audio release sent/answer", g_iba.sent[CPL_OP_RELEASE] * 10 + g_iba.result[CPL_OP_RELEASE]);
    clog_val("close left over: voice connection state", g_v.st);
    clog_val("close left over: callback off the HMI thread", g_iba_suspended);
    hsct_log("close left over");
    /* An answer that came on another thread was not taken; media_unanswered ends the wait for it. */
    g_iba_suspended = 0;
    if (g_auto_player.phase == AUTO_BLOCKED) g_rel_tries = 0;
    clog_val("close left over: tried again, worker", auto_request(AUTO_CMD_STOP));
    ui(app, MODEL_STATUS, close_left_text());
    return 1;
}
/* ---- another source picked, 0x80 renewed after an aborted sleep (bg_tick) ---- */
/* Entertainment source (0x80), hidden or shown: another source picked -> 1. Another one listed instead for two ticks,
 * or ours gone for 3 s; not while 0x31 is in use or our source still has to come back after it. */
enum { ENT_OTHER_TICKS = 2, ENT_GONE_MS = 3000 };
static int ent_lost(long now) {
    int in = ent_listed();
    if (in == 1) { if (!g_ent_seen) clog("0x80 listed in the connection table"); g_ent_seen = 1; }
    if (in != 0 || !g_ent_seen || g_v.st != V_IDLE || (g_v.media_displaced && g_v.media_tries < CPL_MEDIA_TRIES)) {
        g_ent_gone_ms = 0; g_ent_other = 0; return 0;
    }
    if (!g_ent_gone_ms) { g_ent_gone_ms = now; clog("0x80 is not in the connection table any more"); }
    if (ent_other_listed() == 1) ++g_ent_other; else g_ent_other = 0;
    return g_ent_other >= ENT_OTHER_TICKS || (unsigned long)(now - g_ent_gone_ms) > (unsigned long)ENT_GONE_MS;
}
/* A CIC that is about to sleep and woken again within seconds calls its shutdown off. 0x80 then stays in the connection
 * table (0x080/1 with mute 0x12 listed, a little later 0x080/0), but the head unit has dropped AUX as its source: the
 * picture comes back, the sound does not, and Connect only shows the running display again. Seen here, 0x80 is released
 * once the table has been quiet for CPL_RENEW_MS (the CIC's entertainment side is up again) and the picture is up; its
 * request goes through voice_tick's "0x80 again" step, with its retries. */
enum { CPL_RENEW_MS = 6000, CPL_RENEW_REL_MS = 5000 };
enum { R_IDLE = 0, R_SEEN, R_REL };
static struct { int st; long at; } g_renew;      /* .bss: zero = R_IDLE */
static int mute_listed() { static const unsigned short kMute[] = {HSCT_CONN_MUTE}; return hsct_has(kMute, 1, 0); }
static int ent_state(unsigned* state) { static const unsigned short kMine[] = {CONN_ENT}; return hsct_has(kMine, 1, 0, state); }
/* HMI thread, from the table's listener: the two states last too short for the tick. */
static void ent_renew_seen() {
    unsigned state = 0;
    if (g_auto_player.phase != AUTO_PLAYING || g_renew.st == R_REL) return;
    if (g_renew.st == R_IDLE && ent_state(&state) == 1 && state && mute_listed() == 1) {
        g_renew.st = R_SEEN; clog("the CIC was about to sleep: 0x80 will be renewed");
    }
    if (g_renew.st == R_SEEN) g_renew.at = mono_ms();
}
static int ent_renew_ready() {
    unsigned state = 1;
    return g_iba.ready && !g_iba.stopping && !g_iba_suspended && !g_iba.pending() && media_held() && g_v.st == V_IDLE &&
           !g_v.media_displaced && !g_v.begin_wait && !prompt_in_flight() && ent_state(&state) == 1 && !state &&
           mute_listed() == 0;
}
/* HMI thread, before voice_tick. */
static void ent_renew_tick(long now) {
    if (g_auto_player.phase != AUTO_PLAYING) { g_renew.st = R_IDLE; return; }
    unsigned long ms = (unsigned long)(now - g_renew.at);
    if (g_renew.st == R_SEEN && !g_disp_hidden && ms > (unsigned long)CPL_RENEW_MS && ent_renew_ready()) {
        typedef int (*Connection)(void*, unsigned short, unsigned short);
        g_renew.st = R_IDLE;
        if (!iba_before("release 0x80 to renew it")) return;
        unsigned h = iba_handle();
        int rc = ((Connection)iba_a(kIbaCmRemove))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_ENT);
        clog_val("0x80 released to renew it, rc", rc);
        if (rc) { g_renew.st = R_REL; g_renew.at = now; }
    } else if (g_renew.st == R_REL) {
        if (ent_listed() == 0) {
            g_renew.st = R_IDLE;
            g_v.media_displaced = 1; g_v.media_tries = 0; g_v.media_retry_at = now;   /* voice_tick asks for it */
        } else if (ms > (unsigned long)CPL_RENEW_REL_MS) { g_renew.st = R_IDLE; clog("0x80 still listed after its release: left as it is"); }
    }
}
static void bg_tick(void* app, NativeBackend& b, long now) {
    if (g_auto_player.phase == AUTO_STARTING && ent_listed() == 1) g_ent_seen = 1;
    if (g_auto_player.phase != AUTO_PLAYING) { g_show_pending = 0; return; }
    if (ent_lost(now)) {
        clog("another audio source picked in the CIC -> close CarPlay's display and audio");
        /* Picked while CarPlay was off screen: the user went to it, HmiMain's page 410 showing again is no return. */
        if (g_disp_hidden || !g_live_user) src_away_mark("the user stays with the other source (page 410 or focus back in the next seconds is not a return)");
        g_show_pending = 0; g_auto_player.stop(b, now); return;
    }
    if (!g_disp_hidden) g_show_pending = 0;
    else if (g_show_pending && disp_show(app, now)) g_show_pending = 0;
}
/* ---- the display's prep and start: a 0x80 already up released first ---- */
/* HMI thread: a 0x80 in the connection table that is not ours released (its answer is nobody's). 0 if not sent. */
static int ent_release_foreign(const char* why) {
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    unsigned h = iba_handle();
    hsct_log(why);
    if (!iba_before("release a 0x80 that is not ours")) return 0;
    clog_val("0x80 already up: released first, rc", ((Connection)iba_a(kIbaCmRemove))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_ENT));
    return 1;
}
/* HMI thread, before a display start over 0x80: the CIC brings its last source back at boot, so 0x80 can be up already, built
 * before its input was set. Released first; 1 = the start waits, at most 5 s. Not while another cicaalive (Android Auto)
 * runs: the 0x80 may be its own, and the start is refused then anyway (preflight). */
static long g_ent_clear_ms = 0;
enum { ENT_CLEAR_WAIT_MS = 5000 };
static int ent_clear(void* app, long now) {
    if (g_aux <= 0 || g_auto_player.active() || foreign_live() || !iba_check(app)) { g_ent_clear_ms = 0; return 0; }
    hsct_subscribe(1);
    if (ent_listed() != 1) { g_ent_clear_ms = 0; return 0; }
    if (!g_ent_clear_ms) {
        if (!ent_release_foreign("0x80 listed before the start")) return 0;
        g_ent_clear_ms = now ? now : 1; return 1;
    }
    if ((unsigned long)(now - g_ent_clear_ms) <= (unsigned long)ENT_CLEAR_WAIT_MS) return 1;
    clog("0x80 still listed 5 s after its release"); g_ent_clear_ms = 0;
    return 0;
}
/* HMI thread, while the phone's handshake runs (JOB_PREP: the poll thread posts it once per session when auxsrc has set
 * 0x80's input and the phone's video is not ready yet). The display start's steps that need nothing of the phone are done
 * here, so that the start after the phone's first video does not wait for them: HmiMain's firmware check, the audio
 * listeners and the connection table (iba_check, kept for the plugin's life), and a 0x80 that the CIC brought back at
 * boot released (ent_clear finds it gone at the start). The display start runs all of it again; done here, it finds
 * nothing left to do.
 * Kept for the start, because the user sees or hears them: 0x80 is not asked for (it would take the car's audio from the
 * radio before CarPlay can play, and a failed handshake would leave the car without its source), no cicaalive (it takes
 * the DSP that the CIC's own disc video uses), no L1 surfaces and no page.
 * Nothing is held: a handshake that fails, a Disconnect or an unplug leaves nothing to undo (a released 0x80 of the
 * CIC's stays released, as after any display start). Skipped after Disconnect, while the user is away from CarPlay, a
 * display runs or closes, a voice request is on its way (the start waits for it too), or another cicaalive (Android
 * Auto) runs. */
static void display_prep(void* app) {
    if (!g_cp_polling || g_bye || !g_live_user || g_auto_player.active() || close_left() || g_aux <= 0 || voice_blocks_begin()) {
        clog("display prep: skipped (no session, Disconnect pressed, user away, a display running or closing, auxsrc not done, or a voice request)");
        return;
    }
    if (foreign_live()) { clog("display prep: skipped (another cicaalive runs)"); return; }
    int ok = iba_check(app);
    hsct_subscribe(1);
    int listed = ok ? ent_listed() : -1;
    if (listed == 1) ent_release_foreign("0x80 listed at the display prep");
    clog_val("display prep: firmware check and listeners ok", ok);
    clog_val("display prep: 0x80 listed (1 released now, 0 not, -1 table not readable)", listed);
}
/* HMI thread: a display start. While 0x31 is ours the picture comes first and 0x80 after the release (voice_tick). */
static void display_begin(NativeBackend& b, long now) {
    if (!g_auto_player.begin(b, 0, now)) return;
    if (g_v.st != V_ON) return;
    g_iba.audio_later = 1; clog("display start while 0x31 is in use: picture first, audio 0x80 after it");
}
/* ---- the phone's requestUI and the executor's tick (auto_tick) ---- */
static int do_connect(void* app, int automatic);
static void clamp_user();
static void recall_send(int what, const char* why);
static void close_shown(void* app);
static void src_app_job();
static void src_back_job();
static int tui_go_cic_home(const char* why = "option -> CIC Home");
/* HMI thread: phone sent requestUI (user selected the CarPlay OEM exit icon).
 * Hide the picture right away (keeping background audio if 0x80 is ours, else stopping)
 * and jump to CIC Home (or CarPlay page 20 if appmgr is unavailable). */
static void handle_phone_request_ui(void* app, NativeBackend& b, long now) {
    if (!g_cp_take_request_ui || !g_cp_take_request_ui()) return;
    if (g_cam || !g_live_disp || !g_live_user) {
        clog("phone requestUI ignored (CarPlay not on screen)");
        return;
    }
    int phase = g_auto_player.phase;
    g_show_pending = 0;
    if (phase == AUTO_PLAYING && bg_audio_ok() && (g_disp_hidden || disp_hide())) {}
    else if (phase == AUTO_STARTING || phase == AUTO_PLAYING) {
        clog(bg_audio_ok() ? "phone requestUI: picture could not be hidden -> stop display"
                           : "phone requestUI: no audio source of our own -> stop display");
        g_v.begin_wait = 0; g_auto_player.stop(b, now);
    }
    if (!tui_go_cic_home("requestUI -> CIC Home")) {
        tilt_release("requestUI -> main page");
        tui_keys_release("requestUI -> main page");
        g_live_user = 0; g_focus_left = 1;
        screen_visible_sync();
        clog("phone requestUI -> CarPlay main page (CIC Home unavailable)");
        cam_event(app, EVENT_MAIN);
    }
}
static void pos_ask_tick();
static void auto_tick(void* app) {
    pthread_mutex_lock(g_auto_mtx);
    int command = g_auto_command; g_auto_command = 0; int abort = g_auto_abort;
    int jobs = g_hmi_jobs; g_hmi_jobs = 0;
    void (*run_fn)(void*) = 0; void* run_arg = 0;
    if (jobs & JOB_RUN) { run_fn = g_run_fn; run_arg = g_run_arg; g_run_fn = 0; g_run_arg = 0; }
    pthread_mutex_unlock(g_auto_mtx);
    if (run_fn) run_fn(run_arg);
    if (jobs & JOB_CONNECT_AUTO) do_connect(app, 1);
    if ((jobs & JOB_CIC_HOME) && g_live_disp && !g_cam) tui_go_cic_home("mfl -> CIC Home");
    if (jobs & JOB_SRC_APP) src_app_job();
    if (jobs & JOB_SRC_BACK) src_back_job();
    if (jobs & JOB_PAIR) pair_job(app);
    pos_ask_tick();
    NativeBackend b(app); long now = mono_ms();
    /* The worker gave up waiting for this job, but it runs now: perform a normal close (hide, reap, release) with a
       worker again so cicaalive and audio are not left held. */
    if (abort) {
        tilt_release("executor abort");
        tui_keys_release("executor abort");
        if (close_left() && auto_request(AUTO_CMD_STOP)) {
            clog("executor job ran after the give-up -> close");
            g_v.begin_wait = 0; g_auto_player.fail(b, CPL_MSG_CIC_SLOW, now);
        } else if (close_left()) { g_auto_player.phase = AUTO_BLOCKED; auto_publish(CPL_MSG_CIC_NOT_RESPONDING_RETRY); }
    }
    else {
        /* This job runs, not given up: the executor answers. The worker's "Not responding" (a display start it waited
           on, or an earlier give-up) is no longer so. */
        auto_retract(CPL_MSG_CIC_NOT_RESPONDING);
        /* A display start waits for the answer to a voice request on its way and
           until a close still running has finished; one while starting or playing is
           a duplicate. */
        int phase = g_auto_player.phase;
        /* The session is over (Disconnect pressed, or it ended) when this job runs, maybe seconds after the poll thread
           asked: its start (1), show (6) or hide (5) is not done, nor a start that waits; a display still starting or
           playing stops now, the stop (4) the poll thread asks for once it sees the end. A tick without any of them goes
           on as before; should it come to show the picture, the show stops the display instead (show_refused_over). */
        const char* over = command == AUTO_CMD_STOP ? 0 : session_over();
        if (over && (command || g_v.begin_wait)) {
            int running = phase == AUTO_STARTING || phase == AUTO_PLAYING;
            clog_over(over, running ? "stop display, nothing shown" : "nothing started or shown", command);
            g_v.begin_wait = 0; g_show_pending = 0;
            command = running ? AUTO_CMD_STOP : 0;
        }
        /* A display start in the same tick does the same steps itself. */
        if ((jobs & JOB_PREP) && command != AUTO_CMD_START && !over) display_prep(app);
        /* 5 = user left (hide, else stop), 6 = user back (show): background audio */
        if ((command == AUTO_CMD_START || command == AUTO_CMD_BACK) && g_disp_hidden) g_show_pending = 1;
        if (command == AUTO_CMD_BACK || (command == AUTO_CMD_START && (phase == AUTO_STARTING || phase == AUTO_PLAYING))) {}
        else if (command == AUTO_CMD_LEAVE) {
            g_show_pending = 0;
            if (phase == AUTO_PLAYING && bg_audio_ok() && (g_disp_hidden || disp_hide())) {}
            else if (phase == AUTO_STARTING || phase == AUTO_PLAYING) {
                clog(bg_audio_ok() ? "leave: picture could not be hidden -> stop display" : "leave: no audio source of our own -> stop display");
                g_v.begin_wait = 0; g_auto_player.stop(b, now);
            } else g_disp_closed = 1;   /* nothing running: the poll thread goes idle */
        }
        else if (command == AUTO_CMD_START && (voice_blocks_begin() || phase == AUTO_STOPPING)) {
            if (!g_v.begin_wait) clog(voice_blocks_begin() ? "display start waits for the CIC's answer to a voice request" : "display start waits for the close");
            g_v.begin_wait = 1;
        } else if (command == AUTO_CMD_START) { g_v.begin_wait = ent_clear(app, now); if (!g_v.begin_wait) display_begin(b, now); }
        else if (command == AUTO_CMD_STOP) { g_v.begin_wait = 0; g_auto_player.stop(b, now); }
        else if (g_v.begin_wait && !voice_blocks_begin() && phase != AUTO_STOPPING) {
            g_v.begin_wait = g_cp_polling && g_live_user && ent_clear(app, now);
            if (!g_v.begin_wait && g_cp_polling && g_live_user) display_begin(b, now);
        }
        if (command != AUTO_CMD_STOP) handle_phone_request_ui(app, b, now);
        media_unanswered(now);
        g_auto_player.tick(b, now);
        ent_renew_tick(now);
        voice_tick(app, now);
        prompt_tick(app, now);
        bg_tick(app, b, now);
        dark_tick(now);
        hud_tick(now);
        car_tick(now);
        obc_tick(now);
        klist_tick(now);
        cds_tick(now);
    }
    {   /* player ended: tell the poll thread */
        static int s_prev = AUTO_IDLE;
        int ph = g_auto_player.phase;
        if ((s_prev == AUTO_STARTING || s_prev == AUTO_PLAYING || s_prev == AUTO_STOPPING) && !g_auto_player.active()) {
            g_disp_closed = 1; g_disp_hidden = 0; g_show_pending = 0;
            if (!g_cp_polling) close_shown(app);   /* the session's thread, which shows the status, has ended */
        }
        s_prev = ph;
    }
    route_set((g_auto_player.phase == AUTO_STARTING || g_auto_player.phase == AUTO_PLAYING) &&
              (g_iba.sent[CPL_OP_AUDIO] || g_iba.audio_later || g_iba.sent[CPL_OP_SHOW]) && !g_iba.stopping && !g_iba.failed);
    screen_visible_sync();
    /* The player ended without the hide step (executor failure, close timed out): the RGB
       route stops too and the HMI gets its screen back. */
    if (g_rgb_active && !g_auto_player.active()) { rgb_end("RGB: player ended -> enable 0"); rgb_hide(); }
    /* During a close the route is not polled: the unregister (a poll) comes last, after
       cicaalive ended and 0x80 is released. */
    cam_tick();   /* once per tick, before anything of ours is shown; also while closing */
    if (g_auto_player.phase == AUTO_STOPPING) g_rgb_pending_ms = mono_ms();
    else {
        const char* why = rgb_tick();
        if (why) { clog("RGB: display stopped, no picture:"); clog(why); g_auto_player.fail(b, why, mono_ms()); }
    }
    /* A show of this tick found the session over (rgb_show, disp_show): nothing shown, the display stops. */
    if (g_over_stop) {
        g_over_stop = 0;
        if (g_auto_player.phase == AUTO_STARTING || g_auto_player.phase == AUTO_PLAYING) { g_v.begin_wait = 0; g_auto_player.stop(b, mono_ms()); }
    }
    if (!g_cam) menu_hold(mono_ms());
    int voice = !abort && (voice_needs_tick() || prompt_needs_tick() || hud_needs_tick() || obc_needs_tick() || klist_needs_tick());
    pthread_mutex_lock(g_auto_mtx);
    g_auto_need_tick = !g_auto_abort && (g_auto_player.active() || voice || g_v.begin_wait || g_rgb_pending);
    g_auto_phase_seen = g_auto_player.phase;
    pthread_mutex_unlock(g_auto_mtx);
}
/* ---- the executor's worker: auto_worker, auto_request, hmi_post ---- */
/* A job of ours not run for 15 s: give up (status text, the late job closes: auto_tick), except while the player was
 * playing at the last tick. While playing, nothing waits on the tick: the route, cicaalive and the audio run without
 * the HMI thread, and a late tick under heavy SH4 load is harmless (the player has no request in flight while playing;
 * a voice request's own timeouts are the same either way). A Disconnect, MENU or session stop in the meantime waits in
 * g_auto_command for that job like any other.
 * Nor while the automatic Connect waits and its session, started ahead, is alive (ao_waits(): the phone connects meanwhile;
 * the auto-open thread has the limit).
 * Nor while the job waited on is only the display preparation (JOB_PREP, player idle, no command): nobody waits on it,
 * and it lands in the CIC's start-up load, where jobs have waited over 20 s.
 * Nor while a display start waits (command 1, player idle at the last tick, the session alive): nothing of a display is
 * held yet, so a give-up would close nothing and only lose the start; the poll thread asks once per want (live_req), so
 * the session then ran without its picture until Connect was pressed (seen: a job waited 37.7 s in the CIC's start-up
 * load, the start was given up after 15 s, the picture came 150 s later). The late job starts the display as any other
 * would: auto_tick decides again on the HMI thread (session_over(), the voice wait, ent_clear, the preflight). After 15 s
 * the status says "Not responding" until a job of ours runs (auto_tick takes it back). The hold ends with the session
 * (Disconnect, Clamp R, the phone gone) or when the poll thread replaces the start (the user left: 4 or 5); the 15 s
 * then start anew, as they do when the display prep's hold becomes the display start's.
 * The decision is auto_wait.h's auto_wait_hold(), the new 15 s its auto_wait_anew(). */
static int ao_waits();
enum { AUTO_TICK_NS = 250000000, AUTO_TICK_HIDDEN_NS = 500000000, AUTO_TICK_STARTING_NS = 50000000 };   /* 4 Hz, 2 Hz, 20 Hz */
static void* auto_worker(void*) {
    struct timespec pause = {0, AUTO_TICK_NS}; long waiting = 0; int queue_failed = 0, told_late = 0, held = 0;
    for (;;) {
        pthread_mutex_lock(g_auto_mtx); int shutdown = g_auto_shutdown, need = g_auto_need_tick || g_auto_command || g_hmi_jobs; pthread_mutex_unlock(g_auto_mtx);
        int finish = shutdown;
        if (!shutdown && !need && !auto_pending()) finish = 1;
        if (!finish && auto_pending()) {
            pthread_mutex_lock(g_auto_mtx);
            int command = g_auto_command, seen = g_auto_phase_seen, aborted = g_auto_abort, jobs = g_hmi_jobs;
            pthread_mutex_unlock(g_auto_mtx);
            int has_connect = (jobs & JOB_CONNECT_AUTO) != 0;
            /* ao_waits() and session_over() read flags only; they are called with the lock released, and only for the
               case that asks them. */
            int hold = auto_wait_hold(command, seen == AUTO_IDLE, aborted, jobs == JOB_PREP, has_connect,
                                      has_connect && ao_waits(), command == AUTO_CMD_START && !session_over());
            if (!waiting || auto_wait_anew(held, hold)) { waiting = mono_ms(); told_late = 0; }
            held = hold;
            if ((unsigned long)(mono_ms() - waiting) > (unsigned long)AUTO_GIVE_UP_MS && hold) {
                if (!told_late) {
                    told_late = 1;
                    clog(hold == AUTO_HOLD_CONNECT ? "HMI executor: the automatic Connect has waited 15 s; its session is alive, so no give-up: it waits on"
                       : hold == AUTO_HOLD_PREP ? "HMI executor: the display prep's job has waited 15 s; nothing waits on it, so no give-up: it waits on"
                       : "HMI executor: the display start's job has waited 15 s; nothing of a display is held and the session is alive, so no give-up: it waits on");
                    if (hold == AUTO_HOLD_START) auto_publish(CPL_MSG_CIC_NOT_RESPONDING);
                }
            } else if ((unsigned long)(mono_ms() - waiting) > (unsigned long)AUTO_GIVE_UP_MS) {
                pthread_mutex_lock(g_auto_mtx);
                int playing = g_auto_phase_seen == AUTO_PLAYING && !g_auto_abort;
                if (!playing) { g_auto_abort = 1; g_auto_need_tick = 0; g_auto_command = 0; g_hmi_jobs = 0; }
                pthread_mutex_unlock(g_auto_mtx);
                if (!playing) { auto_publish(CPL_MSG_CIC_NOT_RESPONDING); finish = 1; }
                else if (!told_late) { told_late = 1; clog("HMI executor: our job has waited 15 s; CarPlay is playing, so no give-up: it waits on"); }
            }
        } else if (!finish) {
            waiting = 0; told_late = 0; held = 0;
            if (!iba_queue()) { if (++queue_failed >= 4) { auto_publish(CPL_MSG_CIC_NO_COMMUNICATION); finish = 1; } }
            else queue_failed = 0;
        }
        if (finish) {
            pthread_mutex_lock(g_auto_mtx);
            if (!g_auto_shutdown && (g_auto_command || g_hmi_jobs)) { g_auto_abort = 0; g_auto_need_tick = 1; waiting = 0; queue_failed = 0; }
            else { g_auto_worker = 0; g_hmi_jobs = 0; pthread_mutex_unlock(g_auto_mtx); return 0; }
            pthread_mutex_unlock(g_auto_mtx);
        } else {
            /* A display start goes on in the next job: queued soon after the last one, not up to 250 ms later.
             * While playing with the picture hidden (background audio, no voice/prompt/camera/pending work),
             * halve executor tick rate from 4 Hz to 2 Hz to reduce HmiMain executor wake-ups. */
            pthread_mutex_lock(g_auto_mtx);
            int starting = g_auto_phase_seen == AUTO_STARTING;
            int hidden_idle = g_auto_phase_seen == AUTO_PLAYING && g_disp_hidden && !g_cam && !g_show_pending &&
                              !g_auto_command && !g_hmi_jobs && !voice_needs_tick() && !prompt_needs_tick();
            pthread_mutex_unlock(g_auto_mtx);
            pause.tv_nsec = starting ? AUTO_TICK_STARTING_NS : hidden_idle ? AUTO_TICK_HIDDEN_NS : AUTO_TICK_NS;
            nanosleep(&pause, 0);
        }
    }
}
/* command 1 = start display, 4 = stop display, 5 = user left (hide the picture and keep
 * the audio, else stop), 6 = user back (show the hidden picture), 0 = only run posted
 * HMI jobs. Returns 1 if the worker runs (already, or started now). */
static int auto_request(int command) {
    if (!g_auto_ready || auto_is_shutdown()) return 0;
    int previous = 0;
    pthread_mutex_lock(g_auto_mtx);
    if (g_auto_worker) {
        if (command == AUTO_CMD_STOP) { g_auto_command = AUTO_CMD_STOP; g_auto_abort = 0; }
        /* The worker also runs for voice with the picture hidden: a display start must
           not be lost then (a pending stop is not overridden; the latest of 1/5/6 wins). */
        else if ((command == AUTO_CMD_START || command == AUTO_CMD_LEAVE || command == AUTO_CMD_BACK) && g_auto_command != AUTO_CMD_STOP) g_auto_command = command;
        pthread_mutex_unlock(g_auto_mtx);
        return 1;
    }
    if (g_auto_joinable) { previous = g_auto_tid; g_auto_joinable = 0; }
    g_auto_worker = 1; g_auto_command = command; g_auto_need_tick = 1; g_auto_abort = 0;
    pthread_mutex_unlock(g_auto_mtx);
    if (previous) pthread_join(previous, 0);
    pthread_mutex_lock(g_auto_mtx);
    int rc = pthread_create(&g_auto_tid, 0, &auto_worker, 0);
    if (rc) { g_auto_worker = 0; g_auto_need_tick = 0; g_auto_command = 0; g_hmi_jobs = 0; }
    else g_auto_joinable = 1;
    pthread_mutex_unlock(g_auto_mtx);
    return rc == 0;
}
/* Runs a job on the HMI ProcUnit thread (through the executor). 0 if it cannot.
 * A job can still be lost after a 1 if the executor stops answering (the worker
 * then gives up after 15 s and clears it): the caller has its own timeout. */
static int hmi_post(int job) {
    if (!g_auto_ready || !g_iba_marshal_ok || auto_is_shutdown()) return 0;
    pthread_mutex_lock(g_auto_mtx); g_hmi_jobs |= job; pthread_mutex_unlock(g_auto_mtx);
    return auto_request(0);
}
static void auto_runtime_init() {
    if (!g_auto_ready) g_auto_ready = pthread_mutex_init(g_auto_mtx, 0) == 0;
    if (!g_iba_queue_ready) g_iba_queue_ready = pthread_mutex_init(g_iba_queue_mtx, 0) == 0;
    if (!g_auto_ready || !g_iba_queue_ready) return;
    pthread_mutex_lock(g_iba_queue_mtx); ++g_iba_epoch; if (!g_iba_epoch) ++g_iba_epoch; pthread_mutex_unlock(g_iba_queue_mtx);
    pthread_mutex_lock(g_auto_mtx); g_auto_shutdown = 0; g_auto_worker = 0; g_auto_command = 0; g_auto_need_tick = 0; g_auto_abort = 0; g_hmi_jobs = 0; g_run_fn = 0; g_run_arg = 0; g_auto_phase_seen = AUTO_IDLE; g_auto_text[0] = 0; pthread_mutex_unlock(g_auto_mtx);
    g_auto_player.reset();
}
static void auto_runtime_shutdown() {
    if (!g_auto_ready) return;
    pthread_mutex_lock(g_auto_mtx); g_auto_shutdown = 1; int tid = g_auto_joinable ? g_auto_tid : 0; g_auto_joinable = 0; pthread_mutex_unlock(g_auto_mtx);
    if (tid && tid != pthread_self()) pthread_join(tid, 0);
}

