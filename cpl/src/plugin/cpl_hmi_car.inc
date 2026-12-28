/* cpl_hmi_car.inc: the car for the status page: fuel and its reserve, trunk, convertible top, doors, windows, tyres,
 * battery, parking brake, engine.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- the car for the status page (net/cp_carstatus.h): fuel, trunk, convertible top, and HmiMain's CarData signals ---- */
/* Only read, every 2 s on the HMI thread, and only in the build whose code was read (fingerprints, vtables); range,
 * mileage, location and language come by BMW's request models (CPPlugin.cpp) in every build. HmiMain follows the fuel
 * signal itself while vehicle.tankrange is asked for; to be told of the top and the trunk is asked for here, once.
 * The fuel level is in litres (HmiMain's own sensors.fuel.tanklevel). */
enum { CAR_CODE_VEHICLE, CAR_CODE_CLUSTER, CAR_CODE_VALID, CAR_CODE_NOTIFY, CAR_CODE_CODING, CAR_CODE_CODING_SET };
static const DarkCode kCarCode1123L[] = {
    {0x08cc72e8UL, 0x3a, 0x983eb645u},    /* the vehicle proxy, 0 if there is none */
    {0x08be0bd8UL, 0x3a, 0xf3ddadc0u},    /* the instrument cluster's */
    {0x08d1ae64UL, 0x12, 0xbfdf614bu},    /* a value is there */
    {0x08d1b1e8UL, 0x128, 0xed471da6u},   /* ask to be told of changes (vtable entry 15) */
    {0x0890cc60UL, 0x3a, 0x66495af3u},    /* the car's coding */
    {0x08914f6cUL, 0x1e, 0x8edd023bu},    /*                  is this set? */
};
/* The same code in B1107-501-1123S Build 46 (F30 HmiMain, read in Ghidra): the same bytes at their own addresses. The
 * fingerprints of entries 1 and 5 are not theirs alone (every proxy's getter has entry 1's bytes; entry 5 is the first of
 * three forwarders with the same bytes), so they were read there: 0x08be0fe0 asks for FBlock 0xE0, and 0x08915214 is the
 * one CCdsPropertyConvertibleTop (vtable entry at 0x09235a24) asks with 0x717. The signals are at the same places in
 * their proxies (constructors 0x08be07c0 and 0x08cc5a28) and keep their values at the same places (0x08be4638,
 * 0x08cd3478, 0x08ccc9f8). */
static const DarkCode kCarCode1123S[] = {
    {0x08cc76f0UL, 0x3a, 0x983eb645u},
    {0x08be0fe0UL, 0x3a, 0xf3ddadc0u},
    {0x08d1b26cUL, 0x12, 0xbfdf614bu},
    {0x08d1b5f0UL, 0x128, 0xed471da6u},
    {0x0890cf08UL, 0x3a, 0x66495af3u},
    {0x08915214UL, 0x1e, 0x8edd023bu},
};
enum { CAR_CODE_N = sizeof kCarCode1123L / sizeof kCarCode1123L[0] };
typedef char car_code_same_size[sizeof kCarCode1123S == sizeof kCarCode1123L ? 1 : -1];
struct CarBuild { const char* profile; const DarkCode* code; };
static const CarBuild kCarBuilds[] = {
    {"9283417A (E9x)", kCarCode1123L},
    {"B1107-501-1123S (F30 Rev 76617)", kCarCode1123S},
};
static const DarkCode* g_cc = kCarCode1123L;               /* this HmiMain's (car_install) */
enum { CAR_COD_CONVERTIBLE = 0x717, CAR_READ_MS = 2000, CAR_TOP_OPEN_RAW = 2 /* the top fully open (car_take) */ };
struct CarSignal { int cluster, at, value_at, bytes; const char *vtable, *name; unsigned long vptr; int raw; char* told; };
static CarSignal g_car_s[3] = {
    {1, 4320, 132, 1, "_ZTVN18CPxyKombiInterface16CRangeTankStatusE", "car: fuel level", 0, -1, 0},
    {0, 16092, 140, 4, "_ZTVN11CPxyVehicle23CVehicleDoorSwitchStateE", "car: trunk", 0, -1, 0},
    {0, 8764, 124, 4, "_ZTVN11CPxyVehicle31CPositionFoldingtopCabrioStatusE", "car: convertible top", 0, -1, 0}};
