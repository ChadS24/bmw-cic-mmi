/* cpl_hmi_keys.inc: steering-wheel and panel skip keys, buttons.txt, the scroll wheel, the voice key's early 0x31
 * (voice_ptt_kick); put in by keys_install (cpl_hmi_clamp.inc).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= steering-wheel / panel skip keys -> phone ======================= */
/* AAPlugin's hook (see its notes): HmiMain exports the key proxy classes by name and
 * the plugin replaces entry 8 (the message handler) of their vtables, in HmiMain's
 * writable data (no code is patched):
 *   CPxyControlElementsMFL::CSearchSwitch1   steering-wheel search keys
 *   CPxyCECenterStack::CPushButtonSkip       |<< >>| under the CD/DVD slot
 * While CarPlay's audio (0x80) is the source the keys are CarPlay's alone: the hook decodes the message itself as
 * HmiMain's handler does, without its listeners (key_quiet below), reads the key state with the class getter
 * (1 / 2 = pressed, 0 = released, every state arrives twice; steering wheel: 1 = next, 2 = previous, panel: 1 =
 * previous, 2 = next) and sends it to the phone as airplay_button NEXT / PREVIOUS, down then up on release;
 * duplicates are dropped. On any other source HmiMain's handler runs and the phone gets nothing.
 * Safety: only with a known HmiMain profile, only if the vtable entry still holds
 * HmiMain's own handler and the first 12 bytes of the getter match; installed at a
 * Connect (never at create) and given back when the session ends and in destroy.
 * AAPlugin hooks the same entries (once per boot, at its first Connect, only if the
 * entry holds HmiMain's handler) and keeps them until it is unloaded; its hook calls
 * HmiMain's handler itself, then sends the key to the phone only while its own session
 * runs. So a session that finds another plugin's hook in the entry goes in front of it
 * (key_next): what CarPlay does not take goes to that hook, which gives it to HmiMain;
 * what CarPlay takes is decoded with HmiMain's own functions (key_quiet_*). At the end
 * of the session the entry gets back what was in it (AAPlugin's hook, or HmiMain's
 * handler, which AAPlugin then finds at its first Connect). AAPlugin does not get the
 * keys in a boot where its first Connect falls inside a CarPlay session.
 * AAPlugin's own restore (keys_restore, called from aap_destroy) writes HmiMain's handler back unconditionally,
 * without checking that the entry still holds its hook. So if ours is in front of AAPlugin's when AAPlugin is
 * unloaded, our hook is overwritten with HmiMain's handler, never with a pointer into an unloaded plugin; our
 * restore then finds the entry no longer ours and leaves it. This design relies on that. */
typedef int (*MsgHandler)(void*, void*);
typedef void (*KeyGetter)(void*, int*);
static const unsigned long kKeyGetterSig[3] = {0x2f962f86UL, 0x2fe62fc6UL, 0xc70e4f22UL};
struct KeyHook {
    const char* vtable; unsigned long orig, getter; MsgHandler hook;
    unsigned long* slot; const char* tag;
};
static int key_hook_mfl(void*, void*);
static int key_hook_panel(void*, void*);
static KeyHook g_kh[2] = {
    {"_ZTVN22CPxyControlElementsMFL14CSearchSwitch1E", 0x08ba0bb0UL, 0x08ba0b60UL, &key_hook_mfl, 0, "KEY mfl"},
    {"_ZTVN17CPxyCECenterStack15CPushButtonSkipE", 0x08b935dcUL, 0x08b9358cUL, &key_hook_panel, 0, "KEY panel"},
};
static int g_keys_xlat = 0, g_key_held = 0;
/* The entry's value when our hook went in, if it was another plugin's hook (else 0: HmiMain's handler, g_kh.orig).
 * Kept after the session: if that hook went in front of ours, it may still call ours. */
