/* cpl_hmi_clamp.inc: Clamp R: the session ends with the car's accessory power; and every hook of a session, put in
 * at Connect and given back at its end (keys_install, keys_restore).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- Clamp R: the session ends with the car's accessory power, as BMW's own Bluetooth phones do (cpl_clamp.h) ----
 * HmiMain's CPxyVehicle::CClampStatus handler (vtable slot 8) is hooked for the plugin's life, sessions or not. HmiMain's
 * handler runs first; a status it took (message type 0x0c, the property valid) gives Clamp R, the int after the property's
 * first field (layout prop_data + 4: +0x80, +0x1b8 on B0909-500-0920E; the same handler on every build).
 * Clamp R off starts the delay (offdelay.txt, read at each Connect): the phone is paused if it plays (Pause, not the
 * toggle, and only when its Now Playing says playing), and Clamp R on within it plays what was paused and keeps the
 * session. At its end the session ends as Disconnect does (the access point and Bluetooth go with it). With no delay it
 * ends at once. In a call nothing happens until the call is over; then the delay starts. The delay is counted on the
 * auto-open thread, each pass (about a second). Clamp R on again after such an end connects once more, through Auto-open
 * and only while it is on; so does Clamp R on after an off with no session (a new drive: the CIC woken with the ignition
 * off, or the last session ended by Disconnect or by itself), and either counts Auto-open's starts without picture anew.
 * While Clamp R is known off no automatic start is made (ao_trigger), and libcicplay calls no phone back (recall_send). */
static const char kClampVtable[] = "_ZTVN11CPxyVehicle12CClampStatusE";
static unsigned long* g_clamp_slot = 0;
static unsigned long g_clamp_orig = 0;
static CplClamp g_clamp;                         /* under g_auto_mtx */
static volatile int g_clamp_again = 0;           /* Clamp R came on after a session it ended: connect once more */
static volatile long g_clamp_again_ms = 0;
static volatile long g_clamp_delay_ms = CPL_OFF_DELAY_DEFAULT_S * 1000L;
static int g_clamp_raw = -1;                     /* the last value seen, for the log */
static int g_clamp_said = 0;                     /* the hook could not go in: said, not tried again */
/* The phone's Now Playing (libcicplay's iAP2 reader); the host test sets its own. */
#ifndef CPL_HMI_HOST_TEST
static int (*g_clamp_np_fn)(struct cpl_now_playing*) = &cpl_meta_get_now_playing;
#else
static int (*g_clamp_np_fn)(struct cpl_now_playing*) = 0;
#endif
static struct cpl_now_playing g_clamp_np;        /* the reader's copy: zero before its first use, kept between calls (under g_auto_mtx) */
static int clamp_busy() { return g_cp_busy && g_cp_busy(); }
/* libcicplay calls a wireless phone that left AirPlay back over Bluetooth by itself. what: CPL_RECALL_HOLD from Clamp R
 * off until the session ends (the Combox lets every phone go then: a driver walking away is not called back in the delay),
 * CPL_RECALL_ALLOW at Clamp R on within the delay, CPL_RECALL_NOW for Connect pressed while the phone is away. */
static void recall_send(int what, const char* why) {
    if (!g_cp_input || !clamp_busy()) return;
    int rc = g_cp_input(CICPLAY_IN_RECALL, what, 0);
    char b[200]; unsigned n = put_str(b, 0, "[cpl.recall] "); n = put_str(b, n, why);
    n = put_str(b, n, ": recall "); n = put_int(b, n, what); n = put_str(b, n, ", rc (-1: libcicplay did not take it)"); b[n] = 0;
    clog_val(b, rc);
}
/* Clamp R known off (cpl_clamp_off): no automatic start. */
static int clamp_off_now() {
    if (!g_auto_ready) return 0;
    pthread_mutex_lock(g_auto_mtx); int off = cpl_clamp_off(&g_clamp); pthread_mutex_unlock(g_auto_mtx);
    return off;
}
/* Under g_auto_mtx when ready: refreshes g_clamp_np.
 * allow_unknown 0: 1 only when Now Playing is valid and CPL_PLAY_PLAYING (Clamp R, 0x12).
 * allow_unknown 1: 1 unless Now Playing is valid and not CPL_PLAY_PLAYING (knob 0x08). */