static unsigned long g_car_vptr[2] = {0, 0};
static int g_car_ok = 0, g_car_top = -1;
/* More of the car for the status page, from the signals HmiMain's CarData properties read (CCdsProperty*, what BMW's
 * apps get as sensors.doors, controls.windowDriverFront, ...). For each property its signal, the signal's place in the
 * vehicle proxy and the field were read in B1107-501-1123S: the place from the property's constructor, the field from the
 * function that makes its JSON text (vtable entry 10): sensors.doors 0x08e1c5ec, controls.window* 0x08e1e914, 0x08e1eb28,
 * 0x08e1ea34, 0x08e1ec48, sensors.tirePressureWarning 0x08e1e3d0, sensors.battery 0x08e1b9ac, driving.parkingBrake
 * 0x08e1d520, engine.status 0x08e1cd5c. Only in that build: in 9283417A the places were not read.
 * mode: 0 the field as it is; 1 its byte halved, as HmiMain makes a window's position; 2 the tyres, for which HmiMain
 * reports no warning with 160 and a warning with any other number. ask: the first field of a signal that nothing else
 * here asks to be told of (the doors' signal is the trunk's). What the numbers mean has yet to be read in a car, but the
 * tyres': they go to the page as they are. */
struct CarMore { int at, value_at, bytes, mode, ask, what; const char *vtable, *name; unsigned long vptr; int raw; char* told; };
enum { CAR_TYRES_FINE = 160, CAR_NO_RAW = 0x7fffffff };
static CarMore g_car_m[] = {
    {16092, 124, 4, 0, 0, CP_CAR_DOOR_DRIVER, "_ZTVN11CPxyVehicle23CVehicleDoorSwitchStateE", "car: door, driver", 0, CAR_NO_RAW, 0},
    {16092, 128, 4, 0, 0, CP_CAR_DOOR_PASSENGER, "_ZTVN11CPxyVehicle23CVehicleDoorSwitchStateE", "car: door, passenger", 0, CAR_NO_RAW, 0},
    {19072, 124, 1, 1, 1, CP_CAR_WIN_DF_POS, "_ZTVN11CPxyVehicle19CWindowRegulatorDRDE", "car: window front driver, position", 0, CAR_NO_RAW, 0},
    {19072, 128, 4, 0, 0, CP_CAR_WIN_DF, "_ZTVN11CPxyVehicle19CWindowRegulatorDRDE", "car: window front driver, status", 0, CAR_NO_RAW, 0},
    {18940, 124, 1, 1, 1, CP_CAR_WIN_PF_POS, "_ZTVN11CPxyVehicle19CWindowRegulatorPSDE", "car: window front passenger, position", 0, CAR_NO_RAW, 0},
    {18940, 128, 4, 0, 0, CP_CAR_WIN_PF, "_ZTVN11CPxyVehicle19CWindowRegulatorPSDE", "car: window front passenger, status", 0, CAR_NO_RAW, 0},
    {20236, 124, 4, 0, 1, CP_CAR_WIN_DR, "_ZTVN11CPxyVehicle20CWindowRegulatorDRDRE", "car: window rear driver, status", 0, CAR_NO_RAW, 0},
    {20108, 124, 4, 0, 1, CP_CAR_WIN_PR, "_ZTVN11CPxyVehicle20CWindowRegulatorPSDRE", "car: window rear passenger, status", 0, CAR_NO_RAW, 0},
    {9644, 136, 4, 2, 1, CP_CAR_TYRES, "_ZTVN11CPxyVehicle12CTyresStatusE", "car: tyres (0 fine, 1 a warning)", 0, CAR_NO_RAW, 0},
    {18428, 124, 1, 0, 1, CP_CAR_BATTERY, "_ZTVN11CPxyVehicle8CBatteryE", "car: battery", 0, CAR_NO_RAW, 0},
    {5824, 124, 4, 0, 1, CP_CAR_PARKING_BRAKE, "_ZTVN11CPxyVehicle14CParkingBrake2E", "car: parking brake", 0, CAR_NO_RAW, 0},
    {4084, 124, 4, 0, 1, CP_CAR_ENGINE, "_ZTVN11CPxyVehicle13CEngineStatusE", "car: engine status", 0, CAR_NO_RAW, 0},
};
static int g_car_more = 0;                                 /* this many of them are read */
static long g_car_read = 0;
static int g_car_x[2] = {-1, -1}, g_car_x_logged = 0;      /* two bytes beside the fuel level, meaning not known */
/* The fuel signal's "reserve", as HmiMain's sensors.fuel has it ({"fuel":{"range":%hu,"reserve":%d,"tanklevel":%hu}},
 * made by 0x08e2135c in B1107-501-1123S): CRangeTankStatus +136, four bytes (0x08be4500), beside the tank level's
 * byte at +132 (0x08be44b0) and the range's two at +140 (0x08be4550). Read in that build only. 0 and 1 go on as they
 * are, the phone's range warning (iAP2 vehicle status) among their users; another number is not known. */