static unsigned long g_kh_next[2] = {0, 0};
static int g_kh_in_next[2] = {0, 0};   /* HMI thread: inside g_kh_next (a hook that calls ours back gets HmiMain's) */
static int key_next(int which, void* self, void* msg) {
    unsigned long f = g_kh_next[which];
    if (!f || g_kh_in_next[which]) return ((MsgHandler)g_kh[which].orig)(self, msg);
    g_kh_in_next[which] = 1;
    int rc = ((MsgHandler)f)(self, msg);
    g_kh_in_next[which] = 0;
    return rc;
}
/* ---- a key proxy's message without HmiMain's listeners ----
 * HmiMain's handler for a status message (byte msg+8 == 12) is valid(this, 0); decode(msg, this+124[, n]); valid(this,
 * 1); notify(this+80, this); notify(this+112, this) (ptt_scan.h finds the three functions). The listeners behind the
 * two notify calls are what reacts in the car (the cluster's list and its "AUX active" message, BMW's own players,
 * BMW voice control). While CarPlay takes a key the hook calls valid / decode / valid itself and no notify, as
 * mfl_btn_hook does for the voice and telephone keys. A press stays with whoever took it until its release, for each
 * proxy instance (one message reaches several): a key BMW saw go down is BMW's until it comes up, and ours likewise. */
