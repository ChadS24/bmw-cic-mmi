/* cpl_hmi_gps.inc: the GPS hooks (CGPS_RawData, CPos_Position) and, on the Asian programs, CPos_Position asked for
 * (pos_ask); their caches and hmi_on_location are in cpl_hmi_session.inc.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- GPS hooks: CGPS_RawData and CPos_Position (vtable slot 8) ---- */
/* Passive GPS hooks:
 *  - CPxyNavigation::CGPS_RawData vtable slot 8 (+0x20): raw satellite fix, HDOP,
 *    speed, course, altitude (10 m units), and GPS UTC time.
 *  - CPxyNavigation::CPos_Position vtable slot 8 (+0x20): CIC dead-reckoned
 *    (gyro + wheel-speed) position, heading (0..255 CCW from North), and speed
 *    (0.01 m/s). Embedded in CPxyNavigation at +0xe8c (0xc9c before CGPS_RawData
 *    at +0x1b28 on both B1009 and B1107; layout pos_before_raw).
 *  The fields are the property's data (layout prop_data: +0x7c, +0x1b4 on B0909-500-0920E).
 * Both always call HmiMain's original handler first (CIC navigation unchanged). */
struct GpsRawBuild {
    const char* profile;
    unsigned long vtable, handler, sig0, sig1;
    unsigned long pos_vtable, pos_handler, pos_sig0, pos_sig1;
    unsigned long nav_get;   /* HmiMain's CPxyNavigation* (int instance): pos_ask(); 0 not known */
};
static GpsRawBuild kGpsRawBuilds[] = {
    /* HmiMain B1009-500-1019C Build 91 (US E9x): CGPS_RawData 0x08b2604c, CPos_Position 0x08b23720 */
    {"B1009-500-1019C (US E9x, Build 91)",
     0x08f50584UL, 0x08b2604cUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08f50b5cUL, 0x08b23720UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08b2287cUL},
    /* HmiMain B1107-501-1121A Build 11 (C1A): CGPS_RawData 0x08c13bec, CPos_Position 0x08c112c0 */
    {"B1107-501-1121A (E60 LCI)",
     0x09218414UL, 0x08c13becUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x092189ecUL, 0x08c112c0UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c103a8UL},
    /* HmiMain 9283417A (B1107-501-1123L Build 32, E9x): CGPS_RawData 0x08c14a7c, CPos_Position 0x08c12150 */
    {"9283417A (E9x)",
     0x09219580UL, 0x08c14a7cUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x09219b58UL, 0x08c12150UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c11238UL},
    /* HmiMain B1107-501-1123S Build 46 (F30/F10 Rev 76617): CGPS_RawData 0x08c14e84, CPos_Position 0x08c12558 */
    {"B1107-501-1123S (F30 Rev 76617)",
     0x09219d5cUL, 0x08c14e84UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x0921a334UL, 0x08c12558UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c11640UL},
    /* HmiMain 9278067A (B1203-490-1135A Build 68, China): handlers equal 9283417A's but for literals */
    {"B1203-490-1135A (9278067A, China)",
     0x0922a2c8UL, 0x08c1f7e0UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x0922a8a0UL, 0x08c1ceb4UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c1bf9cUL},
    /* HmiMain 9283426A (B1203-490-1143A Build 72, E89 China): handlers equal 9283417A's but for literals */
    {"B1203-490-1143A (E89 China)",
     0x0922bc0cUL, 0x08c202a4UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x0922c1e4UL, 0x08c1d978UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c1ca60UL},
    /* HmiMain SWFL 00000451 008_023_002 (B1107-501-1123C Build 15, F-series Japan): handlers equal 9283417A's but for literals */
    {"B1107-501-1123C (F-series Japan)",
     0x09218af4UL, 0x08c142d0UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x092190ccUL, 0x08c119a4UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c10a8cUL},
    /* HmiMain SWFL 00000496 (B1203-490-1215A Build 105, F-series China): handlers equal 9283417A's but for literals */
    {"B1203-490-1215A (F-series China)",
     0x0922d4b8UL, 0x08c2091cUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x0922da90UL, 0x08c1dff0UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c1d0d8UL},
    /* HmiMain SWFL 0000072c (CIC_L5 B1107-501-1121A Build 12, Rolls-Royce): handlers equal 9283417A's but for literals */
    {"L5 B1107-501-1121A (Rolls-Royce)",
     0x09215a4cUL, 0x08c0d7f4UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x09216024UL, 0x08c0aec8UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c09fb0UL},
    /* HmiMain SWFL 00000813 (CIC_L5 B1203-490-1207A Build 77, Rolls-Royce China): handlers equal 9283417A's but for literals */
    {"L5 B1203-490-1207A (Rolls-Royce China)",
     0x09229f2cUL, 0x08c1a348UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x0922a504UL, 0x08c17a1cUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c16b04UL},
    /* HmiMain B1103-500-1048A Build 43 (C16A, SP-Daten v41 9257170A): handlers equal 9283417A's but for literals */
    {"B1103-500-1048A (E9x LCI, C16A)",
     0x091d8c34UL, 0x08bee518UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x091d920cUL, 0x08bebbecUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08beacd4UL},
    /* HmiMain B1009-500-1023BJ Build 106 (v41 9248097A): handlers equal B1009-1019C's but for literals */
    {"B1009-500-1023BJ (Build 106)",
     0x08f50164UL, 0x08b25c84UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08f5073cUL, 0x08b23358UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08b224b4UL},
    /* HmiMain B1009-500-1023C Build 107 (v41 9248099A): handlers equal B1009-1019C's but for literals */
    {"B1009-500-1023C (Build 107)",
     0x08f4f414UL, 0x08b24f9cUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08f4f9ecUL, 0x08b22670UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08b217ccUL},
    /* HmiMain B1103-500-1049A Build 44 (v41 9257175A): handlers equal B1103-1048A's but for literals */
    {"B1103-500-1049A (Build 44)",
     0x091d8cf4UL, 0x08bee5e4UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x091d92ccUL, 0x08bebcb8UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08beada0UL},
    /* HmiMain B1009-500-1023AJ Build 100 (v39 9244662A / 9246336A): handlers equal 1023BJ's but for literals */
    {"B1009-500-1023AJ (Build 100)",
     0x08f50184UL, 0x08b25c88UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08f5075cUL, 0x08b2335cUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08b224b8UL},
    /* HmiMain B1009-500-1023B Build 103 (v39 9244660A): handlers equal 1023C's but for literals */
    {"B1009-500-1023B (Build 103)",
     0x08f4f414UL, 0x08b24fa0UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08f4f9ecUL, 0x08b22674UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08b217d0UL},
    /* HmiMain SWFL 008_017_002 (B1107-501-1123B Build 14, F10/F11) */
    {"B1107-501-1123B (F10 1107)",
     0x09217434UL, 0x08c13c10UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x09217a0cUL, 0x08c112e4UL, 0x2f962f86UL, 0x2fe62fc6UL, 0},
    /* HmiMain B1107-501-1123I Build 23 (M11381A): handlers equal 9283417A's byte for byte */
    {"B1107-501-1123I (Build 23)",
     0x09218cd8UL, 0x08c144bcUL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x092192b0UL, 0x08c11b90UL, 0x2f962f86UL, 0x2fe62fc6UL, 0},
    /* HmiMain B1107-501-1123Q Build 41 (M12051A): handlers equal 1123S's byte for byte */
    {"B1107-501-1123Q (Build 41)",
     0x09219d3cUL, 0x08c14e84UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x0921a314UL, 0x08c12558UL, 0x2f962f86UL, 0x2fe62fc6UL, 0},
    /* HmiMain B1003-500-0947B Build 51: other code, the same fields at the same offsets (+0x7c..+0x96 / +0x7c..+0x8a) */
    {"B1003-500-0947B (Build 51)",
     0x08d2d2c4UL, 0x0898ddf8UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08d2d89cUL, 0x0898b670UL, 0x2f962f86UL, 0x2fe62fc6UL, 0},
    /* HmiMain B0909-500-0920E Build 84: the same fields from +0x1b4, m_bValid +0x168 (layout prop_data / prop_valid) */
    {"B0909-500-0920E (Build 84)",
     0x08c6b9b8UL, 0x0890f0a8UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x08c6bf90UL, 0x0890c858UL, 0x2f962f86UL, 0x2fe62fc6UL, 0},
    /* HmiMain B1107-501-1123O Build 38 (M11482A) */
    {"B1107-501-1123O (Build 38)",
     0x0921996cUL, 0x08c14b68UL, 0x2f962f86UL, 0x2fe62fc6UL,
     0x09219f44UL, 0x08c1223cUL, 0x2f962f86UL, 0x2fe62fc6UL, 0},
};
static const char kGpsRawVtable[] = "_ZTVN14CPxyNavigation12CGPS_RawDataE";
static const char kPosVtable[] = "_ZTVN14CPxyNavigation13CPos_PositionE";
/* CPos_Position sits layout pos_before_raw bytes before CGPS_RawData in CPxyNavigation: 0x1b28 - 0x0e8c = 0xc9c on B1009
 * and B1107, 0x5670 - 0x2d64 = 0x290c on B0909-500-0920E. */
