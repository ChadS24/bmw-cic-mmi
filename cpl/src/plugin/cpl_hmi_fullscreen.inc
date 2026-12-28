/* cpl_hmi_fullscreen.inc: popups.on: page 410 full screen (TERMINALUI_FULLSCREEN); the TerminalUI hardkeys' hook;
 * the TUI video guard (the builds in kTuiVideoBuilds).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- popups.on: page 410 full screen, the TUI's side panels hidden ---- */
/* popups.on: while page 410 is shown it asks HmiMain for TERMINALUI_FULLSCREEN, the stock TUI's whole-screen mode, so
 * the desktop puts no level column and title beside it. CPeerL6ToolTUIBackground is CPeerL6ToolBackground plus four
 * CGfxBitmap members, the stock TUI's side panels: one method lays them out, one frees and one loads them, one passes
 * the peer's alpha on to them, one paints them in full screen. HmiMain calls these through the class's second base,
 * at +0x24, whose part of the vtable group (from word 61) holds thunks that move `this` back and jump to the method,
 * so both parts are hooked; the hooks log their first calls and call the methods themselves, never a thunk: a thunk
 * finds its method through r12, which must hold HmiMain's GOT, and here holds ours. With popups.on the base class's load runs (pictures not
 * loaded); in full screen its paint does too, and the four pictures are set to alpha 0 (again after each alpha call).
 * In full screen HmiMain hands MENU to the page too, so it does what buttons.txt says.
 * B1103 has the class with one virtual less before all of these: every entry is one word lower (fs_lookup). B1009 and
 * older do not have it, so nothing is hooked: on 1019C and 0947B the page's background paints with the base class's
 * method anyway (0920E's was not looked at). */
enum { FS_PAGE = 410, TUI_PROP_FULLSCREEN = 13, FS_SIZE_SLOT = 25, FS_BMP_ALPHA = 9, FS_TOP2 = 61, FS_PICTURES = 4 };
enum { FS_LAYOUT, FS_FREE, FS_LOAD, FS_ALPHA, FS_PAINT, FS_SLOTS };
/* [0] the primary part, [1] the second base's; from the vtable symbol (offset-to-top and typeinfo first) */
static const int kFsSlot[2][FS_SLOTS] = {{26, 27, 28, 31, 42}, {117, 118, 119, 101, 72}};
static const int kFsSame[2][FS_SLOTS][2] = {{{23, 29}, {23, 29}, {23, 29}, {30, 32}, {41, 44}},
                                            {{116, 120}, {116, 120}, {116, 120}, {100, 102}, {71, 73}}};   /* the base's too */
static const char* const kFsName[FS_SLOTS] = {"layout", "free", "load", "alpha", "paint"};
struct FsState { int on; int looked; unsigned long* vt; long top2; unsigned long orig[2][FS_SLOTS];
                 unsigned long base[FS_SLOTS]; int calls[FS_SLOTS]; unsigned long bmp_vptr; void* hidden; int pic_logs; };