struct QuietInst { const void* self; unsigned char bmw_down, own_down; };
/* A skip key's state as the getter gives it (steering wheel; the panel's is turned round in key_hook). */
enum { SKIP_UP = 0, SKIP_NEXT = 1, SKIP_PREV = 2 };
struct KeyQuiet { unsigned long valid, decode; int dec_n; long data; QuietInst inst[4]; };   /* data: decode's this + data */
static QuietInst* key_quiet_inst(KeyQuiet* q, const void* self) {
    for (int i = 0; i < (int)IBA_N(q->inst); ++i) if (q->inst[i].self == self) return &q->inst[i];
    for (int i = 0; i < (int)IBA_N(q->inst); ++i) if (!q->inst[i].self) { q->inst[i].self = self; return &q->inst[i]; }
    return 0;                                              /* more instances than expected: HmiMain's */
}
/* This status message is ours to decode, given whether CarPlay would take the key now. */
static int key_quiet_take(KeyQuiet* q, QuietInst* in, int take_now) {
    if (!q->valid || !q->decode || !in || in->bmw_down) return 0;
    return in->own_down || take_now;
}
/* What HmiMain's handler does but the notify calls: 1, or 0 when decode refuses the message (as the handler). */
static int key_quiet_decode(const KeyQuiet* q, void* self, void* msg) {
    typedef void (*Valid)(void*, int);
    typedef int (*Decode3)(void*, void*, int);
    typedef int (*Decode2)(void*, void*);
    ((Valid)q->valid)(self, 0);
    int ok = q->dec_n == PTT_DEC_2ARG ? ((Decode2)q->decode)(msg, (char*)self + q->data)
                                      : ((Decode3)q->decode)(msg, (char*)self + q->data, q->dec_n);
    if (!ok) return 0;
    ((Valid)q->valid)(self, 1);
    return 1;
}
static void key_quiet_note(QuietInst* in, int ours, int down) {
    if (!in) return;
    in->own_down = (unsigned char)(ours && down);
    in->bmw_down = (unsigned char)(!ours && down);
}
static void key_quiet_reset(KeyQuiet* q) {
    for (int i = 0; i < (int)IBA_N(q->inst); ++i) { q->inst[i].self = 0; q->inst[i].bmw_down = 0; q->inst[i].own_down = 0; }
}
/* The functions of the handler at h (dec_n as in ptt_scan_dec); none found: valid = 0 and HmiMain's handler runs. */
static void key_quiet_find(KeyQuiet* q, unsigned long h, int dec_n, const char* tag) {
    PttFns f = {0, 0, 0, 0};
    int why = h ? ptt_scan_dec((const unsigned char*)h, PTT_SCAN_BYTES, h, &f, dec_n) : PTT_SCAN_NO_CALLS;
    q->valid = 0; q->decode = 0; q->dec_n = dec_n; q->data = PROP_DATA_STD; key_quiet_reset(q);
    if (why == PTT_SCAN_OK) { q->valid = f.valid; q->decode = f.decode; q->data = f.data; }
    char t[160]; unsigned n = put_str(t, 0, tag);
    n = put_str(t, n, why == PTT_SCAN_OK ? ": CarPlay's while it is the source, valid " : ": HmiMain's handler always runs, scan");
    if (why == PTT_SCAN_OK) { n = put_hex(t, n, f.valid); n = put_str(t, n, " decode "); n = put_hex(t, n, f.decode); }
    else { n = put_str(t, n, " "); n = put_int(t, n, why); }
    t[n] = 0; clog(t);
}
static KeyQuiet g_kq[2];
/* CarPlay's audio is the source: 0x80 ours and not gone from the connection table. */
static int cp_is_source() {
    return g_cp_input && g_cp_busy && g_cp_busy() && media_held() && !g_ent_gone_ms;
}
static void key_forward(int v) {
    if (!g_cp_input) return;
    int button = v == SKIP_NEXT ? AP_BUTTON_NEXT : v == SKIP_PREV ? AP_BUTTON_PREVIOUS : -1;
    if (button < 0) {                                      /* released */
        if (v == SKIP_UP && g_key_held) { g_cp_input(CICPLAY_IN_BUTTON, g_key_held - 1, 0); g_key_held = 0; }
        return;
    }
    if (button + 1 == g_key_held) return;                  /* repeated state */
    if (g_key_held) g_cp_input(CICPLAY_IN_BUTTON, g_key_held - 1, 0);
    g_cp_input(CICPLAY_IN_BUTTON, button, 1);
    g_key_held = button + 1;
}
/* ---------------- configurable button mappings (CPLSET/buttons.txt) ---------------- */
static CplButtonConfig g_btn_cfg;
static int g_btn_cfg_init = 0;
static const CplButtonConfig* btn_cfg() {
    if (!g_btn_cfg_init) { cpl_buttons_defaults(&g_btn_cfg); g_btn_cfg_init = 1; }
    return &g_btn_cfg;
}
static void btn_cfg_on_err(void*, unsigned line_no, int err, const char* key, const char* val) {
    char b[160]; unsigned n = put_str(b, 0, "[cpl.buttons.bad_line] line ");
    n = put_int(b, n, (int)line_no); n = put_str(b, n, " err="); n = put_int(b, n, err);
    n = put_str(b, n, " "); n = put_str(b, n, key ? key : "");
    if (val && val[0]) { n = put_str(b, n, "="); n = put_str(b, n, val); }
    b[n] = 0; clog(b);
}
static void buttons_load() {
    cpl_buttons_defaults(&g_btn_cfg);
    g_btn_cfg_init = 1;
    int fd = open(CPL_BUTTONS_TXT, O_RDONLY, 0);
    if (fd < 0) {
        if (g_logs) clog("buttons: defaults (no " CPL_BUTTONS_TXT ")");
        return;
    }
    static char buf[8192];
    unsigned total = 0;
    while (total + 1 < sizeof buf) {
        int r = read(fd, buf + total, (unsigned)(sizeof buf - 1 - total));
        if (r <= 0) break;
        total += (unsigned)r;
    }
    close(fd);
    buf[total] = 0;
    CplButtonParseStats st;
    cpl_buttons_parse(buf, total, &g_btn_cfg, &st, &btn_cfg_on_err, 0);
    if (g_logs) {
        static char b[1024]; unsigned n = put_str(b, 0, "buttons: loaded " CPL_BUTTONS_TXT " (applied=");
        n = put_int(b, n, (int)st.applied); n = put_str(b, n, " err="); n = put_int(b, n, (int)st.errors);
        n = put_str(b, n, ")"); b[n] = 0; clog(b);
        n = put_str(b, 0, "buttons:");
        for (int i = 0; i < CPL_BTN_COUNT && n + 40 < sizeof b; ++i) {
            if (g_btn_cfg.action[i] == CPL_ACT_PAIR) continue;             /* as its pair, logged above */
            n = put_str(b, n, " "); n = put_str(b, n, cpl_button_name(i));
            n = put_str(b, n, "="); n = put_str(b, n, cpl_action_name(g_btn_cfg.action[i]));
        }
        b[n] = 0; clog(b);
    }
    if (g_btn_cfg.action[CPL_BTN_MENU] != CPL_ACT_STOCK && !cpl_button_has_cic_home(&g_btn_cfg)) {
        clog("[cpl.buttons.no_cic_home] menu remapped with no button set to cic_home (use OEM exit icon or BACK to leave)");
    }
}
static int btn_action_hid(int act) {
    switch (act) {
    case CPL_ACT_SELECT: return AP_BUTTON_SELECT;
    case CPL_ACT_HOME: return AP_BUTTON_HOME;
    case CPL_ACT_BACK: return AP_BUTTON_BACK;
    case CPL_ACT_SIRI: return AP_BUTTON_SIRI;
    case CPL_ACT_PLAY_PAUSE: return AP_BUTTON_PLAY_PAUSE;
    case CPL_ACT_PLAY: return AP_BUTTON_PLAY;
    case CPL_ACT_PAUSE: return AP_BUTTON_PAUSE;
    case CPL_ACT_NEXT: return AP_BUTTON_NEXT;
    case CPL_ACT_PREV: return AP_BUTTON_PREVIOUS;
    case CPL_ACT_CALL_ACCEPT: return AP_BUTTON_CALL_ACCEPT;
    case CPL_ACT_CALL_END: return AP_BUTTON_CALL_END;
    case CPL_ACT_MUTE: return AP_BUTTON_MUTE;
    case CPL_ACT_HOLD: return CICPLAY_BTN_HOLD;       /* no keys of the phone's: libcicplay sends them as iAP2 messages */
    default: return act >= CPL_ACT_DTMF_0 && act <= CPL_ACT_DTMF_HASH ? CICPLAY_BTN_DTMF + (act - CPL_ACT_DTMF_0) : -1;
    }
}
static int btn_action_ui(int act) {
    switch (act) {
    case CPL_ACT_MAPS: return CPL_UI_MAPS;
    case CPL_ACT_NOW_PLAYING: return CPL_UI_NOW_PLAYING;
    case CPL_ACT_PHONE: return CPL_UI_PHONE;
    case CPL_ACT_MUSIC: return CPL_UI_MUSIC;
    default: return -1;
    }
}
/* ---- the voice key's 0x31 from the press (voice_ptt_kick) ---- */
static void voice_ptt_kick() {
    /* 0x31 from the press on (voice_ptt_wanted); the executor worker may be idle (picture hidden): wake it.
       On the HMI thread (where the executor's jobs run) issue the 0x31 request immediately from the key handler
       rather than waiting in the executor queue, which can be delayed by seconds under heavy SH4 load and cause
       the CIC to grant 0x31 after Siri has already closed the mic. Skip if inside auto_tick (avoid nested dispatch)
       or off the HMI thread (iba_before). */
    long now = mono_ms(); g_v_ptt_at = now ? now : 1;
    static int told_thread = 0;
    int here = g_iba_tid != -1 && pthread_self() == g_iba_tid && !g_in_auto_tick;
    if (!told_thread) {
        told_thread = 1;
        clog_val(here ? "voice key: on the HMI thread, 0x31 is asked from the key handler; thread"
                      : "voice key: not on the HMI thread (or before its first job), 0x31 goes through the executor; thread",
                 (int)pthread_self());
    }
    if (here) voice_tick(g_app, now);
    if (!hmi_post(JOB_VOICE)) clog("voice: Siri key, executor not woken (0x31 waits for the phone's mic)");
}
static void clog_btn_action(const char* src, const char* act_name, const char* edge, int rc) {
    if (!g_logs) return;
    char b[128]; unsigned n = 0;
    if (rc != 0) n = put_str(b, n, "[cpl.buttons.drop] ");
    n = put_str(b, n, "KEY "); n = put_str(b, n, src); n = put_str(b, n, " -> ");
    n = put_str(b, n, act_name);
    if (edge && edge[0]) { n = put_str(b, n, " "); n = put_str(b, n, edge); }
    if (rc != 0) { n = put_str(b, n, " not taken, rc="); n = put_int(b, n, rc); }
    b[n] = 0; clog(b);
}

