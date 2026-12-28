/* cpl_hmi_buttons.inc: steering-wheel single-button hooks (PTT, telephone), the pause shared by the mute and Clamp R,
 * inputs with two directions, the scroll wheel's push and the keys of CarPlay's page, and the TerminalUI hardkeys'
 * state, CIC Home and RADIO (their hook: cpl_hmi_fullscreen.inc).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- steering-wheel single-button hooks (CPTTButton1 + CTelephoneButton) ----
 * Both proxies share the same SH4 handler layout (ptt_scan.h, no build table):
 *   valid(this,0) -> decode(msg, this+124, 3) -> valid(this,1) -> notify(this+80, this) -> notify(this+112, this)
 * Defaults:
 *   - mfl_voice (CPTTButton1): siri (while CarPlay is shown or voice 0x31 is active; BMW voice otherwise)
 *   - mfl_tel (CTelephoneButton): call (answer/end active CarPlay call even when hidden/camera,
 *     open CarPlay Phone when idle while CarPlay is shown; BMW phone otherwise)
 * Any single-button action from CPLSET/buttons.txt can be assigned to either button (or stock to disable). */
/* handler: what the hook calls for a message CarPlay does not take: HmiMain's handler (stock), or another plugin's hook
 * that was in the entry (AAPlugin hooks the voice key at its first Connect and keeps it; its hook calls HmiMain's
 * handler while its own session does not run). f: HmiMain's functions, found in stock (ptt_scan). */
struct PttFnsAt { unsigned long handler, stock; PttFns f; };
struct MflBtnState {
    PttFnsAt fns;
    const PttFnsAt* volatile b;
    unsigned long* slot;
    int in_next;         /* HMI thread: inside handler (a hook that calls ours back gets stock) */
    int swallowed;       /* press consumed by CarPlay (also consume release) */
    int held_btn_p1;     /* AP_BUTTON_* + 1 sent down, 0 = none */
    int cic_home_armed;  /* fire CIC Home on release */
    int cic_down;        /* last value the original handler decoded (stock CIC) */
    unsigned long ring_ms;   /* went down while a call rang: let go before CPL_RING_HOLD_MS accepts, later declines */
};
/* A ringing call and the telephone button: a short press accepts it, one held this long declines it (HID drop; the
 * iPhone sends a declined call to voicemail). Decided when the button is let go. */
enum { CPL_RING_HOLD_MS = 1500 };
static const char kPttVtable[] = CPL_PTT_VTABLE_SYM;
static const char kTelVtable[] = "_ZTVN22CPxyControlElementsMFL16CTelephoneButtonE";
static MflBtnState g_ptt;
static MflBtnState g_tel;
static int tel_call_state() { return g_cp_call_state ? g_cp_call_state() : CPL_CALL_IDLE; }
/* ---- one pause for the mute and Clamp R (pause_hold, pause_release, mute_pause_seen) ---- */
/* Shared pause state for HSCT mute (0x08 / 0x12) and Clamp R off-delay (under g_auto_mtx when ready).
 * Both can fire for the same car-off / quick off-on in either order: the first reason to hold sends Pause once,
 * and Play is sent once only when every hold reason has cleared (so Clamp R coming back neither sends a second Play
 * nor resumes under an active 0x08 knob mute or while 0x80 is still muted). */