static FsState g_fs;
typedef void (*ParcelFromBool)(void*, bool);
typedef void (*ParcelDtor)(void*);
typedef void (*SetPropertyFn)(void*, unsigned, unsigned, const void*);
typedef void (*PeerFn)(void*, void*, void*, void*);
typedef int (*PeerSizeFn)(void*);
typedef void (*BmpAlphaFn)(void*, unsigned);
static ParcelFromBool g_fs_parcel;
static ParcelDtor g_fs_parcel_dtor;
static SetPropertyFn g_fs_set;
static int fs_hooked() { return g_fs.vt != 0; }
static void fs_pic_log(const char* what, void* self, int v) {
    if (g_fs.pic_logs >= 12) return;
    g_fs.pic_logs++;
    char t[120]; unsigned n = put_str(t, 0, "TUI background pictures: "); n = put_str(t, n, what);
    n = put_str(t, n, " self="); n = put_hex(t, n, (unsigned long)self); n = put_str(t, n, " ");
    n = put_int(t, n, v); t[n] = 0; clog(t);
}
/* The four pictures are the last four CGfxBitmap members, evenly spaced, inside the object's size (slot 25). */
static int fs_pictures(void* self, unsigned char** out) {
    if (!g_fs.bmp_vptr || !fs_hooked() || !self) return 0;
    int size = ((PeerSizeFn)g_fs.vt[FS_SIZE_SLOT])(self);
    if (size < 0x400 || size > 0x4000) { fs_pic_log("object size refused", self, size); return 0; }
    const unsigned long* w = (const unsigned long*)self;
    int at[FS_PICTURES], n = 0;
    for (int i = 0; i < size / 4; ++i) {
        if (w[i] != g_fs.bmp_vptr) continue;
        if (n == FS_PICTURES) { at[0] = at[1]; at[1] = at[2]; at[2] = at[3]; n = FS_PICTURES - 1; }
        at[n++] = i * 4;
    }
    int stride = n == FS_PICTURES ? at[1] - at[0] : 0;
    if (n != FS_PICTURES || stride <= 0 || at[2] - at[1] != stride || at[3] - at[2] != stride || at[3] + stride > size) {
        fs_pic_log("four pictures not found, members", self, n);
        return 0;
    }
    for (int i = 0; i < FS_PICTURES; ++i) out[i] = (unsigned char*)self + at[i];
    return 1;
}
static void fs_pictures_alpha(void* self, unsigned alpha) {
    unsigned char* pic[FS_PICTURES];
    if (!fs_pictures(self, pic)) return;
    for (int i = 0; i < FS_PICTURES; ++i) ((BmpAlphaFn)((*(unsigned long**)pic[i])[FS_BMP_ALPHA]))(pic[i], alpha);
    fs_pic_log("alpha set to", self, (int)alpha);
}
static void fs_hide(void* self) {
    if (!g_fs.on || self == g_fs.hidden) return;
    fs_pictures_alpha(self, 0);
    g_fs.hidden = self;
}
static void* fs_self(int part, void* obj) { return part ? (unsigned char*)obj + g_fs.top2 : obj; }
static void fs_call(int i, int part, void* obj, void* a, void* b, void* c, int use_base) {
    if (g_fs.calls[i] < 8) {
        g_fs.calls[i]++;
        char t[128]; unsigned n = put_str(t, 0, "TUI background "); n = put_str(t, n, kFsName[i]);
        n = put_str(t, n, part ? " via +0x24: self=" : ": self="); n = put_hex(t, n, (unsigned long)fs_self(part, obj));
        if (i == FS_PAINT && b) { n = put_str(t, n, " pass="); n = put_int(t, n, ((const unsigned char*)b)[9]); }
        if (i == FS_ALPHA) { n = put_str(t, n, " alpha="); n = put_int(t, n, (int)(unsigned long)a); }
        n = put_str(t, n, use_base ? " -> base class" : " -> own"); n = put_str(t, n, g_fs.on ? " (full screen)" : "");
        t[n] = 0; clog(t);
    }
    ((PeerFn)(use_base ? g_fs.base[i] : g_fs.orig[0][i]))(fs_self(part, obj), a, b, c);
}
/* Free always runs the class's own: CGfxBitmap's release only resets the handle, so pictures never loaded are fine. */
static void fs_hook(int i, int part, void* obj, void* a, void* b, void* c) {
    void* self = fs_self(part, obj);
    switch (i) {
    case FS_LAYOUT: fs_call(i, part, obj, a, b, c, 0); fs_hide(self); break;
    case FS_LOAD: fs_call(i, part, obj, a, b, c, file_exists(CPL_POPUPS_ON)); break;
    case FS_ALPHA:
        fs_call(i, part, obj, a, b, c, 0);
        if (g_fs.on && self == g_fs.hidden) fs_pictures_alpha(self, 0);   /* the call has just given them the peer's */
        break;
    case FS_PAINT: fs_hide(self); fs_call(i, part, obj, a, b, c, g_fs.on); break;
    default: fs_call(i, part, obj, a, b, c, 0);
    }
}
#define FS_HOOK(name, i, part) static void name(void* o, void* a, void* b, void* c) { fs_hook(i, part, o, a, b, c); }
FS_HOOK(fs_layout0, FS_LAYOUT, 0) FS_HOOK(fs_free0, FS_FREE, 0) FS_HOOK(fs_load0, FS_LOAD, 0)
FS_HOOK(fs_alpha0, FS_ALPHA, 0) FS_HOOK(fs_paint0, FS_PAINT, 0)
FS_HOOK(fs_layout1, FS_LAYOUT, 1) FS_HOOK(fs_free1, FS_FREE, 1) FS_HOOK(fs_load1, FS_LOAD, 1)
FS_HOOK(fs_alpha1, FS_ALPHA, 1) FS_HOOK(fs_paint1, FS_PAINT, 1)
#undef FS_HOOK
static const unsigned long kFsHook[2][FS_SLOTS] = {
    {(unsigned long)&fs_layout0, (unsigned long)&fs_free0, (unsigned long)&fs_load0, (unsigned long)&fs_alpha0,
     (unsigned long)&fs_paint0},
    {(unsigned long)&fs_layout1, (unsigned long)&fs_free1, (unsigned long)&fs_load1, (unsigned long)&fs_alpha1,
     (unsigned long)&fs_paint1}
};
/* The GOT a method sets up in its prologue: mova @(d,pc),r0; mov.l @(d,pc),r12; add r0,r12. */
static unsigned long fs_got(unsigned long fn) {
    const unsigned short* h = (const unsigned short*)fn;
    for (int k = 0; k + 2 < 16; ++k) {
        if ((h[k] >> 8) != 0xc7 || (h[k + 1] >> 8) != 0xdc || h[k + 2] != 0x3c0c) continue;
        unsigned long a0 = fn + 2 * k, a1 = a0 + 2;
        unsigned long r0 = (a0 & ~3UL) + 4 + (h[k] & 0xff) * 4;
        return r0 + *(const unsigned long*)((a1 & ~3UL) + 4 + (h[k + 1] & 0xff) * 4);
    }
    return 0;
}
/* Where a thunk of the second base goes: add #top,r4; mov.l @(d,pc),r3; add r12,r3; jmp @r3. */
static unsigned long fs_thunk_target(unsigned long t, long top, unsigned long got) {
    const unsigned short* h = (const unsigned short*)t;
    if (h[0] != (0x7400 | (top & 0xff)) || (h[1] >> 8) != 0xd3 || h[2] != 0x33cc || h[3] != 0x432b) return 0;
    unsigned long a = t + 2;
    return got + *(const unsigned long*)((a & ~3UL) + 4 + (h[1] & 0xff) * 4);
}
/* Called at bind, before page 410 is first shown in this session. */
static void fs_lookup() {
    g_fs.looked = 1;
    void* self = dlopen(0, RTLD_NOW);
    if (!self) return;
    g_fs_parcel = (ParcelFromBool)dlsym(self, "_ZN3bmw6ParcelC1Eb");
    g_fs_parcel_dtor = (ParcelDtor)dlsym(self, "_ZN3bmw6ParcelD1Ev");
    g_fs_set = (SetPropertyFn)dlsym(self, "_ZN3bmw9PluginApp11setPropertyEjjRKNS_6ParcelE");
    if (!g_fs_parcel || !g_fs_parcel_dtor || !g_fs_set) clog("popups.on: Parcel(bool), ~Parcel or setProperty not found");
    unsigned long* tui = (unsigned long*)dlsym(self, "_ZTV24CPeerL6ToolTUIBackground");
    unsigned long* base = (unsigned long*)dlsym(self, "_ZTV21CPeerL6ToolBackground");
    unsigned long* bmp = (unsigned long*)dlsym(self, "_ZTV10CGfxBitmap");
    if (!tui) { clog("popups.on: no TUI background class in this HmiMain (B1009 and older): no side panels to hide"); return; }
    if (bmp && hmi_code_ptr(bmp[VTABLE_HEAD_WORDS + FS_BMP_ALPHA])) g_fs.bmp_vptr = (unsigned long)(bmp + VTABLE_HEAD_WORDS);   /* objects point 8 in */
    else clog("popups.on: CGfxBitmap's vtable not found: pictures not made transparent");
    int ok = base != 0;
    /* B1103: the second base's offset-to-top is at 60, not 61. Both tables are then read from a word earlier, which
       puts each entry used here at its usual index; the checks below hold for either. */
    if (ok && (long)tui[FS_TOP2 - 1] < 0 && (long)tui[FS_TOP2 - 1] >= -128) { --tui; --base; }
    long top2 = ok ? (long)tui[FS_TOP2] : 0;
    ok = ok && top2 == (long)base[FS_TOP2] && top2 >= -128 && top2 < 0;
    for (int part = 0; ok && part < 2; ++part)
        for (int i = 0; ok && i < FS_SLOTS; ++i) {
            int k = kFsSlot[part][i], s0 = kFsSame[part][i][0], s1 = kFsSame[part][i][1];
            ok = tui[s0] == base[s0] && tui[s1] == base[s1] && tui[k] != base[k] && hmi_code_ptr(tui[k]) &&
                 hmi_code_ptr(base[k]);
        }
    unsigned long got = ok ? fs_got(tui[kFsSlot[0][FS_PAINT]]) : 0;
    ok = ok && got && got == fs_got(base[kFsSlot[0][FS_PAINT]]);
    for (int i = 0; ok && i < FS_SLOTS; ++i)   /* the hooks call the primary part's methods in place of these thunks */
        ok = fs_thunk_target(tui[kFsSlot[1][i]], top2, got) == tui[kFsSlot[0][i]];
    if (!ok) { clog("popups.on: the TUI background's vtable is not as expected: side panels stay"); return; }
    g_fs.top2 = top2;
    for (int part = 0; part < 2; ++part)
        for (int i = 0; i < FS_SLOTS; ++i) {
            g_fs.orig[part][i] = tui[kFsSlot[part][i]];
            if (!part) g_fs.base[i] = base[kFsSlot[0][i]];
        }
    for (int part = 0; part < 2; ++part)
        for (int i = 0; i < FS_SLOTS; ++i) tui[kFsSlot[part][i]] = kFsHook[part][i];   /* one aligned store each */
    g_fs.vt = tui;
    char t[112]; unsigned n = put_str(t, 0, "popups.on: TUI background hooked, vtable="); n = put_hex(t, n, (unsigned long)tui);
    n = put_str(t, n, " paint="); n = put_hex(t, n, g_fs.orig[0][FS_PAINT]); n = put_str(t, n, " paint via +0x24=");
    n = put_hex(t, n, g_fs.orig[1][FS_PAINT]); t[n] = 0; clog(t);
}
static void fs_unhook() {
    if (!fs_hooked()) return;
    for (int part = 0; part < 2; ++part)
        for (int i = 0; i < FS_SLOTS; ++i)
            if (g_fs.vt[kFsSlot[part][i]] == kFsHook[part][i]) g_fs.vt[kFsSlot[part][i]] = g_fs.orig[part][i];
    g_fs.vt = 0;
}
static void fs_request(int on) {
    if (!g_fs.looked) fs_lookup();
    if (!g_app || !g_fs_parcel || !g_fs_parcel_dtor || !g_fs_set) return;
    if (on) g_fs.on = 1;
    unsigned long parcel[16];   /* bmw::Parcel is 20 bytes */
    g_fs_parcel(parcel, on != 0);
    g_fs_set(g_app, FS_PAGE, TUI_PROP_FULLSCREEN, parcel);
    g_fs_parcel_dtor(parcel);
    g_fs.on = on;
    if (!on && g_fs.hidden) { fs_pictures_alpha(g_fs.hidden, ALPHA_OPAQUE); g_fs.hidden = 0; }
    clog_val("popups.on: TERMINALUI_FULLSCREEN asked for, value", on);
}
static void fs_off() { if (g_fs.on) fs_request(0); }
/* Only with a session: without one page 410 is the plugin's own page and needs its frame (and MENU alone would leave). */
static void fs_visible(int vis) {
    if (vis == 1 && !g_fs.on && g_cp_polling && file_exists(CPL_POPUPS_ON)) fs_request(1);
    else if (vis == 0 && g_fs.on) fs_request(0);
}
/* Opening page 410 when it already shows sends no visibility event, so fs_visible() would not run: so it is with
 * Auto-open when the CIC woke up on the CarPlay page. The page then kept its frame over the picture (its title bar
 * and side panel). */