static int pause_playing_locked(int allow_unknown) {
    if (!g_clamp_np_fn) return allow_unknown;
    g_clamp_np_fn(&g_clamp_np);                  /* -1 (the writer holds it now): the last copy stands */
    if (!g_clamp_np.valid) return allow_unknown;
    return g_clamp_np.state == CPL_PLAY_PLAYING;
}
/* offdelay.txt: at each Connect and Disconnect, and when the hook goes in. */
static void clamp_delay_load() {
    char b[16]; int n = 0;
    int fd = open(CPL_OFF_DELAY_TXT, O_RDONLY, 0);
    if (fd >= 0) { n = read(fd, b, sizeof b - 1); close(fd); }
    b[n > 0 ? n : 0] = 0;
    int s = cpl_clamp_delay_s(fd >= 0 && n > 0 ? b : 0, CPL_OFF_DELAY_DEFAULT_S, CPL_OFF_DELAY_MAX_S);
    if (g_clamp_delay_ms != s * 1000L) clog_val("Clamp R: disconnect delay (s)", s);
    g_clamp_delay_ms = s * 1000L;
}
static void clamp_end(const char* why) {
    g_bye = 1; g_usb_again = 0; g_clamp_again = 0; pause_clear();
    if (clamp_busy() && g_cp_input) g_cp_input(CICPLAY_IN_BYEBYE, 0, 0);
    clog(why);
}
static void clamp_act(int act) {
    if (act == CPL_CLAMP_END) clamp_end("[cpl.clamp.off] Clamp R off: CarPlay disconnected");
    else if (act == CPL_CLAMP_HOLD) {
        recall_send(CPL_RECALL_HOLD, "Clamp R off in a call");
        clog("[cpl.clamp.off_call] Clamp R off in a call: the disconnect delay starts when the call ends");
    } else if (act == CPL_CLAMP_WAIT) {
        recall_send(CPL_RECALL_HOLD, "Clamp R off");
        int held = pause_hold(PAUSE_CLAMP, 0);
        clog_val(held ? "[cpl.clamp.wait] Clamp R off: phone paused, CarPlay disconnects in (s)"
                      : "[cpl.clamp.wait] Clamp R off: CarPlay disconnects in (s)", (int)(g_clamp_delay_ms / 1000L));
    } else if (act == CPL_CLAMP_RESUME) {
        recall_send(CPL_RECALL_ALLOW, "Clamp R on in time");
        int resumed = pause_release(PAUSE_CLAMP, tel_call_state() == CPL_CALL_IDLE);
        clog(resumed ? "[cpl.clamp.back] Clamp R on within the delay or the call: CarPlay stays, the phone plays again"
                     : "[cpl.clamp.back] Clamp R on within the delay or the call: CarPlay stays");
    } else if (act == CPL_CLAMP_AGAIN || act == CPL_CLAMP_DRIVE) {
        /* A new drive: Auto-open starts afresh, a pause for starts without picture in the last one included. */
        if (g_ao_fails) clog_val("[cpl.clamp.fails_reset] Clamp R on: automatic starts without picture counted anew; were", g_ao_fails);
        g_ao_fails = 0;
        g_clamp_again_ms = mono_ms(); g_clamp_again = 1;
        clog(act == CPL_CLAMP_AGAIN ? "[cpl.clamp.on] Clamp R on after its disconnect: CarPlay connects again (Auto-open)"
                                    : "[cpl.clamp.drive] Clamp R on with no session: CarPlay connects (Auto-open)");
    }
}
enum { CLAMP_VALUE_AT = 4 };   /* Clamp R: the int after the property's first field (above) */
static int clamp_hook(void* self, void* msg) {
    int rc = ((MsgHandler)g_clamp_orig)(self, msg);
    if (rc != 1 || !self || !msg || *((const unsigned char*)msg + MSG_OP_AT) != MSG_OP_STATUS || !g_auto_ready) return rc;
    const unsigned char* p = (const unsigned char*)self;
    const IbaLayout* l = iba_lay();
    if (*(const int*)(p + l->prop_valid) == 0) return rc;
    int value = *(const int*)(p + l->prop_data + CLAMP_VALUE_AT);
    if (value != g_clamp_raw) { g_clamp_raw = value; clog_val("[cpl.clamp] Clamp R (1 on, 0 off, other: not valid)", value); }
    int busy = clamp_busy();
    int call = busy && tel_call_state() != CPL_CALL_IDLE;
    long now = mono_ms();
    pthread_mutex_lock(g_auto_mtx);
    int act = cpl_clamp_seen(&g_clamp, value, busy, call, now, g_clamp_delay_ms);
    pthread_mutex_unlock(g_auto_mtx);
    clamp_act(act);
    return rc;
}
/* Auto-open thread, each pass: the delay's end, and the end of a call that held it over. */
static void clamp_tick() {
    if (!g_auto_ready) return;
    int busy = clamp_busy();
    int call = busy && tel_call_state() != CPL_CALL_IDLE;
    long now = mono_ms();
    pthread_mutex_lock(g_auto_mtx);
    int act = cpl_clamp_tick(&g_clamp, busy, call, now, g_clamp_delay_ms);
    pthread_mutex_unlock(g_auto_mtx);
    if (!busy) pause_clear();
    clamp_act(act);
}
/* Connect or Disconnect: what Clamp R did before is the user's now. */
static void clamp_user() {
    g_clamp_again = 0; pause_clear();
    clamp_delay_load();
    if (!g_auto_ready) return;
    pthread_mutex_lock(g_auto_mtx); cpl_clamp_user(&g_clamp); pthread_mutex_unlock(g_auto_mtx);
}
static void clamp_install(void* self) {
    if (g_clamp_slot || g_clamp_said || !self || !iba_profile_select()) return;   /* the proxy does not change: once */
    unsigned long* vt = (unsigned long*)dlsym(self, kClampVtable);
    unsigned long* slot = vt ? vt + PROP_HANDLER_SLOT : 0;           /* vtable symbol + 32 bytes */
    unsigned long h = slot ? *slot : 0;
    if (!h || !hmi_code_ptr(h)) {                    /* no such proxy, or not HmiMain's handler there */
        g_clamp_said = 1;
        char t[128]; unsigned n = put_str(t, 0, "[cpl.clamp.no_hook] Clamp R not followed: vtable ");
        n = put_hex(t, n, (unsigned long)vt); n = put_str(t, n, " entry "); n = put_hex(t, n, h); t[n] = 0; clog(t);
        return;
    }
    clamp_delay_load();
    g_clamp_orig = h; g_clamp_slot = slot; *slot = (unsigned long)&clamp_hook;   /* one aligned store */
    clog("Clamp R followed (CPxyVehicle::CClampStatus)");
}
static void clamp_restore() {
    if (g_clamp_slot && *g_clamp_slot == (unsigned long)&clamp_hook) *g_clamp_slot = g_clamp_orig;
    g_clamp_slot = 0;
}
/* ---- every hook of a session: in at Connect (keys_install), back at its end (keys_restore) ---- */
static void keys_install() {
    buttons_load();
    void* self = dlopen(0, RTLD_NOW);
    tui_key_install(self);                                 /* needs no HmiMain profile; resolves appmgr first */
    ptt_install(self);                                     /* needs no HmiMain profile */
    tel_install(self);                                     /* needs no HmiMain profile */
    if (!iba_profile_select()) { clog("keys: HmiMain not supported, no skip-key hook"); return; }
    if (!g_keys_xlat) {                                    /* this HmiMain build, once */
        for (int k = 0; k < 2; ++k) { g_kh[k].orig = iba_a(g_kh[k].orig); g_kh[k].getter = iba_a(g_kh[k].getter); }
        g_keys_xlat = 1;
    }
    for (int k = 0; k < 2; ++k) {
        KeyHook& h = g_kh[k];
        if (h.slot) continue;
        if (!cpl_button_pair_on(btn_cfg(), k == 0 ? CPL_BTN_MFL_SKIP : CPL_BTN_PANEL_SKIP)) {
            clog(k ? "keys panel hook disabled by config (stock)" : "keys mfl hook disabled by config (stock)");
            continue;
        }
        unsigned long* vt = self ? (unsigned long*)dlsym(self, h.vtable) : 0;
        unsigned long* slot = vt ? vt + PROP_HANDLER_SLOT : 0;             /* vtable symbol + 32 bytes */
        const unsigned long* g = (const unsigned long*)h.getter;
        unsigned long cur = slot ? *slot : 0;
        /* HmiMain's handler, ours (left in place by a hook that went in front of ours and then gave the entry back:
           g_kh_next stays), or another plugin's hook (an aligned code address outside HmiMain's text, i.e. in a shared
           library; HmiMain calls it anyway). Any other value: no hook. */
        int mine = cur == (unsigned long)h.hook;
        int other = cur && !mine && cur != h.orig && !(cur & 1UL) && !hmi_code_ptr(cur);   /* not HmiMain code */
        int ok = slot && (cur == h.orig || mine || other) &&
                 g[0] == kKeyGetterSig[0] && g[1] == kKeyGetterSig[1] && g[2] == kKeyGetterSig[2];
        if (ok) {
            key_quiet_find(&g_kq[k], h.orig, PTT_DEC_STD, k ? "keys panel" : "keys mfl");   /* before the hook can run */
            if (!mine) g_kh_next[k] = other ? cur : 0;
            g_kh_in_next[k] = 0;
            h.slot = slot;
            if (!mine) *slot = (unsigned long)h.hook;   /* one aligned store */
        }
        clog_val(k ? "keys panel hook" : "keys mfl hook", ok ? 1 : slot ? (int)cur : 0);
        if (ok && g_kh_next[k]) clog_val(k ? "keys panel: in front of another plugin's hook" : "keys mfl: in front of another plugin's hook", (int)g_kh_next[k]);
    }
    roller_install(self);
    dark_install(self);
    hud_install(self);
    car_install(self);
    obc_install(self);
    klist_install(self);
    cds_install(self);
    tuiv_install(self);
    gps_install(self);
}
/* Only gives an entry back if it still holds our hook: what was there before (another plugin's hook, or HmiMain's). */
static void keys_restore() {
    for (int k = 0; k < 2; ++k) {
        KeyHook& h = g_kh[k];
        if (!h.slot) continue;
        if (*h.slot == (unsigned long)h.hook) *h.slot = g_kh_next[k] ? g_kh_next[k] : h.orig;
        h.slot = 0;
        key_quiet_reset(&g_kq[k]);
    }
    if (g_key_held && g_cp_input) { g_cp_input(CICPLAY_IN_BUTTON, g_key_held - 1, 0); }
    g_key_held = 0;
    for (int k = 0; k < 2; ++k)
        if (g_key_btn[k].swallowed || g_key_btn[k].held_btn_p1) mfl_btn_release_held(&g_key_btn[k], "skip key", "session end");
    roller_restore();
    dark_restore();
    hud_restore();
    cds_restore();
    ptt_restore();
    tel_restore();
    tui_key_restore();
    tuiv_restore();
    gps_restore();
}