enum { PAUSE_MUTE = 1, PAUSE_CLAMP = 2 };
enum { PAUSE_NOT_PLAYING = 0, PAUSE_SENT = 1, PAUSE_ADDED = 2, PAUSE_HELD = 3 };   /* pause_hold() */
static int g_pause_mask = 0;
static int pause_playing_locked(int allow_unknown);   /* Clamp R's Now Playing reader, below */
static void pause_lock()   { if (g_auto_ready) pthread_mutex_lock(g_auto_mtx); }
static void pause_unlock() { if (g_auto_ready) pthread_mutex_unlock(g_auto_mtx); }
static void pause_clear()  { pause_lock(); g_pause_mask = 0; pause_unlock(); }
static int pause_held()    { pause_lock(); int m = g_pause_mask; pause_unlock(); return m; }
/* Hold a pause for `bit`. Returns: 1 newly paused (sent Pause), 2 added bit to existing pause, 3 already held, 0 not playing. */
static int pause_hold(int bit, int allow_unknown) {
    if (!g_cp_input) return 0;
    int r = 0;
    pause_lock();
    if (g_pause_mask & bit) r = PAUSE_HELD;
    else if (g_pause_mask != 0) { g_pause_mask |= bit; r = PAUSE_ADDED; }
    else if (pause_playing_locked(allow_unknown)) { g_pause_mask = bit; r = PAUSE_SENT; }
    pause_unlock();
    if (r == PAUSE_SENT && g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_PAUSE, 1) == 0)
        g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_PAUSE, 0);
    return r;
}
/* Release `bit`. Returns 1 if this cleared the last hold and sent Play. !can_play drops all holds without sending Play. */
static int pause_release(int bit, int can_play) {
    int send = 0;
    pause_lock();
    if (g_pause_mask & bit) {
        if (!can_play) g_pause_mask = 0;
        else {
            g_pause_mask &= ~bit;
            if (g_pause_mask == 0) send = 1;
        }
    }
    pause_unlock();
    if (send && g_cp_input && g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_PLAY, 1) == 0)
        g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_PLAY, 0);
    return send;
}
/* The volume knob's mute (0x08 with Clamp R on) and the CIC's audio off (0x12: car off / sleep, or the knob with
 * Clamp R off) listed beside CarPlay's 0x80: pauses CarPlay (sharing the pause hold with Clamp R so car off/on does
 * not duplicate Pause/Play) and plays again once neither mute nor Clamp R holds it and 0x80 is back at state 0
 * (sounding; not while Siri or a call has the speakers). 0x12 requires Now Playing to report playing (matching Clamp R)
 * so an audio-off boot never starts music unasked. HMI thread (the table's listener). */
