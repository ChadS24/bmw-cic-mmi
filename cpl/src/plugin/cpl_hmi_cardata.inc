/* cpl_hmi_cardata.inc: every value of HmiMain's CarData service, for the status page's /cardata.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- every value of HmiMain's CarData service, for the status page's /cardata ---- */
/* HmiMain makes what BMW's apps ask for as "CarData properties" (cds/CCarDataProperty.cpp): one object for each number
 * 1..94, made by a creator from a table that is filled once by the car's variant. The object follows its signals and
 * keeps its value as a JSON text ({"odometer":123456}). BMW's remoting server makes them through
 * CCarDataMainProvider (0x08dda1bc); here they are made as it makes them (0x08de4534: made, asked whether the car has
 * it, attached), with an environment of our own (CCdsEnvironment: the 20 proxies a property may take its signals
 * from), asked for their values in turn (a property's vtable entry at +0x18, as CCarDataProperty's "get" 0x08dde680
 * calls it), and their texts handed to libcicplay as they are. At the end of the session they are given back as
 * HmiMain gives them back (0x08de45e8: detached, deleted).
 * Only with CPLSET/cardata.on, only in the build whose code was read (fingerprints), only on the HMI thread, and only
 * if every one of the environment's proxies is there: a property's constructor takes its signal from its proxy
 * without asking whether there is one. Read in B1107-501-1123S: the table at 0x092efc80 (number - 1), the object that
 * stands for "the car has none of it" at 0x092efc2c, a property's text at +0x20 and a creator's name at +4 (each a
 * pointer to its characters, THmiString<char>). Nothing of the values is logged: they have the VIN, the position and
 * the last call.
 * Beside BMW's remoting server, where it runs: its CCarDataMainProvider is made on the remoting server's own ProcUnit
 * (CRemotingServer's constructor 0x08da9924 takes the ProcUnit of its thread, 0x08d5c930), and HmiMain keeps one set of
 * proxies for each thread (0x08d2c190 looks the proxy manager up by the calling thread). So its properties hang on that
 * thread's proxies and ours on the HMI thread's, the ones the rest of this file reads: neither sees the other's. What
 * both use is the creators' table, which is only read once it is filled; filling it has a flag and no lock in HmiMain,
 * so the one moment the two could meet is each one's very first property of a boot. */
enum { CDS_CODE_FILL, CDS_CODE_ENV, CDS_CODE_MAKE, CDS_CODE_DROP };   /* kCdsCode1123S's rows */
static const DarkCode kCdsCode1123S[] = {
    {0x08de4478UL, 0x50, 0xb5528b77u},    /* the creators' table is filled, once */
    {0x08e1ace8UL, 0x1ac, 0xc996b880u},   /* CCdsEnvironment's constructor */
    {0x08de4534UL, 0xa4, 0x93d030cfu},    /* a property by its number: made, asked whether the car has it, attached */
    {0x08de45e8UL, 0x3e, 0xf354e782u},    /* a property: detached and deleted */
};
enum { CDS_IDS = 94, CDS_ENV_PROXIES = 20, CDS_TEXT_AT = 0x20, CDS_NAME_AT = 4, CDS_ASK = 0x18, CDS_MAKE_PER_TICK = 8,
       CDS_ASK_PER_TICK = 2, CDS_TICK_MS = 2000, CDS_TEXT_MAX = 255 };