/* ---- the skip keys' hook (key_hook) ---- */
static int dir_ready(int pair, int source);                /* below, beside the steering-wheel buttons */
static void key_send(int which, int v);
static int key_hook(int which, void* self, void* msg) {
    KeyQuiet* q = &g_kq[which];
    int pair = which == 0 ? CPL_BTN_MFL_SKIP : CPL_BTN_PANEL_SKIP;
    int on = cpl_button_pair_on(btn_cfg(), pair);
    QuietInst* in = on && *((const unsigned char*)msg + MSG_OP_AT) == MSG_OP_STATUS ? key_quiet_inst(q, self) : 0;
    int ours = key_quiet_take(q, in, dir_ready(pair, cp_is_source()));
    int rc = ours ? key_quiet_decode(q, self, msg) : key_next(which, self, msg);
    if (!on || (ours && !rc)) return rc;
    int v = -1;
    ((KeyGetter)g_kh[which].getter)(self, &v);
    key_quiet_note(in, ours, v == SKIP_NEXT || v == SKIP_PREV);
    if (g_logs) {
        char t[64]; unsigned n = put_str(t, 0, g_kh[which].tag); n = put_str(t, n, ours ? " (CarPlay's)" : " (BMW's)");
        t[n] = 0; clog_val(t, v);
    }
    if (which == 1 && (v == SKIP_NEXT || v == SKIP_PREV)) v = SKIP_NEXT + SKIP_PREV - v;      /* panel: 1 = previous, 2 = next */
    if (ours || v == SKIP_UP) key_send(which, v);                /* a press we sent is let go however it ends */
    return rc;
}
static int key_hook_mfl(void* self, void* msg) { return key_hook(0, self, msg); }
static int key_hook_panel(void* self, void* msg) { return key_hook(1, self, msg); }