static void mute_pause_seen() {
    static const unsigned short kKnob[] = {HSCT_CONN_KNOB_MUTE}, kOff[] = {HSCT_CONN_MUTE}, kMine[] = {CONN_ENT};
    unsigned state = 0;
    int ent = hsct_has(kMine, 1, 0, &state), m8 = hsct_has(kKnob, 1, 0), m12 = hsct_has(kOff, 1, 0);
    if (ent < 0 || m8 < 0 || m12 < 0) return;   /* the table not readable now: no news, nothing changes */
    int muted = ent && (m8 || m12);
    if (!g_cp_input || !g_cp_busy || !g_cp_busy()) { pause_clear(); return; }
    if (muted && tel_call_state() == CPL_CALL_IDLE) {
        int r = pause_hold(PAUSE_MUTE, m8 != 0);
        if (r == PAUSE_SENT) clog("mute: CarPlay paused");
        else if (r == PAUSE_ADDED) clog("mute: CarPlay already paused");
        else if (r == PAUSE_NOT_PLAYING) clog("mute: the phone is not playing, nothing to pause");
    } else if (!muted && (pause_held() & PAUSE_MUTE)) {
        if (ent && state) return;          /* not sounding yet: the table changes again when it is */
        int in_call = tel_call_state() != CPL_CALL_IDLE;
        int resumed = pause_release(PAUSE_MUTE, ent && !in_call);
        if (!ent) clog("mute over, but CarPlay is not the source any more: stays paused");
        else if (in_call) clog("mute over during a call: stays paused");
        else if (resumed) clog("mute over: CarPlay plays again");
    }
}
/* ---- the single buttons: when CarPlay takes them, press, release, hook, install ---- */
static int tui_code_ptr(unsigned long a) {
#ifdef __SH__
    if (a & 1UL) return 0;
#endif
    return a >= HMI_CODE_LO && a < HMI_CODE_HI;
}
static int g_tk_appmgr_ready();
/* Whether CarPlay takes a steering-wheel button set to act now. */
static int btn_act_ready(int act) {
    if (act == CPL_ACT_STOCK) return 0;
    if (act == CPL_ACT_CIC_HOME) return g_tk_appmgr_ready() && g_live_disp && !g_cam;
    if (!g_cp_input) return 0;
    if (act == CPL_ACT_SIRI) return voice_lib() && voice_session() && (g_live_disp || g_v.st != V_IDLE);
    if (!g_cp_busy || !g_cp_busy()) return 0;
    if (act == CPL_ACT_CALL) return tel_call_state() != CPL_CALL_IDLE || (g_live_disp && !g_cam);
    if (act == CPL_ACT_CALL_ONLY) return tel_call_state() != CPL_CALL_IDLE;
    if (act == CPL_ACT_CALL_ACCEPT || act == CPL_ACT_CALL_END || act == CPL_ACT_MUTE)
        return tel_call_state() != CPL_CALL_IDLE || (g_live_disp && !g_cam);
    if (act >= CPL_ACT_HOLD && act <= CPL_ACT_DTMF_HASH) return tel_call_state() != CPL_CALL_IDLE;   /* a call's own */
    if (act == CPL_ACT_PLAY_PAUSE || act == CPL_ACT_PLAY || act == CPL_ACT_PAUSE ||
        act == CPL_ACT_NEXT || act == CPL_ACT_PREV)
        return 1;
    return g_live_disp && !g_cam;
}
static int mfl_btn_take(const MflBtnState* st, int btn_id) {
    int act = (int)btn_cfg()->action[btn_id];
    if (act == CPL_ACT_STOCK || st->cic_down) return 0;
    if (st->swallowed) return 1;
    return btn_act_ready(act);
}
static void mfl_btn_release_held(MflBtnState* st, const char* tag, const char* why) {
    int held = st->held_btn_p1;
    st->swallowed = 0;
    st->held_btn_p1 = 0;
    st->cic_home_armed = 0;
    st->ring_ms = 0;   /* a press on a ringing call cut off here sends nothing at a later key up */
    if (!held) return;
    int btn = held - 1;
    int rc = g_cp_input ? g_cp_input(CICPLAY_IN_BUTTON, btn, 0) : -1;
    if (g_logs) {
        char b[128]; unsigned n = put_str(b, 0, "KEY "); n = put_str(b, n, tag);
        n = put_str(b, n, " -> btn "); n = put_int(b, n, btn); n = put_str(b, n, " up (");
        n = put_str(b, n, why); n = put_str(b, n, "), rc"); b[n] = 0; clog_val(b, rc);
    }
}
static int act_is_media(int act);
static void btn_press_act(MflBtnState* st, int act, const char* tag) {
    st->swallowed = 1;
    if (act_is_media(act)) klist_poke();                   /* the cluster shows the track for a while (tracklist.on) */
    if (act == CPL_ACT_KNOB_RIGHT || act == CPL_ACT_KNOB_LEFT) {          /* one step a press */
        int rc = g_cp_input(CICPLAY_IN_KNOB, act == CPL_ACT_KNOB_RIGHT ? 1 : -1, 0);
        clog_btn_action(tag, cpl_action_name(act), "", rc);
        return;
    }
    if (act == CPL_ACT_CIC_HOME) {
        st->cic_home_armed = 1;
        clog_btn_action(tag, "cic_home", "down (on release)", 0);
        return;
    }
    if (act == CPL_ACT_CALL || act == CPL_ACT_CALL_ONLY) {
        int cs = tel_call_state();
        if (cs == CPL_CALL_ACTIVE) {
            int rc = g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_CALL_END, 1);
            if (rc == 0) st->held_btn_p1 = AP_BUTTON_CALL_END + 1;
            clog_btn_action(tag, "call_end", "down", rc);
        } else if (cs == CPL_CALL_RINGING) {
            st->ring_ms = (unsigned long)mono_ms() | 1UL;
            clog_btn_action(tag, "call ringing", "down (let go: accept, held: decline)", 0);
        } else if (klist_tel()) {                          /* the cluster's call list was open: its entry is called */
            clog_btn_action(tag, "call list entry", "", 0);
        } else if (act == CPL_ACT_CALL) {
            int rc = g_cp_input(CICPLAY_IN_REQUEST_UI, CPL_UI_PHONE, 0);
            clog_btn_action(tag, "phone", "", rc);
        }
        return;
    }
    int ui_id = btn_action_ui(act);
    if (ui_id >= 0) {
        int rc = g_cp_input(CICPLAY_IN_REQUEST_UI, ui_id, 0);
        clog_btn_action(tag, cpl_action_name(act), "", rc);
        return;
    }
    int hid = btn_action_hid(act);
    if (hid >= 0) {
        int rc = g_cp_input(CICPLAY_IN_BUTTON, hid, 1);
        if (rc == 0) {
            st->held_btn_p1 = hid + 1;
            if (hid == AP_BUTTON_SIRI) voice_ptt_kick();
        }
        clog_btn_action(tag, cpl_action_name(act), "down", rc);
    }
}
static void mfl_btn_up(MflBtnState* st, const char* tag) {
    if (st->ring_ms) {
        /* rounded as ring_ms was (| 1: never 0), so a key up in the same ms is 0 ms, not a wrap to "held" */
        int decline = ((unsigned long)mono_ms() | 1UL) - st->ring_ms >= (unsigned long)CPL_RING_HOLD_MS;
        int btn = decline ? AP_BUTTON_CALL_END : AP_BUTTON_CALL_ACCEPT;
        st->ring_ms = 0;
        if (tel_call_state() != CPL_CALL_RINGING) {   /* answered or ended meanwhile: a Drop now would hang up */
            clog_btn_action(tag, "call no longer ringing", "up (nothing sent)", 0);
        } else {
            int rc = g_cp_input ? g_cp_input(CICPLAY_IN_BUTTON, btn, 1) : -1;
            if (g_cp_input) g_cp_input(CICPLAY_IN_BUTTON, btn, 0);
            clog_btn_action(tag, decline ? "call_decline (held)" : "call_accept", "up", rc);
        }
    }
    int do_cic_home = st->cic_home_armed;
    mfl_btn_release_held(st, tag, "key up");
    if (do_cic_home) {
        int here = g_iba_tid != -1 && pthread_self() == g_iba_tid && !g_in_auto_tick;
        if (here) tui_go_cic_home("mfl -> CIC Home");
        else if (!hmi_post(JOB_CIC_HOME)) clog("[cpl.buttons.drop] mfl cic_home: executor not woken");
    }
}
static int mfl_btn_hook(MflBtnState* st, int btn_id, const char* tag, const char* cic_tag, void* self, void* msg) {
    const PttFnsAt* b = st->b;
    int status = *((const unsigned char*)msg + MSG_OP_AT) == MSG_OP_STATUS;
    if (!status || !mfl_btn_take(st, btn_id)) {
        int rc;
        if (st->in_next || b->handler == b->stock) rc = ((MsgHandler)b->stock)(self, msg);
        else { st->in_next = 1; rc = ((MsgHandler)b->handler)(self, msg); st->in_next = 0; }
        if (status) {
            int v = *((const unsigned char*)self + b->f.data);
            if (v != st->cic_down) { st->cic_down = v; clog_val(cic_tag, v); }
        }
        return rc;
    }
    typedef void (*Valid)(void*, int);
    typedef int (*Decode)(void*, void*, int);
    ((Valid)b->f.valid)(self, 0);
    if (!((Decode)b->f.decode)(msg, (char*)self + b->f.data, PTT_DEC_STD)) return 0;   /* as the original */
    ((Valid)b->f.valid)(self, 1);
    int v = *((const unsigned char*)self + b->f.data);
    if (v == 1 && !st->swallowed) {
        btn_press_act(st, (int)btn_cfg()->action[btn_id], tag);
    } else if (v == 0 && st->swallowed) {
        mfl_btn_up(st, tag);
    } else if (v != 0 && v != 1) {
        clog_val(tag, v);
    }
    return 1;
}
static int ptt_hook(void* self, void* msg) {
    return mfl_btn_hook(&g_ptt, CPL_BTN_MFL_VOICE, "ptt", "KEY ptt (BMW voice control)", self, msg);
}
static int tel_hook(void* self, void* msg) {
    return mfl_btn_hook(&g_tel, CPL_BTN_MFL_TEL, "tel_mfl", "KEY tel_mfl (BMW phone)", self, msg);
}
/* stock_path: where HmiMain's handler is remembered (0: not remembered). Another plugin's hook in the entry (AAPlugin's
 * voice-key hook, kept from its first Connect until it is unloaded) cannot be scanned; with the handler remembered from
 * an earlier session or by CPPlugin.so at boot (ptt_stock.h), ours goes in front of that hook (fns.handler) and decodes with
 * HmiMain's functions found in the remembered handler. Without it: no hook, as before. */