static void fs_page_open() {
    if (g_page410_vis != 1 || g_fs.on) return;
    clog("popups.on: page 410 already shows as the picture comes on");
    fs_visible(1);
}
/* ---- TerminalUI hardkeys: the hook (tui_key_hook), install, restore ---- */
enum { TUI_KEY_HANDLER_WORD = 5 };   /* handleKeyCode: _ZTV23CTerminalUIInputHandler word 5 (+0x14) */
static int tui_key_hook(void* self, unsigned key, int pressed, int is_long, int* steps) {
    unsigned k = key & TUI_KEY_MASK;
    int btn = cpl_button_from_tui_key(k);
    if (btn < 0) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
    TuiKeySlot& sl = g_tui_slots[btn];
    const char* bname = cpl_button_name(btn);
    if (!pressed) {
        if (!sl.swallowed) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
        int held = sl.held_btn_p1;
        int do_cic_home = sl.cic_home_armed;
        sl.swallowed = 0; sl.held_btn_p1 = 0; sl.cic_home_armed = 0;
        if (held) {
            int ap_btn = held - 1;
            int rc = g_cp_input ? g_cp_input(CICPLAY_IN_BUTTON, ap_btn, 0) : -1;
            clog_btn_action(bname, cpl_action_name(btn_cfg()->action[btn]), "up", rc);
        }
        if (do_cic_home) {
            char why[48]; unsigned n = put_str(why, 0, bname); n = put_str(why, n, " -> CIC Home"); why[n] = 0;
            tui_go_cic_home(why);
        }
        return 1;
    }
    if (sl.swallowed) return 1;                            /* ignore long-press repeats while held */
    int act = cpl_button_effective_tui(btn_cfg(), btn, g_tk.appmgr_ok);
    /* Stock RADIO while CarPlay is shown: leave first, then the stock handler (radio screen and source) as before. */
    if (act == CPL_ACT_STOCK && btn == CPL_BTN_RADIO && !is_long && g_live_disp && !g_cam && g_live_user && g_cp_polling)
        radio_leave();
    if (act == CPL_ACT_STOCK) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
    if (!(g_live_disp && !g_cam)) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
    if (act == CPL_ACT_CIC_HOME) {
        sl.swallowed = 1;
        sl.cic_home_armed = 1;
        clog_btn_action(bname, "cic_home", "down (on release)", 0);
        return 1;
    }
    if (!g_cp_input) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
    if (act == CPL_ACT_SIRI && !voice_lib()) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
    if (act == CPL_ACT_CALL || act == CPL_ACT_CALL_ONLY) {
        int cs = tel_call_state();
        if (cs == CPL_CALL_ACTIVE) {
            sl.swallowed = 1;
            int rc = g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_CALL_END, 1);
            if (rc == 0) sl.held_btn_p1 = AP_BUTTON_CALL_END + 1;
            clog_btn_action(bname, "call_end", "down", rc);
            return 1;
        }
        if (cs == CPL_CALL_RINGING) {
            sl.swallowed = 1;
            int rc = g_cp_input(CICPLAY_IN_BUTTON, AP_BUTTON_CALL_ACCEPT, 1);
            if (rc == 0) sl.held_btn_p1 = AP_BUTTON_CALL_ACCEPT + 1;
            clog_btn_action(bname, "call_accept", "down", rc);
            return 1;
        }
        if (act == CPL_ACT_CALL_ONLY) return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
        sl.swallowed = 1;
        int rc = g_cp_input(CICPLAY_IN_REQUEST_UI, CPL_UI_PHONE, 0);
        clog_btn_action(bname, "phone", "", rc);
        return 1;
    }
    if (act == CPL_ACT_KNOB_RIGHT || act == CPL_ACT_KNOB_LEFT) {          /* one step a press */
        sl.swallowed = 1;
        int rc = g_cp_input(CICPLAY_IN_KNOB, act == CPL_ACT_KNOB_RIGHT ? 1 : -1, 0);
        clog_btn_action(bname, cpl_action_name(act), "", rc);
        return 1;
    }
    int ui_id = btn_action_ui(act);
    if (ui_id >= 0) {
        sl.swallowed = 1;
        int rc = g_cp_input(CICPLAY_IN_REQUEST_UI, ui_id, 0);
        clog_btn_action(bname, cpl_action_name(act), "", rc);
        return 1;
    }
    int hid = btn_action_hid(act);
    if (hid >= 0) {
        sl.swallowed = 1;
        int rc = g_cp_input(CICPLAY_IN_BUTTON, hid, 1);
        if (rc == 0) {
            sl.held_btn_p1 = hid + 1;
            if (hid == AP_BUTTON_SIRI) voice_ptt_kick();
        }
        clog_btn_action(bname, cpl_action_name(act), "down", rc);
        return 1;
    }
    return ((TuiKeyFn)g_tk.orig)(self, key, pressed, is_long, steps);
}
static void tui_key_install(void* self) {
    char t[192]; unsigned n;
    /* Always resolve CHmiApplicationManager::getInstance() (used by cic_home buttons and OEM exit icon). */
    unsigned long get_inst = 0, appmgr_vptr = 0;
    int appmgr_ok = 0;
    void* ctrl_ev = self ? dlsym(self, kMainMenuCtrlEv) : 0;
    unsigned long* appvt = self ? (unsigned long*)dlsym(self, kAppMgrVtable) : 0;
    unsigned long ce = (unsigned long)ctrl_ev;
    if (hmi_code_ptr(ce) && appvt && !((unsigned long)appvt & 3UL)) {
        int arc = tui_key_scan_appmgr_at((const unsigned char*)ce, TUI_APPMGR_SCAN_BYTES, ce, &get_inst, 4 * iba_lay()->appmgr_get);
        if (arc == TUI_SCAN_OK && hmi_code_ptr(get_inst)) {
            typedef void* (*GetAppMgr)();
            void* mgr = ((GetAppMgr)get_inst)();
            appmgr_vptr = (unsigned long)(appvt + VTABLE_HEAD_WORDS);
            unsigned long set_fn = mgr && *(unsigned long*)mgr == appmgr_vptr ? appvt[VTABLE_HEAD_WORDS + iba_lay()->appmgr_set] : 0;
            if (hmi_code_ptr(set_fn)) appmgr_ok = 1;
            else {
                n = put_str(t, 0, "[cpl.tui_key.no_appmgr] CIC Home disabled: mgr=");
                n = put_hex(t, n, (unsigned long)mgr); n = put_str(t, n, " vptr=");
                n = put_hex(t, n, mgr ? *(unsigned long*)mgr : 0); n = put_str(t, n, " want=");
                n = put_hex(t, n, appmgr_vptr); n = put_str(t, n, " set="); n = put_hex(t, n, set_fn);
                t[n] = 0; clog(t);
            }
        } else {
            n = put_str(t, 0, "[cpl.tui_key.no_appmgr] CIC Home disabled: scan rc=");
            n = put_int(t, n, arc); n = put_str(t, n, " ce="); n = put_hex(t, n, ce); t[n] = 0; clog(t);
        }
    } else {
        n = put_str(t, 0, "[cpl.tui_key.no_appmgr] CIC Home disabled: ce=");
        n = put_hex(t, n, ce); n = put_str(t, n, " appvt="); n = put_hex(t, n, (unsigned long)appvt);
        t[n] = 0; clog(t);
    }
    g_tk.get_appmgr = get_inst; g_tk.appmgr_vptr = appmgr_vptr; g_tk.appmgr_ok = appmgr_ok;

    if (g_tk.slot) return;
    if (!cpl_button_any_tui(btn_cfg())) {
        clog("tui key hook disabled by config (all TUI hardkeys stock)");
        return;
    }
    unsigned long* vt = self ? (unsigned long*)dlsym(self, kTuiKeyVtable) : 0;
    unsigned long* slot = vt ? vt + TUI_KEY_HANDLER_WORD : 0;   /* _ZTV23CTerminalUIInputHandler + 0x14 */
    unsigned long h = slot ? *slot : 0;
    if (!hmi_code_ptr(h)) {
        n = put_str(t, 0, "[cpl.tui_key.no_vtable] tui key hook disabled: vt="); n = put_hex(t, n, (unsigned long)vt);
        n = put_str(t, n, " slot="); n = put_hex(t, n, h); t[n] = 0; clog(t);
        return;
    }
    int hrc = tui_key_check_handler((const unsigned char*)h, TUI_HANDLER_SCAN_BYTES);
    if (hrc != TUI_SCAN_OK) {
        n = put_str(t, 0, "[cpl.tui_key.bad_handler] tui key hook disabled: handler="); n = put_hex(t, n, h);
        n = put_str(t, n, " rc="); n = put_int(t, n, hrc); t[n] = 0; clog(t);
        return;
    }
    /* field by field: avoid 20-byte struct copy sfunc (__movstr) on SH4 */
    g_tk.orig = h;
    g_tk.slot = slot; *slot = (unsigned long)&tui_key_hook;   /* one aligned store */
    n = put_str(t, 0, "tui key hook installed: orig="); n = put_hex(t, n, h);
    n = put_str(t, n, " appmgr_ok="); n = put_int(t, n, appmgr_ok);
    n = put_str(t, n, " appmgr_get="); n = put_hex(t, n, get_inst); t[n] = 0; clog(t);
}
static void tui_key_restore() {
    if (g_tk.slot) {
        if (*g_tk.slot == (unsigned long)&tui_key_hook) *g_tk.slot = g_tk.orig;
        g_tk.slot = 0;
    }
    tui_keys_release("session end");
}
/* ---- TUI video guard: page 410's request for TUI video dropped while our route is held ---- */
/* TUI video guard (B1009): showing page 410 makes CTerminalUIState::onTUIContainerVisible
 * (0x08ced57c) call CTerminalUIService::requestVideoChannel (0x08917ac8), which asks
 * CHmiVideoService::requestVideoConnection (0x08900b38) for source 9; that tears down the
 * active 8->1 route (removeActiveVideoConnection 0x08900e08: StopVideo + RemoveVideoConnection)
 * and causes the root's 2 s capture-disable timer to log "VP1: vcap disabled" and freeze video.
 * While our route is held the request is dropped; otherwise it goes to the real function (not
 * the thunk, which adds the caller's r12 = our GOT). Vtable word _ZTV18CTerminalUIService + 0x68. */