static const GpsRawBuild* volatile g_gps_b = 0;   /* set once checked; kept after restore */
static unsigned long* g_gps_slot = 0;
static unsigned long* g_pos_slot = 0;
static const unsigned kNavGpsRaw = 0x1b28;   /* CPxyNavigation: CGPS_RawData, on every build with a nav_get */
static void log_pos_first(const char* src, unsigned short rel, unsigned char hdg, short spd) {
    if (!g_logs) return;
    char t[128]; unsigned n = put_str(t, 0, "GPS pos (");
    n = put_str(t, n, src);
    n = put_str(t, n, "): rel="); n = put_hex(t, n, (unsigned long)rel);
    n = put_str(t, n, " hdg_ccw="); n = put_int(t, n, (int)hdg);
    n = put_str(t, n, " cdeg="); n = put_int(t, n, pos_hdg_to_cdeg(hdg));
    n = put_str(t, n, " spd="); n = put_int(t, n, (int)spd);
    t[n] = 0; clog(t);
}
static int pos_hook(void* self, void* msg) {
    const GpsRawBuild* b = g_gps_b;
    int rc = ((MsgHandler)b->pos_handler)(self, msg);
    if (self && msg) {
        const unsigned char* p = (const unsigned char*)self;
        unsigned char mtype = *((const unsigned char*)msg + MSG_OP_AT);
        if (rc == 1 && mtype == MSG_OP_STATUS) {
            const unsigned char* d = p + iba_lay()->prop_data;
            unsigned short rel = *(const unsigned short*)d;
            int lon = *(const int*)(d + 4);
            int lat = *(const int*)(d + 8);
            if (g_pos_asn) { lon = asn_to_cic(lon); lat = asn_to_cic(lat); }
            unsigned char hdg = d[0xc];
            short spd = *(const short*)(d + 0xe);
            long now = mono_ms();
            int log_first = 0, log_only = 0, send_pos = 0, pace = 0;
            struct cpl_location ploc;
            if (g_gps_mtx_ready) pthread_mutex_lock(g_gps_mtx);
            if (lat || lon) {
                g_pos_raw.rel = rel;
                g_pos_raw.lon = lon;
                g_pos_raw.lat = lat;
                g_pos_raw.hdg = hdg;
                g_pos_raw.spd = spd;
                g_pos_raw.at_ms = now;
                g_pos_raw.valid = 1;
                g_pos_raw.captured = 1;
                g_pos_raw.hold_logged = 0;
                if (!g_pos_logged) { g_pos_logged = 1; log_first = 1; }
                pace = spd >= kGpsRawMinCourseSpd || spd <= -kGpsRawMinCourseSpd ? POS_PACE_DRIVING : spd ? POS_PACE_SLOW : POS_PACE_STOPPED;
                if (!g_gps_raw.valid && !g_loc_sent.valid &&
                    (g_pos_asn || (unsigned long)(now - g_gps_hooked_ms) >= (unsigned long)kPosOnlyAfterMs) &&
                    (!g_pos_only || (unsigned long)(now - g_pos_only_ms) >= (unsigned long)kLocGapMs || pace < g_pos_only_pace)) {
                    /* coming to a stop is sent at once: that position is the one repeated */
                    gps_fill_loc(&ploc, lat, lon, 1, 0, spd, hdg, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
                    ploc.flags |= CPL_LOC_REPEAT;
                    if (g_pos_asn) ploc.flags |= CPL_LOC_ALIGN;
                    send_pos = 1;
                }
            } else {
                g_pos_raw.valid = 0;
            }
            if (g_gps_mtx_ready) pthread_mutex_unlock(g_gps_mtx);
            if (log_first) log_pos_first("hook", rel, hdg, spd);
            if (send_pos) {
                fn_int busy = g_cp_busy; fn_location send = g_cp_location;
                if (busy && busy() && send) {
                    log_only = !g_pos_only;
                    g_pos_only = 1; g_pos_only_ms = now; g_pos_only_pace = pace;
                    send(&ploc);
                }
            }
            if (log_only) clog(g_pos_asn ? "[cpl.gps.pos_asn] the car's navigation gives its position (CPos_Position)"
                                         : "[cpl.gps.pos_only] no CGPS_RawData from the CIC: the position is sent from CPos_Position");
        } else if (mtype == 0x0f || (mtype == MSG_OP_STATUS && rc == 0)) {
            if (*(const int*)(p + iba_lay()->prop_valid) == 0) {
                if (g_gps_mtx_ready) pthread_mutex_lock(g_gps_mtx);
                g_pos_raw.valid = 0;
                if (g_gps_mtx_ready) pthread_mutex_unlock(g_gps_mtx);
            }
        }
    }
    return rc;
}
static int gps_hook(void* self, void* msg) {
    if (self) g_nav_obj = (char*)self - kNavGpsRaw;
    const GpsRawBuild* b = g_gps_b;
    int rc = ((MsgHandler)b->handler)(self, msg);
    if (rc == 1 && self && msg && *((const unsigned char*)msg + MSG_OP_AT) == MSG_OP_STATUS) {
        const unsigned char* p = (const unsigned char*)self;
        const IbaLayout* l = iba_lay();
        const unsigned char* d = p + l->prop_data;   /* 0x7c; 0x1b4 on B0909-500-0920E, the same fields after it */
        int raw_lon = *(const int*)d;
        int raw_lat = *(const int*)(d + 4);
        unsigned int fix = *(const unsigned int*)(d + 8);
        unsigned char hdop = d[0xc];
        short spd = *(const short*)(d + 0xe);
        unsigned char hdg = d[0x10];
        short alt10 = *(const short*)(d + 0x12);
        unsigned short yr = *(const unsigned short*)(d + 0x14);
        unsigned char mo = d[0x16], dy = d[0x17], hr = d[0x18], mn = d[0x19], sc = d[0x1a];
        /* If CPos_Position hasn't fired since Connect (e.g. car parked since boot),
         * snapshot the sibling CPos_Position subobject inside CPxyNavigation once its
         * vtable pointer and CSvcFunctionProxy::m_bValid (+0x64) check out. */
        int sib_ok = 0, sib_invalid = 0;
        unsigned short sib_rel = 0; int sib_lon = 0, sib_lat = 0;
        unsigned char sib_hdg = 0; short sib_spd = 0;
        if (b->pos_vtable && *(const unsigned long*)p == b->vtable + VTABLE_HEAD_WORDS * sizeof(unsigned long)) {
            const unsigned char* pos = p - l->pos_before_raw;
            if (*(const unsigned long*)pos == b->pos_vtable + VTABLE_HEAD_WORDS * sizeof(unsigned long)) {
                if (*(const int*)(pos + l->prop_valid) != 0) {
                    const unsigned char* pd = pos + l->prop_data;
                    sib_rel = *(const unsigned short*)pd;
                    sib_lon = *(const int*)(pd + 4);
                    sib_lat = *(const int*)(pd + 8);
                    if (g_pos_asn) { sib_lon = asn_to_cic(sib_lon); sib_lat = asn_to_cic(sib_lat); }
                    sib_hdg = pd[0xc];
                    sib_spd = *(const short*)(pd + 0xe);
                    if (sib_lat || sib_lon) sib_ok = 1;
                    else sib_invalid = 1;
                } else {
                    sib_invalid = 1;
                }
            }
        }
        long now = mono_ms();
        int send_backstop = 0, log_sib = 0, log_hold = 0;
        unsigned char hold_hdg = 0; long hold_age = 0;
        struct cpl_location bsloc;
        if (g_gps_mtx_ready) pthread_mutex_lock(g_gps_mtx);
        if (sib_ok) {
            g_pos_raw.rel = sib_rel;
            g_pos_raw.lon = sib_lon;
            g_pos_raw.lat = sib_lat;
            g_pos_raw.hdg = sib_hdg;
            g_pos_raw.spd = sib_spd;
            g_pos_raw.at_ms = now;
            g_pos_raw.valid = 1;
            g_pos_raw.captured = 1;
            g_pos_raw.hold_logged = 0;
            if (!g_pos_logged) { g_pos_logged = 1; log_sib = 1; }
        } else if (sib_invalid) {
            g_pos_raw.valid = 0;
        }
        g_gps_raw.fix = fix;
        g_gps_raw.hdop = hdop;
        g_gps_raw.spd = spd;
        g_gps_raw.hdg = hdg;
        g_gps_raw.alt10 = alt10;
        g_gps_raw.yr = yr;
        g_gps_raw.mo = mo;
        g_gps_raw.dy = dy;
        g_gps_raw.hr = hr;
        g_gps_raw.mn = mn;
        g_gps_raw.sc = sc;
        g_gps_raw.at_ms = now;
        g_gps_raw.valid = 1;
        int log_fix = (fix != g_gps_last_fix);
        if (log_fix) g_gps_last_fix = fix;
        if ((fix == 3 || fix == 4) && g_loc_sent.valid &&
            (unsigned long)(now - g_loc_sent.onloc_ms) >= (unsigned long)kOnLocQuietMs &&
            (unsigned long)(now - g_loc_sent.at_ms) >= (unsigned long)kLocGapMs) {
            int b_lat = 0, b_lon = 0;
            if (g_pos_raw.valid && (g_pos_raw.lat || g_pos_raw.lon)) {
                b_lat = g_pos_raw.lat; b_lon = g_pos_raw.lon;
            } else if (spd >= kGpsRawMinCourseSpd && (raw_lat || raw_lon)) {
                b_lat = raw_lat; b_lon = raw_lon;
            } else if (g_loc_sent.loc.lat || g_loc_sent.loc.lon) {
                b_lat = g_loc_sent.loc.lat; b_lon = g_loc_sent.loc.lon;
            }
            if (b_lat || b_lon) {
                int b_hold = !g_pos_raw.valid && pos_hold_take(now, &log_hold);
                hold_hdg = g_pos_raw.hdg; hold_age = now - g_pos_raw.at_ms;
                gps_fill_loc(&bsloc, b_lat, b_lon,
                             g_pos_raw.valid, b_hold, g_pos_raw.spd, g_pos_raw.hdg,
                             1, fix, hdop, spd, hdg, alt10, yr, mo, dy, hr, mn, sc);
                g_loc_sent.at_ms = now;
                g_loc_sent.loc = bsloc;
                send_backstop = 1;
            }
        }
        if (g_gps_mtx_ready) pthread_mutex_unlock(g_gps_mtx);
        if (log_sib) log_pos_first("sib", sib_rel, sib_hdg, sib_spd);
        if (log_hold) log_pos_hold(hold_hdg, hold_age);
        if (send_backstop) {
            fn_int busy = g_cp_busy; fn_location send = g_cp_location;
            if (busy && busy() && send) send(&bsloc);
        }
        if (log_fix && g_logs) {
            char t[96]; unsigned n = put_str(t, 0, "GPS raw fix="); n = put_int(t, n, (int)fix);
            n = put_str(t, n, " hdop="); n = put_int(t, n, (int)hdop);
            n = put_str(t, n, " alt10="); n = put_int(t, n, (int)alt10);
            t[n] = 0; clog(t);
        }
    } else if (msg && !g_gps_undecoded) {
        g_gps_undecoded = 1;
        if (g_logs) {
            char t[96]; unsigned n = put_str(t, 0, "GPS raw message not taken by HmiMain: type=");
            n = put_int(t, n, (int)*((const unsigned char*)msg + MSG_OP_AT));
            n = put_str(t, n, " rc="); n = put_int(t, n, rc);
            t[n] = 0; clog(t);
        }
    }
    return rc;
}
/* ---- CPos_Position asked for (Asian programs); install and restore ---- */
/* HMI thread: has HmiMain ask the navigation for CPos_Position, which then comes at once and at every change. As
 * HmiMain's own CLocationProvider does for CGPS_RawData, without a listener: the property's own request (vtable entry 15,
 * what its first listener would call; sent only while the navigation is up), and pos_hook() sees every message. HmiMain
 * repeats an unanswered request only for a listener, so this is called again by pos_ask_tick(). */
typedef void* (*NavGet)(int);
typedef int (*PropAsk)(void*);
static unsigned long g_nav_get_sig[2] = {0x2fe62fc6UL, 0xc70d4f22UL};
static unsigned long g_pos_ask_sig = 0x2f962f86UL;
static void pos_ask(long now) {
    static const char* const kSaid[] = {
        "[cpl.gps.pos_ask] the car's navigation is asked for its position",
        "[cpl.gps.pos_ask_failed] this HmiMain's navigation is not known: the GPS receiver's position is used",
        "[cpl.gps.pos_ask_failed] HmiMain's code is not as expected: the GPS receiver's position is used",
        "[cpl.gps.pos_ask_failed] HmiMain has no navigation (yet)",
    };
    const GpsRawBuild* b = g_gps_b;
    int said = 0;
    g_pos_ask_ms = now;
    if (!b->nav_get) said = 1;
    else {
        const unsigned long* get = (const unsigned long*)b->nav_get;
        unsigned long ask = ((const unsigned long*)b->pos_vtable)[PROP_SLOT_NOTIFY];
        if (get[0] != g_nav_get_sig[0] || get[1] != g_nav_get_sig[1] || !ask || (ask & 1UL) ||
            *(const unsigned long*)ask != g_pos_ask_sig) said = 2;
        else {
            unsigned char* nav = (unsigned char*)((NavGet)b->nav_get)(0);
            unsigned char* pos = nav ? nav + kNavGpsRaw - iba_lay()->pos_before_raw : 0;
            if (!nav) said = 3;
            else if (*(const unsigned long*)pos != b->pos_vtable + VTABLE_HEAD_WORDS * sizeof(unsigned long)) said = 2;
            else ((PropAsk)ask)(pos);
        }
    }
    if (g_pos_ask_said != said + 1) { g_pos_ask_said = said + 1; clog(kSaid[said]); }
}
/* HMI thread, every executor tick: asks again while nothing comes (the navigation was not up yet, or started anew). A
 * parked car's position does not change and does not come by itself: then this is one small request every 30 s. */
static void pos_ask_tick() {
    if (!g_pos_asn || !g_pos_slot) return;
    long now = mono_ms();
    if ((unsigned long)(now - g_pos_ask_ms) < (unsigned long)kPosAskMs) return;
    if (g_pos_raw.captured && (unsigned long)(now - g_pos_raw.at_ms) < (unsigned long)kPosAskMs) return;
    pos_ask(now);
}
static void gps_install(void* self) {
    if (g_gps_slot && g_pos_slot) return;
    const GpsRawBuild* b = 0;
    for (unsigned i = 0; i < sizeof kGpsRawBuilds / sizeof kGpsRawBuilds[0]; ++i)
        if (g_iba_profile && str_eq(kGpsRawBuilds[i].profile, g_iba_profile->name)) b = &kGpsRawBuilds[i];
    if (!b) { clog("gps raw hook: no addresses for this HmiMain"); return; }
    if (!g_gps_mtx_ready) g_gps_mtx_ready = (pthread_mutex_init(g_gps_mtx, 0) == 0);
    if (!g_gps_slot) {
        unsigned long* vt = self ? (unsigned long*)dlsym(self, kGpsRawVtable) : 0;
        unsigned long* slot = vt ? vt + PROP_HANDLER_SLOT : 0;
        int vt_ok = vt && (unsigned long)vt == b->vtable;
        int slot_ok = vt_ok && slot && *slot == b->handler;
        const unsigned long* code = slot_ok ? (const unsigned long*)b->handler : 0;
        int sig_ok = code && code[0] == b->sig0 && code[1] == b->sig1;
        if (sig_ok) {
            g_gps_b = b; g_gps_slot = slot; *slot = (unsigned long)&gps_hook;   /* one aligned store */
            clog("gps raw hook installed (CPxyNavigation::CGPS_RawData)");
        } else if (g_logs) {
            char t[160]; unsigned n = put_str(t, 0, "gps raw hook: check failed: vt=");
            n = put_hex(t, n, (unsigned long)vt);
            n = put_str(t, n, " slot="); n = put_hex(t, n, slot ? *slot : 0);
            n = put_str(t, n, " w0="); n = put_hex(t, n, code ? code[0] : 0);
            n = put_str(t, n, " w1="); n = put_hex(t, n, code ? code[1] : 0);
            t[n] = 0; clog(t);
        }
    }
    if (!g_pos_slot && b->pos_vtable && b->pos_handler) {
        unsigned long* pvt = self ? (unsigned long*)dlsym(self, kPosVtable) : 0;
        unsigned long* pslot = pvt ? pvt + PROP_HANDLER_SLOT : 0;
        int pvt_ok = pvt && (unsigned long)pvt == b->pos_vtable;
        int pslot_ok = pvt_ok && pslot && *pslot == b->pos_handler;
        const unsigned long* pcode = pslot_ok ? (const unsigned long*)b->pos_handler : 0;
        int psig_ok = pcode && pcode[0] == b->pos_sig0 && pcode[1] == b->pos_sig1;
        if (psig_ok) {
            g_gps_hooked_ms = mono_ms();
            g_gps_b = b; g_pos_slot = pslot; *pslot = (unsigned long)&pos_hook; /* one aligned store */
            clog("gps pos hook installed (CPxyNavigation::CPos_Position)");
            g_pos_asn = cic_asn_program(CIC_PROGRAM_DIR);
            if (g_pos_asn) pos_ask(g_gps_hooked_ms);
        } else if (g_logs) {
            char t[160]; unsigned n = put_str(t, 0, "gps pos hook: check failed: vt=");
            n = put_hex(t, n, (unsigned long)pvt);
            n = put_str(t, n, " slot="); n = put_hex(t, n, pslot ? *pslot : 0);
            n = put_str(t, n, " w0="); n = put_hex(t, n, pcode ? pcode[0] : 0);
            n = put_str(t, n, " w1="); n = put_hex(t, n, pcode ? pcode[1] : 0);
            t[n] = 0; clog(t);
        }
    }
}
static void gps_restore() {
    if (g_pos_slot) {
        if (*g_pos_slot == (unsigned long)&pos_hook) *g_pos_slot = g_gps_b->pos_handler;
        g_pos_slot = 0;
    }
    if (g_gps_slot) {
        if (*g_gps_slot == (unsigned long)&gps_hook) *g_gps_slot = g_gps_b->handler;
        g_gps_slot = 0;
    }
    if (g_gps_mtx_ready) pthread_mutex_lock(g_gps_mtx);
    g_gps_raw.valid = 0;
    g_pos_raw.valid = 0;
    g_pos_raw.captured = 0;
    g_pos_raw.hold_logged = 0;
    g_pos_logged = 0;
    g_gps_last_fix = ~0u;
    g_loc_sent.valid = 0;
    g_loc_sent.at_ms = 0;
    g_loc_sent.onloc_ms = 0;
    g_pos_only = 0;
    g_pos_only_ms = 0;
    g_pos_ask_said = 0;
    g_gps_undecoded = 0;
    if (g_gps_mtx_ready) pthread_mutex_unlock(g_gps_mtx);
}