static void mfl_btn_install(MflBtnState* st, int btn_id, const char* vtable_sym, MsgHandler hook_fn,
                            void* self, const char* name, const char* no_vt_code, const char* bad_h_code,
                            const char* stock_path) {
    if (st->slot) return;
    int act = (int)btn_cfg()->action[btn_id];
    char t[192]; unsigned n;
    if (act == CPL_ACT_STOCK) {
        n = put_str(t, 0, name); n = put_str(t, n, " hook disabled by config (stock)"); t[n] = 0; clog(t);
        return;
    }
    if (act == CPL_ACT_SIRI && !voice_lib()) {
        n = put_str(t, 0, name); n = put_str(t, n, ": libcicplay without voice -> no hook"); t[n] = 0; clog(t);
        return;
    }
    unsigned long* vt = self ? (unsigned long*)dlsym(self, vtable_sym) : 0;
    unsigned long* slot = vt ? vt + PROP_HANDLER_SLOT : 0;                 /* vtable symbol + 32 bytes */
    unsigned long h = slot ? *slot : 0;
    if (h && h == (unsigned long)hook_fn && st->b) {       /* ours, given back by a hook that went in front of it */
        st->slot = slot;
        n = put_str(t, 0, name); n = put_str(t, n, " hook still in the entry"); t[n] = 0; clog(t);
        return;
    }
    PttFns f = {0, 0, 0, 0};
    unsigned long stock = h, next = 0, c = 0;
    int other_hook = 0;                                    /* the entry holds another plugin's hook (not HmiMain code) */
    int why = tui_code_ptr(h) ? ptt_scan((const unsigned char*)h, PTT_SCAN_BYTES, h, &f) : -1;
    if (why == PTT_SCAN_OK) {
        if (stock_path) stock_save(stock_path, vt, h);
    } else if (stock_path && vt && h && !(h & 1UL)) {
        other_hook = !tui_code_ptr(h);
        c = stock_load(stock_path, vt);
        if (c && c != h && tui_code_ptr(c) && ptt_scan((const unsigned char*)c, PTT_SCAN_BYTES, c, &f) == PTT_SCAN_OK) {
            stock = c; next = h; why = PTT_SCAN_OK;
        }
    }
    if (why < 0 && other_hook && !c) {                     /* HmiMain's handler not remembered yet */
        n = put_str(t, 0, name);
        n = put_str(t, n, ": stock handler not known yet (another plugin hooked first) - key left to it this boot: entry ");
        n = put_hex(t, n, h); t[n] = 0; clog(t);
        return;
    }
    if (why < 0) {
        n = put_str(t, 0, no_vt_code); n = put_str(t, n, " "); n = put_str(t, n, name);
        n = put_str(t, n, " hook disabled: vtable "); n = put_hex(t, n, (unsigned long)vt);
        n = put_str(t, n, " entry "); n = put_hex(t, n, h); t[n] = 0; clog(t);
        return;
    }
    if (why != PTT_SCAN_OK) {
        n = put_str(t, 0, bad_h_code); n = put_str(t, n, " "); n = put_str(t, n, name);
        n = put_str(t, n, " hook disabled: handler "); n = put_hex(t, n, h);
        n = put_str(t, n, " why "); n = put_int(t, n, why); t[n] = 0; clog(t);
        if (g_logs) {
            const unsigned long* c = (const unsigned long*)h;
            n = put_str(t, 0, name); n = put_str(t, n, " handler:");
            for (unsigned i = 0; i < 16; ++i) { t[n++] = ' '; n = put_hex(t, n, c[i]); }
            t[n] = 0; clog(t);
        }
        return;
    }
    /* field by field: avoid 12-byte struct copy sfunc (__movstrSI12_i4) on SH4 */
    st->fns.handler = next ? next : stock; st->fns.stock = stock;
    st->fns.f.valid = f.valid; st->fns.f.decode = f.decode; st->fns.f.notify = f.notify; st->fns.f.data = f.data;
    st->in_next = 0;
    st->b = &st->fns; st->slot = slot; *slot = (unsigned long)hook_fn;   /* one aligned store */
    n = put_str(t, 0, name); n = put_str(t, n, " hook installed (-> "); n = put_str(t, n, cpl_action_name(act));
    n = put_str(t, n, "): handler "); n = put_hex(t, n, stock);
    n = put_str(t, n, " valid "); n = put_hex(t, n, f.valid); n = put_str(t, n, " decode "); n = put_hex(t, n, f.decode);
    n = put_str(t, n, " notify "); n = put_hex(t, n, f.notify); t[n] = 0; clog(t);
    if (next) {
        n = put_str(t, 0, name); n = put_str(t, n, ": in front of another plugin's hook "); n = put_hex(t, n, next);
        n = put_str(t, n, " (HmiMain's handler remembered)"); t[n] = 0; clog(t);
    }
}
static void mfl_btn_restore(MflBtnState* st, MsgHandler hook_fn, const char* tag) {
    if (st->slot) {
        if (*st->slot == (unsigned long)hook_fn) *st->slot = st->b->handler;
        st->slot = 0;
    }
    if (st->swallowed || st->held_btn_p1) mfl_btn_release_held(st, tag, "session end");
    st->cic_down = 0;
}
static void ptt_install(void* self) {
    mfl_btn_install(&g_ptt, CPL_BTN_MFL_VOICE, kPttVtable, &ptt_hook, self, "ptt",
                    "[cpl.ptt.no_vtable]", "[cpl.ptt.bad_handler]", CPL_PTT_STOCK);
}
static void ptt_restore() { mfl_btn_restore(&g_ptt, &ptt_hook, "ptt"); }
static void tel_install(void* self) {
    mfl_btn_install(&g_tel, CPL_BTN_MFL_TEL, kTelVtable, &tel_hook, self, "tel",
                    "[cpl.tel.no_vtable]", "[cpl.tel.bad_handler]", 0);
}
static void tel_restore() { mfl_btn_restore(&g_tel, &tel_hook, "tel_mfl"); }
/* ---- inputs with two directions, the scroll wheel's push, and the keys of CarPlay's page: any action ---- */
static int act_is_media(int act) {
    return act == CPL_ACT_PLAY_PAUSE || act == CPL_ACT_PLAY || act == CPL_ACT_PAUSE || act == CPL_ACT_NEXT || act == CPL_ACT_PREV;
}
/* CarPlay could act on it now; source: CarPlay's audio is the one playing, which the media actions need.
 * stock has nothing to wait for. */