struct TuiVideoBuild { const char* profile; unsigned long vtable, word, thunk, thunk_lit, fn, fn_sig; };
static const TuiVideoBuild kTuiVideoBuilds[] = {
    {"B1009-500-1019C (US E9x, Build 91)", 0x08f1caacUL, 26, 0x08917ab8UL, 0xff9968e0UL, 0x08917ac8UL, 0x2f962f86UL},
    {"B1107-501-1121A (E60 LCI)", 0x091e2908UL, 34, 0x089dc118UL, 0xff77ccdcUL, 0x089dc128UL, 0x2f962f86UL},
    {"9283417A (E9x)", 0x091e3a74UL, 34, 0x089dceb8UL, 0xff77c910UL, 0x089dcec8UL, 0x2f962f86UL},
    {"B1107-501-1123S (F30 Rev 76617)", 0x091e4250UL, 34, 0x089dd2c0UL, 0xff77c53cUL, 0x089dd2d0UL, 0x2f962f86UL},
    {"B1203-490-1135A (9278067A, China)", 0x091f4560UL, 34, 0x089e73c0UL, 0xff775bb0UL, 0x089e73d0UL, 0x2f962f86UL},
    {"B1203-490-1143A (E89 China)", 0x091f5ea4UL, 34, 0x089e7d94UL, 0xff774c40UL, 0x089e7da4UL, 0x2f962f86UL},
    {"B1107-501-1123C (F-series Japan)", 0x091e2fe8UL, 34, 0x089dc7fcUL, 0xff77cce0UL, 0x089dc80cUL, 0x2f962f86UL},
    {"B1203-490-1215A (F-series China)", 0x091f7750UL, 34, 0x089e82a8UL, 0xff7735d8UL, 0x089e82b8UL, 0x2f962f86UL},
    {"L5 B1107-501-1121A (Rolls-Royce)", 0x091e0634UL, 34, 0x089db9d8UL, 0xff77e8e0UL, 0x089db9e8UL, 0x2f962f86UL},
    {"L5 B1203-490-1207A (Rolls-Royce China)", 0x091f48b8UL, 34, 0x089e7af0UL, 0xff775ff8UL, 0x089e7b00UL, 0x2f962f86UL},
    {"B1103-500-1048A (E9x LCI, C16A)", 0x091a3ea4UL, 34, 0x089c78d0UL, 0xff7ab860UL, 0x089c78e0UL, 0x2f962f86UL},
    {"B1009-500-1023BJ (Build 106)", 0x08f1c694UL, 26, 0x08917b14UL, 0xff996d5cUL, 0x08917b24UL, 0x2f962f86UL},
    {"B1009-500-1023C (Build 107)", 0x08f1b9c4UL, 26, 0x08917904UL, 0xff99789cUL, 0x08917914UL, 0x2f962f86UL},
    {"B1103-500-1049A (Build 44)", 0x091a3f64UL, 34, 0x089c799cUL, 0xff7ab86cUL, 0x089c79acUL, 0x2f962f86UL},
    {"B1009-500-1023AJ (Build 100)", 0x08f1c6b4UL, 26, 0x08917b14UL, 0xff996d3cUL, 0x08917b24UL, 0x2f962f86UL},
    {"B1009-500-1023B (Build 103)", 0x08f1b9c4UL, 26, 0x08917904UL, 0xff99789cUL, 0x08917914UL, 0x2f962f86UL},
    {"B1107-501-1123B (F10 1107)", 0x091e1928UL, 34, 0x089dc13cUL, 0xff77dce0UL, 0x089dc14cUL, 0x2f962f86UL},
    {"B1107-501-1123I (Build 23)", 0x091e31ccUL, 34, 0x089dc9e8UL, 0xff77cce8UL, 0x089dc9f8UL, 0x2f962f86UL},
    {"B1107-501-1123Q (Build 41)", 0x091e4230UL, 34, 0x089dd2c0UL, 0xff77c55cUL, 0x089dd2d0UL, 0x2f962f86UL},
    {"B1107-501-1123O (Build 38)", 0x091e3e60UL, 34, 0x089dcfa4UL, 0xff77c610UL, 0x089dcfb4UL, 0x2f962f86UL},
};
static const TuiVideoBuild* g_tuiv_b = 0;
static unsigned long* g_tuiv_slot = 0;
/* Without the 8 -> 1 connection: from 0x80 granted (or the picture shown before it) until the close has hidden the picture. */
static int tuiv_hold() {
    return (g_iba.result[CPL_OP_AUDIO] == 1 || g_iba.sent[CPL_OP_SHOW]) && !(g_iba.stopping && (!g_iba.sent[CPL_OP_SHOW] || g_iba.sent[CPL_OP_HIDE]));
}
typedef void (*TuiRequestFn)(void*, void*);
static void tuiv_hook(void* view, void* user) {
    if (tuiv_hold()) {
        if (g_logs) {
            char t[128]; unsigned n = put_str(t, 0, "TUI video: request from user ");
            n = put_hex(t, n, (unsigned long)user); n = put_str(t, n, " (state+32 = ");
            n = put_int(t, n, (int)*(const unsigned long*)((const char*)user - 0xa0 + 32));
            n = put_str(t, n, ") dropped: CarPlay holds sink 1"); t[n] = 0; clog(t);
        }
        return;
    }
    clog("TUI video: request passed on (no CarPlay route)");
    ((TuiRequestFn)g_tuiv_b->fn)((char*)view - 20, user);
}
static void tuiv_install(void* self) {
    if (g_tuiv_slot) return;
    const TuiVideoBuild* b = 0;
    for (unsigned i = 0; i < sizeof kTuiVideoBuilds / sizeof kTuiVideoBuilds[0]; ++i)
        if (g_iba_profile && str_eq(kTuiVideoBuilds[i].profile, g_iba_profile->name)) b = &kTuiVideoBuilds[i];
    if (!b) { clog("TUI video guard: no addresses for this HmiMain"); return; }
    unsigned long* vt = self ? (unsigned long*)dlsym(self, "_ZTV18CTerminalUIService") : 0;
    unsigned long* slot = vt ? vt + b->word : 0;
    int ok = (unsigned long)vt == b->vtable && *slot == b->thunk &&
             *(const unsigned long*)(b->thunk + 12) == b->thunk_lit && *(const unsigned long*)b->fn == b->fn_sig;
    if (ok) { g_tuiv_b = b; g_tuiv_slot = slot; *slot = (unsigned long)&tuiv_hook; }   /* one aligned store */
    clog_val("TUI video guard installed", ok ? 1 : slot ? (int)*slot : 0);
}
static int tuiv_installed() { return g_tuiv_slot != 0; }
static void tuiv_restore() {
    if (g_tuiv_slot && *g_tuiv_slot == (unsigned long)&tuiv_hook) *g_tuiv_slot = g_tuiv_b->thunk;
    g_tuiv_slot = 0;
}