/* ---- steering wheel with a scroll wheel: mfl_wheel (turn, default skip), mfl_wheel_press (push, default play_pause) ---- */
/* mfl_roller.h: the proxies, their values and the checks. F-series wheels have it in place of the search keys. While 0x80
 * (AUX IN) is the source the cluster says "AUX active. Steer. wheel switch controls inactive!", as with any AUX source,
 * but the head unit still gets its messages. Down is next, as in a track list.
 * Turn (mfl_wheel=skip, mfl_wheel_inverted=1 turns it the other way round, or mfl_wheel_up / mfl_wheel_down): a tap of that direction's action once a flick, or one knob
 * step for every message with a step (knob). Push (mfl_wheel_press, held 700 ms or longer: mfl_wheel_hold): a tap of
 * its action on the release. A media action (play_pause, play, pause, next, prev) needs 0x80 ours and listed, no Siri
 * or call sound on and no skip key held; any other is gated as on the other steering-wheel buttons (btn_act_ready).
 * While the gates of both directions (of push and hold) are open the wheel is CarPlay's alone: the message is decoded
 * without HmiMain's listeners (key_quiet_*), so the cluster does not react. Otherwise HmiMain's handler
 * runs and the phone gets nothing. stock: that half is not hooked. No addresses per build: the handler is the vtable's
 * entry 8 (dlsym), and it and its getter must be the code mfl_roller.h describes, or there is no hook; if ptt_scan
 * does not find its functions, HmiMain's handler always runs first (and the phone still gets the wheel). */
static const char* const kRollerVtable[2] = {"_ZTVN22CPxyControlElementsMFL12CRotaryStepsE",
                                             "_ZTVN22CPxyControlElementsMFL12CRotaryPressE"};