static int act_ready(int act, int source) {
    if (act == CPL_ACT_STOCK) return 1;
    return act_is_media(act) ? source : btn_act_ready(act);
}
/* Both directions: the message has to be taken from BMW before its direction is known. */
static int dir_ready(int pair, int source) {
    return act_ready(cpl_button_dir_action(btn_cfg(), pair, 0), source) &&
           act_ready(cpl_button_dir_action(btn_cfg(), pair, 1), source);
}
static MflBtnState g_rol_btn, g_key_btn[2], g_page_btn[CPL_BTN_TILT_RIGHT - CPL_BTN_KNOB_PRESS + 1], g_knob_btn;
/* The scroll wheel (roller_hook): down and up at once. */
static void roller_send(int push, int act) {
    const char* tag = push ? "roller push" : "roller turn";
    btn_press_act(&g_rol_btn, act, tag);
    mfl_btn_up(&g_rol_btn, tag);
}
/* A skip key's state: 1 = next pressed, 2 = previous pressed, 0 = released (every state arrives twice). */
static void key_send(int which, int v) {
    MflBtnState* st = &g_key_btn[which];
    const char* tag = which ? "skip panel" : "skip mfl";
    if (v == SKIP_UP) {
        if (g_key_held) key_forward(SKIP_UP);
        if (st->swallowed) mfl_btn_up(st, tag);
        return;
    }
    if (v != SKIP_NEXT && v != SKIP_PREV) return;
    int act = cpl_button_dir_action(btn_cfg(), which ? CPL_BTN_PANEL_SKIP : CPL_BTN_MFL_SKIP, v == SKIP_PREV);
    if (act == CPL_ACT_NEXT || act == CPL_ACT_PREV) { key_forward(act == CPL_ACT_NEXT ? SKIP_NEXT : SKIP_PREV); klist_poke(); return; }
    if (act == CPL_ACT_STOCK || st->swallowed || !act_ready(act, cp_is_source())) return;
    btn_press_act(st, act, tag);
}
/* Knob, its push, BACK and the tilts, which HmiMain gives CarPlay's page while it is shown: 1 = done here, 0 = the
 * default (cp_forward_key). stock: nothing is sent, the car has no use for them on this page. */
