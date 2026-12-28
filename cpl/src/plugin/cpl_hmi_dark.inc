/* cpl_hmi_dark.inc: CarPlay dark with the car: the dipped beam and day / night signals, the saved choice, the
 * "Dark mode" page's line (the page itself: cpl_hmi_settings.inc).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- CarPlay dark with the car ("Dark mode" page) ---- */
/* dark_mode.h. The car reports every change of both signals to whoever asked to be told (MOST Notification). HmiMain's
 * vehicle proxy does that for CPxyVehicle::CDippedBeam (at +3564) while one of BMW's apps wants controls.headlights;
 * here both are asked the same way, and the place where a value comes in (vtable entry 8) is wrapped: the phone is told at
 * once. The values are also asked for, every 3 s, until a report has come unasked; then every 30 s, in case the
 * subscription is lost. HmiMain adds the day / night function (C31, at +12812) to its proxy only on some car codings,
 * BMW's map (another process) always listens to it: where HmiMain did not, it is added here by HmiMain's own call.
 * Only with a choice other than never, only in the build whose code was read (fingerprints), only on the HMI thread.
 * "Always" needs none of the car's signals: it works in every build. */
enum { DARK_CODE_PROXY, DARK_CODE_BEAM_ASK, DARK_CODE_BEAM_IN, DARK_CODE_VALID, DARK_CODE_NOTIFY, DARK_CODE_DAY_IN,
       DARK_CODE_ADD_FN, DARK_CODE_ADD_FN_ENTRY5, DARK_CODE_MAKE, DARK_CODE_ADDRESS, DARK_CODE_SEND, DARK_CODE_END };
static const DarkCode kDarkCode1123B[] = {
    {0x08cc6460UL, 0x3a, 0x983eb645u},    /* the vehicle proxy, 0 if there is none */
    {0x08cc794cUL, 0x78, 0x163c6e6cu},    /* CDippedBeam: ask for the value */
    {0x08cc79e4UL, 0xc2, 0xa56a334bu},    /*              a value comes in: u16 at +124, the beam at +128 */
    {0x08d19ea4UL, 0x12, 0xbfdf614bu},    /* a value is there: int at +100 */
    {0x08d1a228UL, 0x128, 0xed471da6u},   /* ask to be told of changes (vtable entry 15) */
    {0x08cced9cUL, 0x84, 0x00dfd11du},    /* CDayNight_ChangeOver: a value comes in, at +124 */
    {0x08d19d40UL, 0x16, 0x6c3f4727u},    /* add a function to a proxy, through its vtable entry 5: */
    {0x08d190d8UL, 0x56, 0x7cdc3760u},
    {0x08d1e904UL, 0x2a, 0x8bc69e75u},    /* message: make */
    {0x08d1a3a8UL, 0xc2, 0xa4112d55u},    /*          address, with its operation */
    {0x08d1a490UL, 0xa6, 0xe98ef3e2u},    /*          send */
    {0x0820cac0UL, 0x14, 0xed2848d2u},    /*          end */
};
/* The same code in 9283417A (B1107-501-1123L Build 32, E9x / E89): found by the fingerprints, the two signals' entries by
 * their vtables. Their places in the proxy (DARK_BEAM, DARK_DAY) are the same there, from its constructor. */
static const DarkCode kDarkCode1123L[] = {
    {0x08cc72e8UL, 0x3a, 0x983eb645u},
    {0x08cc87d4UL, 0x78, 0x163c6e6cu},
    {0x08cc886cUL, 0xc2, 0xa56a334bu},
    {0x08d1ae64UL, 0x12, 0xbfdf614bu},
    {0x08d1b1e8UL, 0x128, 0xed471da6u},
    {0x08ccfc24UL, 0x84, 0x00dfd11du},
    {0x08d1ad00UL, 0x16, 0x6c3f4727u},
    {0x08d1a098UL, 0x56, 0x7cdc3760u},
    {0x08d1f8c4UL, 0x2a, 0x8bc69e75u},
    {0x08d1b368UL, 0xc2, 0xa4112d55u},
    {0x08d1b450UL, 0xa6, 0xe98ef3e2u},
    {0x0820cbe0UL, 0x14, 0xed2848d2u},
};
/* The same code in B1107-501-1123S Build 46 (F30 HmiMain, read in Ghidra): all twelve with the same bytes, at 9283417A's
 * address + 0x408 (its profile's shift; entries 2, 4, 5 and 7 are also the vtables' entries 8, 15, 8 and 5 there). The
 * vehicle proxy's constructor (0x08cc5a28) makes CDippedBeam at +3564 and CDayNight_ChangeOver at +12812 there too. */