static unsigned long* g_rol_slot[2] = {0, 0};
static unsigned long g_rol_orig[2] = {0, 0};       /* kept after restore: a call may still be on its way */
static Roller g_rol;                               /* .bss */
static KeyQuiet g_rol_q[2];
static int g_rol_logged = 0;
static int roller_source_ok() {
    return g_cp_input && g_cp_busy && g_cp_busy() && media_held() && g_ent_seen && !g_ent_gone_ms && g_v.st == V_IDLE &&
           !g_key_held;
}
static int act_ready(int act, int source);                 /* below, beside the other steering-wheel buttons */
static void roller_send(int push, int act);
static int roller_push_act(int held) { return (int)btn_cfg()->action[held ? CPL_BTN_MFL_WHEEL_HOLD : CPL_BTN_MFL_WHEEL_PRESS]; }
static int roller_on(int push) {
    return push ? roller_push_act(0) != CPL_ACT_STOCK || roller_push_act(1) != CPL_ACT_STOCK
                : cpl_button_pair_on(btn_cfg(), CPL_BTN_MFL_WHEEL);
}
static int roller_hook(int push, void* self, void* msg) {
    int op = *((const unsigned char*)msg + MSG_OP_AT);             /* before the handler: 12 is a status message */
    int src = roller_source_ok();
    int list = klist_wheel_open();                         /* the cluster's call list is open: the wheel is its */
    int songs = !list && klist_songs_take(push, src);      /* the song list: a turn opens it, a push is its while open */
    int stock_ok = push ? act_ready(roller_push_act(0), src) && act_ready(roller_push_act(1), src)
                        : dir_ready(CPL_BTN_MFL_WHEEL, src);
    int ok = list || songs || stock_ok;
    QuietInst* in = op == MSG_OP_STATUS ? key_quiet_inst(&g_rol_q[push], self) : 0;
    int ours = key_quiet_take(&g_rol_q[push], in, ok);
    int rc = ours ? key_quiet_decode(&g_rol_q[push], self, msg) : ((MsgHandler)g_rol_orig[push])(self, msg);
    if (op != MSG_OP_STATUS || rc != 1) return rc;
    const char* val = (const char*)self + g_rol_q[push].data;
    int raw = push ? *(const int*)val : (int)*(const unsigned char*)val;
    if (push) key_quiet_note(in, ours, raw == 1);
    if (g_rol_q[push].valid) ok = ours && ok;              /* sent only what BMW did not get, and only while still open */
    unsigned long now = (unsigned long)mono_ms();
    int act = push ? roller_push(&g_rol, self, raw, now) : roller_turn(&g_rol, self, (unsigned)raw, now);
    if (list) {
        if (ok && (push ? act == ROLLER_SHORT_PUSH : g_rol.step != 0)) klist_wheel(push ? 0 : g_rol.step, push);
        return rc;
    }
    if (songs) {
        if (push) { if (ok && act == ROLLER_SHORT_PUSH) klist_songs_wheel(0, 1); return rc; }
        if (!ok || !g_rol.step) return rc;
        if (klist_songs_wheel(g_rol.step, 0)) return rc;
        ok = stock_ok;                                     /* not the list's after all: this turn is what it was */
    }
    int send = CPL_ACT_STOCK;
    if (push) { if (act) send = roller_push_act(act == ROLLER_LONG_PUSH); }
    else if (g_rol.step) {
        send = cpl_button_dir_action(btn_cfg(), CPL_BTN_MFL_WHEEL, g_rol.step > 0);
        if (!act && send != CPL_ACT_KNOB_RIGHT && send != CPL_ACT_KNOB_LEFT) send = CPL_ACT_STOCK;   /* this flick is sent */
    }
    if (g_logs && g_rol_logged < 400) {
        char t[128]; unsigned n = put_str(t, 0, push ? "KEY roller push=" : "KEY roller turn="); n = put_int(t, n, raw);
        n = put_str(t, n, " proxy="); n = put_hex(t, n, (unsigned long)self);
        n = put_str(t, n, act == ROLLER_DOWN ? " down" : act == ROLLER_UP ? " up"
                        : act == ROLLER_SHORT_PUSH ? " short push" : act == ROLLER_LONG_PUSH ? " long push" : " -");
        if (send != CPL_ACT_STOCK) { n = put_str(t, n, " "); n = put_str(t, n, cpl_action_name(send)); }
        n = put_str(t, n, ours ? " (CarPlay's)" : ok ? " (BMW's too)" : " (BMW's)"); t[n] = 0; clog(t);
        ++g_rol_logged;
    }
    if (ok && send != CPL_ACT_STOCK) roller_send(push, send);
    return rc;
}
static int roller_hook_turn(void* self, void* msg) { return roller_hook(0, self, msg); }
static int roller_hook_push(void* self, void* msg) { return roller_hook(1, self, msg); }
static void roller_install(void* self) {
    for (int k = 0; k < 2; ++k) {
        if (g_rol_slot[k]) continue;
        if (!roller_on(k)) {
            clog(k ? "roller push hook disabled by config (stock)" : "roller turn hook disabled by config (stock)");
            continue;
        }
        unsigned long* vt = self ? (unsigned long*)dlsym(self, kRollerVtable[k]) : 0;
        unsigned long* slot = vt ? vt + PROP_HANDLER_SLOT : 0;             /* vtable symbol + 32 bytes */
        unsigned long h = slot ? *slot : 0;
        int ok = h >= HMI_LINK_ADDR + ROLLER_GETTER_BYTES && hmi_code_ptr(h) &&   /* its getter is before it */
                 roller_code_ok((const unsigned short*)h, k);
        if (ok) {
            key_quiet_find(&g_rol_q[k], h, k ? PTT_DEC_STD : PTT_DEC_2ARG, k ? "roller push" : "roller turn");
            g_rol_orig[k] = h; g_rol_slot[k] = slot;
            *slot = (unsigned long)(k ? &roller_hook_push : &roller_hook_turn);   /* one aligned store */
        }
        clog_val(k ? "roller push hook" : "roller turn hook", ok ? 1 : (int)h);
    }
    g_rol_logged = 0;
}
static void roller_restore() {
    for (int k = 0; k < 2; ++k) {
        if (!g_rol_slot[k]) continue;
        if (*g_rol_slot[k] == (unsigned long)(k ? &roller_hook_push : &roller_hook_turn)) *g_rol_slot[k] = g_rol_orig[k];
        g_rol_slot[k] = 0;
        key_quiet_reset(&g_rol_q[k]);
    }
    g_rol.down = 0;
}