static int page_key(unsigned key, int steps, int down) {
    if (key == CIC_KEY_ROTARY_PLUS || key == CIC_KEY_ROTARY_MINUS) {
        int act = cpl_button_dir_action(btn_cfg(), CPL_BTN_KNOB, key == CIC_KEY_ROTARY_MINUS);
        if (act == CPL_ACT_KNOB_RIGHT || act == CPL_ACT_KNOB_LEFT) {
            g_cp_input(CICPLAY_IN_KNOB, act == CPL_ACT_KNOB_RIGHT ? steps : -steps, 0);
        } else if (act != CPL_ACT_STOCK && btn_act_ready(act)) {
            btn_press_act(&g_knob_btn, act, "knob");
            mfl_btn_up(&g_knob_btn, "knob");
        }
        return 1;
    }
    int btn = cpl_button_from_page_key(key);
    if (btn < 0) return 0;
    int act = (int)btn_cfg()->action[btn];
    if (act == CPL_ACT_PAN || (btn == CPL_BTN_KNOB_PRESS && act == CPL_ACT_SELECT) ||
        (btn == CPL_BTN_BACK && act == CPL_ACT_BACK)) return 0;
    if (act == CPL_ACT_CIC_HOME && !g_tk_appmgr_ready()) return 0;        /* it could not leave: keep the default */
    MflBtnState* st = &g_page_btn[btn - CPL_BTN_KNOB_PRESS];
    const char* tag = cpl_button_name(btn);
    if (!down) { if (st->swallowed) mfl_btn_up(st, tag); return 1; }
    if (act != CPL_ACT_STOCK && !st->swallowed && btn_act_ready(act)) btn_press_act(st, act, tag);
    return 1;
}
static void page_keys_release(const char* why) {
    for (int i = 0; i <= CPL_BTN_TILT_RIGHT - CPL_BTN_KNOB_PRESS; ++i) {
        MflBtnState* st = &g_page_btn[i];
        if (st->swallowed || st->held_btn_p1) mfl_btn_release_held(st, cpl_button_name(CPL_BTN_KNOB_PRESS + i), why);
    }
}