static int g_car_reserve = 0x7fffffff;
static void car_take(int k, int raw) {
    if (raw == g_car_s[k].raw) return;
    g_car_s[k].raw = raw; clog_val(g_car_s[k].name, raw);
    if (k == 0) { if (raw > 0 && raw < 255) g_cp_car(CP_CAR_FUEL, raw); return; }
    /* What is known of the numbers: the top is fully open with 2 (HmiMain's air conditioning goes by it). The rest,
     * and all of the trunk's, has yet to be read in a car: not known until then. */
    if (k == 2) g_cp_car(CP_CAR_TOP, raw == CAR_TOP_OPEN_RAW ? CP_CAR_OPEN : -1);
}
static void car_tick(long now) {
    if (!g_car_ok || (g_car_read && now - g_car_read < CAR_READ_MS)) return;
    g_car_read = now ? now : 1;
    if (g_car_top < 0) {
        void* cod = ((void* (*)())g_cc[CAR_CODE_CODING].at)();
        if (cod) {
            g_car_top = (((int (*)(void*, int))g_cc[CAR_CODE_CODING_SET].at)(cod, CAR_COD_CONVERTIBLE) & 0xff) != 0;
            g_cp_car(CP_CAR_HAS_TOP, g_car_top); clog_val("car: coded as a convertible", g_car_top);
        }
    }
    char* p[2];
    for (int i = 0; i < 2; ++i) {
        p[i] = (char*)((void* (*)(int))g_cc[i].at)(0);
        if (p[i] && (*(unsigned long*)p[i] != g_car_vptr[i] || *(int*)(p[i] + PROXY_STATE_AT) != PROXY_CONNECTED || !*(void**)(p[i] + PROXY_LINK_AT))) p[i] = 0;
    }
    for (int k = 0; k < 3; ++k) {
        CarSignal& s = g_car_s[k];
        char* q = p[s.cluster]; char* sig = q ? q + s.at : 0;
        if (!sig || *(unsigned long*)sig != s.vptr || *(char**)(sig + 20) != q) { s.told = 0; continue; }
        if (!s.cluster && s.told != sig) { s.told = sig; ((int (*)(void*))g_cc[CAR_CODE_NOTIFY].at)(sig); }
        if (!((int (*)(void*))g_cc[CAR_CODE_VALID].at)(sig)) continue;
        for (int i = 0; !k && i < 2; ++i) {                  /* only logged: perhaps the tank's size, or percent */
            int x = *(unsigned char*)(sig + 133 + i);
            if (x == g_car_x[i] || g_car_x_logged >= 100) continue;
            g_car_x[i] = x; ++g_car_x_logged; clog_val(i ? "car: fuel, unknown second" : "car: fuel, unknown first", x);
        }
        if (!k && g_cc == kCarCode1123S) {
            int rs = *(int*)(sig + 136);
            if (rs != g_car_reserve) {
                g_car_reserve = rs; clog_val("car: fuel reserve", rs);
                g_cp_car(CP_CAR_RESERVE, rs == 0 || rs == 1 ? rs : -1);
            }
        }
        car_take(k, s.bytes == 1 ? (int)*(unsigned char*)(sig + s.value_at) : *(int*)(sig + s.value_at));
    }
    for (unsigned i = 0; g_car_more && i < IBA_N(g_car_m); ++i) {
        CarMore& m = g_car_m[i];
        char* q = p[0]; char* sig = q && m.vptr ? q + m.at : 0;
        if (!sig || *(unsigned long*)sig != m.vptr || *(char**)(sig + 20) != q) { m.told = 0; continue; }
        if (m.ask && m.told != sig) { m.told = sig; ((int (*)(void*))g_cc[CAR_CODE_NOTIFY].at)(sig); }
        if (!((int (*)(void*))g_cc[CAR_CODE_VALID].at)(sig)) continue;
        int raw = m.bytes == 1 ? (int)*(unsigned char*)(sig + m.value_at) : *(int*)(sig + m.value_at);
        if (raw == m.raw) continue;
        m.raw = raw;
        int v = m.mode == 1 ? raw >> 1 : m.mode == 2 ? raw != CAR_TYRES_FINE : raw;
        clog_val(m.name, v);
        if (m.mode == 2) clog_val("car: tyres, the signal's own number", raw);
        g_cp_car(m.what, v);
    }
}
static void car_install(void* self) {
    g_car_ok = 0; g_car_read = 0; g_car_top = -1;
    g_car_x[0] = g_car_x[1] = -1; g_car_x_logged = 0;
    for (int k = 0; k < 3; ++k) { g_car_s[k].raw = -1; g_car_s[k].told = 0; }
    if (g_cp_car) g_cp_car(CP_CAR_LANG, g_lang);            /* it may have come before libcicplay was bound */
    const CarBuild* cb = 0;
    for (unsigned i = 0; self && g_cp_car && g_iba_profile && i < IBA_N(kCarBuilds); ++i)
        if (str_eq(kCarBuilds[i].profile, g_iba_profile->name)) cb = &kCarBuilds[i];
    if (!cb) { clog("car: fuel, trunk and top not read in this HmiMain"); return; }
    g_cc = cb->code;
    unsigned long* vt[2] = {(unsigned long*)dlsym(self, "_ZTV11CPxyVehicle"), (unsigned long*)dlsym(self, "_ZTV18CPxyKombiInterface")};
    int ok = vt[0] && vt[1];
    for (int k = 0; ok && k < 3; ++k) {
        unsigned long* st = (unsigned long*)dlsym(self, g_car_s[k].vtable);
        ok = st && st[PROP_SLOT_NOTIFY] == g_cc[CAR_CODE_NOTIFY].at;
        if (ok) g_car_s[k].vptr = (unsigned long)(st + VTABLE_HEAD_WORDS);
    }
    for (unsigned i = 0; ok && i < (unsigned)CAR_CODE_N; ++i)
        ok = dark_fnv((const unsigned char*)g_cc[i].at, g_cc[i].bytes) == g_cc[i].fnv;
    if (ok) { g_car_vptr[0] = (unsigned long)(vt[0] + VTABLE_HEAD_WORDS); g_car_vptr[1] = (unsigned long)(vt[1] + VTABLE_HEAD_WORDS); }
    g_car_ok = ok;
    clog_val("car: fuel, trunk and top are read", ok);
    g_car_more = 0;
    for (unsigned i = 0; i < IBA_N(g_car_m); ++i) {       /* each for itself: a signal that is not there costs only its row */
        CarMore& m = g_car_m[i];
        unsigned long* st = ok && g_cc == kCarCode1123S ? (unsigned long*)dlsym(self, m.vtable) : 0;
        m.vptr = st && st[PROP_SLOT_NOTIFY] == g_cc[CAR_CODE_NOTIFY].at ? (unsigned long)(st + VTABLE_HEAD_WORDS) : 0;
        m.raw = CAR_NO_RAW; m.told = 0;
        if (m.vptr) ++g_car_more;
    }
    clog_val("car: CarData signals read", g_car_more);
}