static const DarkCode kDarkCode1123S[] = {
    {0x08cc76f0UL, 0x3a, 0x983eb645u},
    {0x08cc8bdcUL, 0x78, 0x163c6e6cu},
    {0x08cc8c74UL, 0xc2, 0xa56a334bu},
    {0x08d1b26cUL, 0x12, 0xbfdf614bu},
    {0x08d1b5f0UL, 0x128, 0xed471da6u},
    {0x08cd002cUL, 0x84, 0x00dfd11du},
    {0x08d1b108UL, 0x16, 0x6c3f4727u},
    {0x08d1a4a0UL, 0x56, 0x7cdc3760u},
    {0x08d1fcccUL, 0x2a, 0x8bc69e75u},
    {0x08d1b770UL, 0xc2, 0xa4112d55u},
    {0x08d1b858UL, 0xa6, 0xe98ef3e2u},
    {0x0820cc80UL, 0x14, 0xed2848d2u},
};
enum { DARK_CODE_N = sizeof kDarkCode1123B / sizeof kDarkCode1123B[0] };
typedef char dark_code_same_size[sizeof kDarkCode1123L == sizeof kDarkCode1123B ? 1 : -1];
typedef char dark_code_same_size_s[sizeof kDarkCode1123S == sizeof kDarkCode1123B ? 1 : -1];
struct DarkBuild { const char* profile; const DarkCode* code; };
static const DarkBuild kDarkBuilds[] = {
    {"B1107-501-1123B (F10 1107)", kDarkCode1123B},
    {"9283417A (E9x)", kDarkCode1123L},
    {"B1107-501-1123S (F30 Rev 76617)", kDarkCode1123S},
};
static const DarkCode* g_dc = kDarkCode1123B;              /* this HmiMain's (dark_install) */
enum { DARK_BEAM = 3564, DARK_DAY = 12812, DARK_DAY_FN = 0xc31, DARK_READ_MS = 1000, DARK_ASK_MS = 3000, DARK_ASK_RARE_MS = 30000,
       DARK_ANSWER_MS = 1500, DARK_DAY_WAIT_MS = 6000 };
typedef int (*DarkIn)(void*, void*);
struct DarkSignal {
    int at, value_at;                                      /* in the proxy; the value in the signal */
    const char* name;
    unsigned long vptr;
    unsigned long* slot; DarkIn orig;                      /* orig is kept after restore */
    int raw, last, pushed, refused;                        /* raw: -1 no value, -2 not read yet; last: the last usable one */
    long ask;
    char* told;                                            /* the object we asked to be told of */
};
static DarkSignal g_dark_s[2] = {{DARK_BEAM, 128, "dark mode: dipped beam (0 off, -1 no value yet)", 0, 0, 0, -2, -1, 0, 0, 0, 0},
                                 {DARK_DAY, 124, "dark mode: day / night (1 day, 2 night, -1 no value yet)", 0, 0, 0, -2, -1, 0, 0, 0, 0}};
static int g_dark_ok = 0, g_dark_why = -1, g_dark = -1, g_dark_mode = DARK_NEVER;
static int g_dark_told = 0;                                /* this session began with a look the phone can change */
static int g_dark_day_gone = 0;                            /* no day / night from this car: the beam has to do */
static unsigned long g_dark_vptr = 0;
static long g_dark_read = 0, g_dark_since = 0;
static void dark_log(int why) {
    static const char* const t[] = {"dark mode: reading the car's signals", "dark mode: no vehicle proxy", "dark mode: vehicle proxy not connected",
                                    "dark mode: dipped beam not recognised"};
    if (why == g_dark_why) return;
    g_dark_why = why; clog(t[why]);
}
/* The "Dark mode" page (CPPlugin.xml 30..36): radio buttons 391..394 on raBoolModels 562..565 with texts 395..398, and
 * the line 399. Its event 407 opens it. */