/* ---- TerminalUI hardkeys (MENU, OPTION, MEDIA, RADIO, TEL, NAV): state, CIC Home, RADIO (the hook: cpl_hmi_fullscreen.inc) ----
 * Runtime-resolved with no per-build address tables (tui_key_scan.h):
 *   - _ZTV23CTerminalUIInputHandler word 5 (+0x14): CTerminalUIInputHandler::handleKeyCode(
 *       this, keyCode, bPressed, bLong, int* steps), verified by tui_key_check_handler().
 *   - _ZN14CHmiMainMenuL615controllerEventEPK9CHmiEvent: scanned by tui_key_scan_appmgr() for
 *       CHmiApplicationManager::getInstance(); runtime-verified against
 *       _ZTV22CHmiApplicationManager + 8 and valid vtable +0x14 (setActiveApp(15)).
 *
 * Safety:
 *   - CHmiApplicationManager is always resolved (also used by the OEM exit icon).
 *   - If all 6 TUI hardkeys are configured to stock, _ZTV23CTerminalUIInputHandler is not hooked.
 *   - If CHmiApplicationManager resolution fails: MENU and any cic_home binding stay stock CIC so
 *     the user is never stranded without a CIC Home button; all other hardkeys still run.
 *   - Only active while CarPlay is shown on screen (g_live_disp && !g_cam). Outside CarPlay
 *     every key passes straight to HmiMain's original handler.
 *   - Installed at Connect (keys_install), restored at session end and destroy (keys_restore). */
static const char kTuiKeyVtable[] = "_ZTV23CTerminalUIInputHandler";
static const char kMainMenuCtrlEv[] = "_ZN14CHmiMainMenuL615controllerEventEPK9CHmiEvent";
static const char kAppMgrVtable[] = "_ZTV22CHmiApplicationManager";
/* CIC_KEY_* (the hardkeys' codes) and CIC_APP_MAINMENU: hmi_object.h. */
typedef int (*TuiKeyFn)(void*, unsigned, int, int, int*);
struct TuiKeyState {
    unsigned long orig;
    unsigned long* slot;
    unsigned long get_appmgr;
    unsigned long appmgr_vptr;
    int appmgr_ok;
};
struct TuiKeySlot {
    int swallowed;       /* press consumed by CarPlay (also consume release) */
    int held_btn_p1;     /* AP_BUTTON_* + 1 sent down, 0 = none */
    int cic_home_armed;  /* fire tui_go_cic_home() on release */
};
static TuiKeyState g_tk;
static TuiKeySlot g_tui_slots[CPL_BTN_TUI_COUNT];
static int g_tk_appmgr_ready() { return g_tk.appmgr_ok; }
static void tui_keys_release(const char* why) {
    page_keys_release(why);
    for (int i = 0; i < CPL_BTN_TUI_COUNT; ++i) {
        int held = g_tui_slots[i].held_btn_p1;
        g_tui_slots[i].swallowed = 0;
        g_tui_slots[i].held_btn_p1 = 0;
        g_tui_slots[i].cic_home_armed = 0;
        if (!held) continue;
        int btn = held - 1;
        int rc = g_cp_input ? g_cp_input(CICPLAY_IN_BUTTON, btn, 0) : -1;
        if (g_logs) {
            char b[112]; unsigned n = put_str(b, 0, "KEY "); n = put_str(b, n, cpl_button_name(i));
            n = put_str(b, n, " released ("); n = put_str(b, n, why); n = put_str(b, n, "), rc");
            b[n] = 0; clog_val(b, rc);
        }
    }
}
static int tui_go_cic_home(const char* why) {
    if (!g_tk.appmgr_ok || !g_tk.get_appmgr || !g_tk.appmgr_vptr) return 0;
    typedef void* (*GetAppMgr)();
    typedef void (*SetActiveApp)(void*, int);
    void* mgr = ((GetAppMgr)g_tk.get_appmgr)();
    if (!mgr || *(unsigned long*)mgr != g_tk.appmgr_vptr) {
        clog("[cpl.tui_key.appmgr_vptr] CIC Home aborted: appmgr vptr mismatch");
        return 0;
    }
    unsigned long fn = ((const unsigned long*)g_tk.appmgr_vptr)[iba_lay()->appmgr_set];
    if (!tui_code_ptr(fn)) {
        clog("[cpl.tui_key.appmgr_fn] CIC Home aborted: bad setActiveApp slot");
        return 0;
    }
    tilt_release(why);
    tui_keys_release(why);
    g_live_user = 0; g_focus_left = 1;
    screen_visible_sync();
    if (g_logs) {
        char b[96]; unsigned n = put_str(b, 0, why); n = put_str(b, n, " (setActiveApp 15)"); b[n] = 0;
        clog(b);
    }
    ((SetActiveApp)fn)(mgr, CIC_APP_MAINMENU);
    return 1;
}
/* CHmiApplicationManager, checked as for tui_go_cic_home: the vptr word (layout appmgr_set / appmgr_get: 5 setActiveApp,
 * 6 getActiveApp; 7 / 8 on B0909-500-0920E) or 0. */