static const unsigned long kCdsTable1123S = 0x092efc7cUL, kCdsNone1123S = 0x092efc2cUL;
typedef char cds_numbers_fit[CDS_IDS < CP_CDS_MAX ? 1 : -1];
static int g_cds_ok = 0, g_cds_env_made = 0, g_cds_n = 0, g_cds_ask = 1;
static int g_cds_made = 0;                                 /* the numbers gone through in this session */
static int g_cds_said = 0;                                 /* the log has their count */
static unsigned long g_cds_env[32];                        /* CCdsEnvironment (0x54 bytes): made once and kept */
static char* g_cds_p[CDS_IDS + 1];                         /* the properties, by number; 0: none */
static unsigned g_cds_h[CDS_IDS + 1];                      /* what was handed on last, as its text's FNV */
static unsigned long g_cds_lo = 0, g_cds_hi = 0, g_cds_env_vptr = 0;
static long g_cds_at = 0;
static volatile int g_cds_end = 0;                         /* the session ended (cds_restore): give them back */
/* A vtable of HmiMain's: in its data, which follows its code. */
static int cds_is_vtable(unsigned long v) { return !(v & 3UL) && v >= g_cds_hi && v - g_cds_hi < 0x01000000UL; }
static void cds_drop() {
    for (int id = 1; id <= CDS_IDS; ++id) {
        if (!g_cds_p[id]) continue;
        ((void (*)(void*))kCdsCode1123S[CDS_CODE_DROP].at)(g_cds_p[id]);
        g_cds_p[id] = 0; g_cds_h[id] = 0;
        if (g_cp_car_text) g_cp_car_text(id, 0, 0);
    }
    if (g_cds_n) clog_val("CarData: properties given back", g_cds_n);
    g_cds_n = 0; g_cds_made = 0; g_cds_said = 0; g_cds_ask = 1; g_cds_at = 0;
}
static void cds_tick(long now) {
    if (!g_cds_ok && !g_cds_n && !g_cds_made) return;
    if (!g_cds_ok || g_cds_end || !(g_cp_busy && g_cp_busy())) { cds_drop(); g_cds_end = 0; return; }
    if (g_cds_at && now - g_cds_at < CDS_TICK_MS) return;
    g_cds_at = now ? now : 1;
    if (!g_cds_env_made) {
        ((void* (*)())kCdsCode1123S[CDS_CODE_FILL].at)();
        ((void (*)(void*))kCdsCode1123S[CDS_CODE_ENV].at)(g_cds_env);
        if (g_cds_env[0] != g_cds_env_vptr) { g_cds_ok = 0; clog("CarData: off, HmiMain's environment is not as it was read"); return; }
        for (int i = 1; i <= CDS_ENV_PROXIES; ++i)
            if (!g_cds_env[i]) { g_cds_ok = 0; clog_val("CarData: off, HmiMain has no proxy at place", i - 1); return; }
        g_cds_env_made = 1;
    }
    const unsigned long* table = (const unsigned long*)kCdsTable1123S;
    for (int k = 0; k < CDS_MAKE_PER_TICK && g_cds_made < CDS_IDS; ++k) {
        int id = ++g_cds_made;
        const unsigned long* cr = (const unsigned long*)table[id];
        if (!cr) continue;                                 /* this car's variant has none with this number */
        if (!cds_is_vtable(cr[0]) || !hud_code_in(((const unsigned long*)cr[0])[2], 4, g_cds_lo, g_cds_hi)) {
            clog_val("CarData: a creator is not as it was read, number", id); continue;
        }
        char* p = (char*)((void* (*)(int, void*))kCdsCode1123S[CDS_CODE_MAKE].at)(id, g_cds_env);
        if (!p || (unsigned long)p == kCdsNone1123S) continue;             /* the car has none of it */
        g_cds_p[id] = p; ++g_cds_n;
    }
    if (g_cds_made == CDS_IDS && !g_cds_said) { g_cds_said = 1; clog_val("CarData: properties followed", g_cds_n); }
    for (int k = 0; k < CDS_ASK_PER_TICK && g_cds_n; ++k) {                /* each one's value, in turn */
        int id = g_cds_ask;
        for (int tries = 0; tries < CDS_IDS && !g_cds_p[id]; ++tries) id = id % CDS_IDS + 1;
        g_cds_ask = id % CDS_IDS + 1;
        char* p = g_cds_p[id];
        if (!p || !cds_is_vtable(*(unsigned long*)p)) continue;
        unsigned long ask = (*(unsigned long**)p)[CDS_ASK / 4];
        if (hud_code_in(ask, 4, g_cds_lo, g_cds_hi)) ((void* (*)(void*))ask)(p);
    }
    for (int id = 1; g_cp_car_text && id <= CDS_IDS; ++id) {
        char* p = g_cds_p[id];
        const char* t = p ? *(const char* const*)(p + CDS_TEXT_AT) : 0;
        if (!t) continue;
        unsigned h = FNV1A_BASIS; int n = 0;
        for (; n < CDS_TEXT_MAX && t[n]; ++n) h = ((h ^ (unsigned char)t[n]) * FNV1A_PRIME) & 0xffffffffu;
        if (!n || h == g_cds_h[id]) continue;              /* no value yet, or the one handed on */
        g_cds_h[id] = h;
        const char* cr = (const char*)table[id];
        const char* name = cr ? *(const char* const*)(cr + CDS_NAME_AT) : 0;
        g_cp_car_text(id, name ? name : "", t);
    }
}
static void cds_install(void* self) {
    g_cds_ok = 0; g_cds_end = 0;
    if (!self || !g_cp_car_text || !file_exists(CPL_CARDATA_ON)) return;
    if (!g_iba_profile || !str_eq(g_iba_profile->name, "B1107-501-1123S (F30 Rev 76617)")) { clog("CarData: not read in this HmiMain"); return; }
    unsigned long lo = (unsigned long)dlsym(self, "_btext"), hi = (unsigned long)dlsym(self, "_fini");
    unsigned long* ev = (unsigned long*)dlsym(self, "_ZTV15CCdsEnvironment");
    int ok = ev && lo && hi > lo;
    for (unsigned i = 0; ok && i < IBA_N(kCdsCode1123S); ++i)
        ok = hud_code_in(kCdsCode1123S[i].at, kCdsCode1123S[i].bytes, lo, hi) &&
             dark_fnv((const unsigned char*)kCdsCode1123S[i].at, kCdsCode1123S[i].bytes) == kCdsCode1123S[i].fnv;
    if (ok) { g_cds_lo = lo; g_cds_hi = hi; g_cds_env_vptr = (unsigned long)(ev + VTABLE_HEAD_WORDS); }
    g_cds_ok = ok;
    clog_val("CarData ready", ok);
}
/* Session end (the poll thread): one more tick gives the properties back, on the HMI thread. */
static void cds_restore() { if (g_cds_n || g_cds_made) { g_cds_end = 1; hmi_post(JOB_VOICE); } }