enum { DARK_M_TEXT = 395, DARK_M_LINE = 399, DARK_T_FIRST = 562, DARK_EV_PAGE = 407 };
static const char* const kDarkText[DARK_MODES] = {CPL_MSG_DARK_NEVER, CPL_MSG_DARK_LIGHTS, CPL_MSG_DARK_NIGHT, CPL_MSG_DARK_ALWAYS};
/* The line on the page: what the car says now, or that the choice has to wait. */
static void dark_line() {
    if (!g_dark_told) { ui(g_app, DARK_M_LINE, g_dark_mode == DARK_NEVER ? "" : CPL_MSG_DARK_NEXT); return; }
    int b = dark_by_beam(g_dark_s[0].last), d = dark_by_day(g_dark_s[1].last);
    char t[96]; unsigned n = put_str(t, 0, CPL_MSG_DARK_BEAM);
    n = put_str(t, n, b < 0 ? CPL_MSG_DARK_UNKNOWN : b ? CPL_MSG_DARK_ON : CPL_MSG_DARK_OFF);
    n = put_str(t, n, CPL_MSG_DARK_DAY);
    n = put_str(t, n, d < 0 ? CPL_MSG_DARK_UNKNOWN : d ? CPL_MSG_DARK_IS_NIGHT : CPL_MSG_DARK_IS_DAY);
    t[n] = 0; ui(g_app, DARK_M_LINE, t);
}
static void dark_decide() {
    int v = dark_want(g_dark_mode, g_dark_s[0].last, g_dark_s[1].last, g_dark_day_gone);
    if (v < 0 || v == g_dark) return;
    g_dark = v; cicplay_night(v); clog_val("dark mode: CarPlay dark", v);
}
static void dark_take(int k, char* sig) {
    DarkSignal& s = g_dark_s[k];
    int raw = ((int (*)(void*))g_dc[DARK_CODE_VALID].at)(sig) ? *(int*)(sig + s.value_at) : -1;
    if (raw == s.raw) return;
    s.raw = raw; clog_val(s.name, raw);
    if ((k ? dark_by_day(raw) : dark_by_beam(raw)) < 0) return;    /* says nothing: the last one stays */
    s.last = raw;
    dark_line(); dark_decide();
}
static int dark_in(int k, void* self, void* msg) {
    DarkSignal& s = g_dark_s[k];
    int op = *((const unsigned char*)msg + MSG_OP_AT), rc = s.orig(self, msg);
    if (!g_dark_ok) return rc;
    if (op != MSG_OP_STATUS) { if (!s.refused) { s.refused = 1; clog(s.name); clog_val("  the car answered with operation", op); } return rc; }
    long now = mono_ms();
    if (!s.pushed && s.told && s.ask && now - s.ask > DARK_ANSWER_MS) {
        s.pushed = 1; clog(s.name); clog("  the car reports changes by itself");
    }
    dark_take(k, (char*)self);
    return rc;
}
static int dark_in_beam(void* self, void* msg) { return dark_in(0, self, msg); }
static int dark_in_day(void* self, void* msg) { return dark_in(1, self, msg); }
static void dark_ask(int k, char* sig) {
    if (!k) { ((int (*)(void*, unsigned))g_dc[DARK_CODE_BEAM_ASK].at)(sig, 0); return; }
    unsigned long m[16] = {0};                             /* as CDippedBeam's, without its parameter: C31 has none */
    ((void (*)(void*, int))g_dc[DARK_CODE_MAKE].at)(m, -1);
    if (((int (*)(void*, void*, int))g_dc[DARK_CODE_ADDRESS].at)(sig, m, 1)) ((int (*)(void*, void*))g_dc[DARK_CODE_SEND].at)(sig, m);
    ((void (*)(void*))g_dc[DARK_CODE_END].at)(m);
}
/* 1 if the signal is there and is looked after. */
static int dark_signal(int k, char* p, long now) {
    DarkSignal& s = g_dark_s[k];
    char* sig = p + s.at;
    if (*(unsigned long*)sig != s.vptr) { s.told = 0; return 0; }
    if (k && !*(char**)(sig + 20)) {
        ((void (*)(void*, void*, unsigned))g_dc[DARK_CODE_ADD_FN].at)(sig, p, DARK_DAY_FN);
        clog_val("dark mode: day / night added to HmiMain's vehicle proxy", *(char**)(sig + 20) == p);
    }
    if (*(char**)(sig + 20) != p) { s.told = 0; return 0; }
    if (s.told != sig) { s.told = sig; s.pushed = 0; ((int (*)(void*))g_dc[DARK_CODE_NOTIFY].at)(sig); }
    dark_take(k, sig);
    if (!s.ask || now - s.ask >= (s.pushed || s.refused ? DARK_ASK_RARE_MS : DARK_ASK_MS)) {
        s.ask = now ? now : 1;
        dark_ask(k, sig);
    }
    return 1;
}
static void dark_tick(long now) {
    if (!g_dark_ok || (g_dark_read && now - g_dark_read < DARK_READ_MS)) return;
    g_dark_read = now ? now : 1;
    char* p = (char*)((void* (*)(int))g_dc[DARK_CODE_PROXY].at)(0);
    int why = !p || *(unsigned long*)p != g_dark_vptr ? 1 : *(int*)(p + PROXY_STATE_AT) != PROXY_CONNECTED || !*(void**)(p + PROXY_LINK_AT) ? 2 : 0;
    if (why) { g_dark_s[0].told = g_dark_s[1].told = 0; g_dark_since = 0; dark_log(why); return; }
    dark_log(dark_signal(0, p, now) ? 0 : 3);
    dark_signal(1, p, now);
    if (!g_dark_since) g_dark_since = g_dark_read;
    if (!g_dark_day_gone && g_dark_s[1].last < 0 && now - g_dark_since >= DARK_DAY_WAIT_MS) {
        g_dark_day_gone = 1; clog("dark mode: the car does not say day or night: at night = with the lights on");
        dark_decide();
    }
}
/* The saved choice (CPL_DARK_TXT; none or unreadable: never). */
static int dark_file() {
    char t[16]; int f = open(CPL_DARK_TXT, O_RDONLY), n = f < 0 ? 0 : read(f, t, sizeof t);
    if (f >= 0) close(f);
    return dark_mode_of(t, n < 0 ? 0 : n);
}
/* Written beside the old one first: a power cut leaves one or the other. */
static int dark_save(int mode) {
    const char* w = dark_word(mode); int n = 0, ok;
    while (w[n]) ++n;
    int f = open(CPL_DARK_TXT ".new", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (f < 0) return 0;
    ok = write(f, w, n) == n; fsync(f); close(f);
    return ok && rename(CPL_DARK_TXT ".new", CPL_DARK_TXT) == 0;
}
/* The choice as it is saved now. Without a session, and in one that began with never (the phone was not offered a dark
 * look), it counts from the next Connect (dark_install reads it then). */
static void dark_set(int mode) {
    int changed = mode != g_dark_mode;
    g_dark_mode = mode;
    if (changed && g_dark_told) dark_decide();
}
static void dark_install(void* self) {
    g_dark_why = -1; g_dark_ok = 0; g_dark_read = g_dark_since = 0; g_dark = -1; g_dark_day_gone = 0;
    for (int k = 0; k < 2; ++k) {
        DarkSignal& s = g_dark_s[k];
        s.raw = -2; s.last = -1; s.pushed = s.refused = 0; s.ask = 0; s.told = 0;
    }
    g_dark_mode = dark_file();
    g_dark_told = g_dark_mode != DARK_NEVER;
    if (!g_dark_told) { clog("dark mode: never"); return; }
    clog_val("dark mode: chosen (1 with the lights, 2 at night, 3 always)", g_dark_mode);
    dark_decide();                                         /* always: at once, without the car */
    const DarkBuild* db = 0;
    for (unsigned i = 0; self && g_iba_profile && i < IBA_N(kDarkBuilds); ++i)
        if (str_eq(kDarkBuilds[i].profile, g_iba_profile->name)) db = &kDarkBuilds[i];
    if (!db) { clog("dark mode: the car's signals not read in this HmiMain"); return; }
    g_dc = db->code;
    unsigned long* vt = (unsigned long*)dlsym(self, "_ZTV11CPxyVehicle");
    unsigned long* st[2] = {(unsigned long*)dlsym(self, "_ZTVN11CPxyVehicle11CDippedBeamE"),
                            (unsigned long*)dlsym(self, "_ZTVN11CPxyVehicle20CDayNight_ChangeOverE")};
    static const int in[2] = {DARK_CODE_BEAM_IN, DARK_CODE_DAY_IN};                       /* g_dc: where each one's value comes in */
    static const DarkIn hook[2] = {&dark_in_beam, &dark_in_day};
    int ok = vt && st[0] && st[1];
    for (int k = 0; ok && k < 2; ++k)
        ok = (g_dark_s[k].slot || st[k][PROP_HANDLER_SLOT] == g_dc[in[k]].at) && st[k][PROP_SLOT_NOTIFY] == g_dc[DARK_CODE_NOTIFY].at && st[k][5] == g_dc[DARK_CODE_ADD_FN_ENTRY5].at;
    for (unsigned i = 0; ok && i < (unsigned)DARK_CODE_N; ++i)
        ok = dark_fnv((const unsigned char*)g_dc[i].at, g_dc[i].bytes) == g_dc[i].fnv;
    if (ok) {
        g_dark_vptr = (unsigned long)(vt + VTABLE_HEAD_WORDS);
        for (int k = 0; k < 2; ++k) {
            DarkSignal& s = g_dark_s[k];
            s.vptr = (unsigned long)(st[k] + VTABLE_HEAD_WORDS);
            if (!s.slot) { s.orig = (DarkIn)st[k][PROP_HANDLER_SLOT]; s.slot = st[k] + PROP_HANDLER_SLOT; *s.slot = (unsigned long)hook[k]; }
        }
    }
    g_dark_ok = ok;
    clog_val("dark mode ready", ok);
}
static void dark_restore() {
    static const DarkIn hook[2] = {&dark_in_beam, &dark_in_day};
    g_dark_ok = 0; g_dark_told = 0;
    for (int k = 0; k < 2; ++k) {
        DarkSignal& s = g_dark_s[k];
        if (s.slot && *s.slot == (unsigned long)hook[k]) *s.slot = (unsigned long)s.orig;
        s.slot = 0;
    }
}