static unsigned long tui_appmgr_fn(void** mgr_out, unsigned word) {
    *mgr_out = 0;
    if (!g_tk.appmgr_ok || !g_tk.get_appmgr || !g_tk.appmgr_vptr) return 0;
    typedef void* (*GetAppMgr)();
    void* mgr = ((GetAppMgr)g_tk.get_appmgr)();
    if (!mgr || *(unsigned long*)mgr != g_tk.appmgr_vptr) return 0;
    unsigned long fn = ((const unsigned long*)g_tk.appmgr_vptr)[word];
    if (!tui_code_ptr(fn)) return 0;
    *mgr_out = mgr;
    return fn;
}
/* HmiMain's active application (CHmiApplicationManager vtable +0x18, +0x20 on B0909-500-0920E, as
 * CHmiMainMenuL6::controllerEvent reads it), -1 not known. */
static int tui_active_app() {
    void* mgr; unsigned long fn = tui_appmgr_fn(&mgr, iba_lay()->appmgr_get);
    typedef int (*GetActiveApp)(void*);
    return fn ? ((GetActiveApp)fn)(mgr) : -1;
}
/* ---- the stock RADIO key: CarPlay left, the radio's application kept ---- */
/* The stock RADIO key on the CarPlay page (HMI thread, before the stock handler runs). Stock RADIO is
 * setActiveApp(5) (the radio; 15 in a state not looked into) and the radio takes the audio, so CarPlay is left here,
 * before the source changes: the whole display stops (no background audio), and HmiMain showing page 410 again in
 * the next seconds is not taken as a return. Which application HmiMain switched to is read after the stock handler
 * (JOB_SRC_APP), so that application can be set again if page 410 comes back (src_page_back). */
static void radio_leave() {
    tilt_release("RADIO");
    tui_keys_release("RADIO");
    g_src_app_pre = tui_active_app(); g_src_app = -1;
    src_away_mark("KEY radio -> stock radio: leave CarPlay, its display stops (the radio takes the audio)");
    if (!hmi_post(JOB_SRC_APP)) clog("RADIO: the radio's application not read (HMI executor not usable)");
}
/* HMI job after RADIO: the application the stock handler switched to. */
static void src_app_job() {
    int cur = tui_active_app();
    if (g_src_app < 0 && cur >= 0 && cur != g_src_app_pre) g_src_app = cur;
    if (g_logs) {
        char b[112]; unsigned n = put_str(b, 0, "RADIO: active application before ");
        n = put_int(b, n, g_src_app_pre); n = put_str(b, n, ", after "); n = put_int(b, n, cur);
        n = put_str(b, n, ", kept "); n = put_int(b, n, g_src_app); b[n] = 0; clog(b);
    }
}
static void src_page_back() {
    if (g_src_back_sent || g_src_app < 0) return;
    g_src_back_sent = 1;
    if (!hmi_post(JOB_SRC_BACK)) clog("page 410 back: the radio's application not set again (HMI executor not usable)");
}
/* HMI job: page 410 came back while away after RADIO. HmiMain's application is set again to the one RADIO went to,
 * once per window, only if HmiMain has left it (an unchanged one would be set to itself). */
static void src_back_job() {
    int cur = tui_active_app();
    int want = g_src_app;
    if (g_logs) {
        char b[112]; unsigned n = put_str(b, 0, "page 410 back after RADIO: active application ");
        n = put_int(b, n, cur); n = put_str(b, n, ", RADIO's "); n = put_int(b, n, want); b[n] = 0; clog(b);
    }
    if (g_live_user || !src_away() || want < 0 || cur == want) return;
    void* mgr; unsigned long fn = tui_appmgr_fn(&mgr, iba_lay()->appmgr_set);
    if (!fn) { clog("[cpl.tui_key.appmgr_fn] RADIO's application not set again: no CHmiApplicationManager"); return; }
    clog_val("page 410 back after RADIO -> RADIO's application again (setActiveApp)", want);
    typedef void (*SetActiveApp)(void*, int);
    ((SetActiveApp)fn)(mgr, want);
}
