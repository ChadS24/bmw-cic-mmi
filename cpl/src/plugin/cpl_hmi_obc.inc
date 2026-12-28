/* cpl_hmi_obc.inc: the phone's arrival time and distance in the on-board computer, and the cluster's lists.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- the phone's arrival time and distance in the cluster's on-board computer ---- */
/* kombi_obc.h has what BMW's navigation sends and where that was read. Here they go the same way the car's values come
 * in: HmiMain's own proxy of the cluster (CPxyKombiInterface, FBlock 0xE0) has a function object for each of the
 * cluster's functions, among them the two this needs and the cluster's clock. Read in B1107-501-1123S: its constructor
 * 0x08be07c0 makes COperationBordcomputer at +3404, CShowTimeDate at +4756 and CCalculatedNaviKI at +5028, and gives
 * them their numbers 0x505 and 0x517 at 0x08be0d16 and 0x08be0e1c. CShowTimeDate's status (its vtable entry 8,
 * 0x08be4e50) keeps a two-byte position, a choice, then single bytes from +132. That the first two of those are the
 * hour and the minute is taken from BMW's navigation, which reads them as the third and fourth of the same message
 * ("Current Time: %u:%u", 0x0858b394): the clock as read is logged once, to be compared with the cluster's.
 * BMW's navigation asks to be told of the clock when the cluster's block connects and sends only while it is
 * connected; here the clock is asked for once (as the windows are, car_tick) and the proxy must be connected.
 * A message is made as for the cluster's arrows (g_hud_code: make, address, add, send): "address" (0x08d1b770) takes
 * the device, block and instance from the function object's proxy and the function's number from the object itself,
 * so the instance is the one HmiMain talks to, and the number is checked before anything is sent. Operation 0 (Set).
 * BMW's own navigation goes first, as with the arrows: nothing is sent while it guides or while that is not known.
 * At the session's end the distance is taken back with the tick that takes the arrow away (hud_restore).
 * The route's numbers are not logged, only that they went. With CPLSET/arrival.on, and arrows.on for the way there. */
enum { OBC_AT_OPERATION = 3404, OBC_AT_CLOCK = 4756, OBC_AT_ARRIVAL = 5028, OBC_CLOCK_HOUR = 132, OBC_CLOCK_MINUTE = 133,
       OBC_MS = 1000 };
enum { OBC_CLOCK_WAIT_MS = 10000 };
static int g_obc_ok = 0, g_obc_live = 0;               /* live: the cluster has a distance of ours */
static char* g_obc_asked = 0;                          /* the clock this was asked of */
static long g_obc_route_at = 0;                        /* since when a route waits for the clock */
static int g_obc_clock_told = 0, g_obc_fail = 0, g_obc_object_told = 0, g_obc_back_fails = 0;
enum { OBC_BACK_TRIES = 5 };
/* The cluster still has a distance of ours: one more tick is owed at the session's end. */
static int obc_owes() { return g_obc_ok && g_obc_live; }
/* The on-board computer has to be looked after: it has a distance of ours, or the phone has a route to tell of. */
static int obc_needs_tick() {
    if (!g_obc_ok) return 0;
    if (g_obc_live) return 1;
    struct cpl_guidance g;
    return g_cp_busy && g_cp_busy() && cicplay_guidance(&g) && (g.left_s >= 0 || g.left_m >= 0);
}
/* A function object of the cluster's proxy that is not the one that was read: said once, nothing is sent to it. */
static void obc_not_read(int at) {
    if (g_obc_object_told) return;
    g_obc_object_told = 1;
    clog_val("on-board computer: a function object of the cluster's is not the one that was read, at", at);
}
static int g_obc_hour = -1, g_obc_minute = -1, g_obc_km = -1;      /* as sent last */
static unsigned long g_obc_vptr[3] = {0, 0, 0};        /* COperationBordcomputer, CShowTimeDate, CCalculatedNaviKI */
static long g_obc_at = 0;
static const unsigned long kObcClockStatus1123S = 0x08be4e50UL;   /* CShowTimeDate's status, its vtable entry 8 (above) */
static void obc_install(void* self) {
    /* g_obc_live stays: a distance that could not be taken back when the last session ended is still to go */
    g_obc_ok = 0; g_obc_hour = g_obc_minute = g_obc_km = -1; g_obc_at = 0;
    g_obc_asked = 0; g_obc_route_at = 0; g_obc_clock_told = 0; g_obc_fail = 0; g_obc_object_told = 0; g_obc_back_fails = 0;
    if (!file_exists(CPL_ARRIVAL_ON)) { clog("on-board computer: off (no arrival.on)"); return; }
    if (!self || !g_hud_ok || g_hud_code != kHudCode1123S || !g_car_ok || g_cc != kCarCode1123S) {
        clog("on-board computer: off: it needs arrows.on and the HmiMain its code was read in (B1107-501-1123S)");
        return;
    }
    static const char* const name[3] = {"_ZTVN18CPxyKombiInterface22COperationBordcomputerE", "_ZTVN18CPxyKombiInterface13CShowTimeDateE",
                                        "_ZTVN18CPxyKombiInterface17CCalculatedNaviKIE"};
    int ok = 1;
    for (int i = 0; i < 3; ++i) {
        unsigned long* st = (unsigned long*)dlsym(self, name[i]);
        g_obc_vptr[i] = st ? (unsigned long)(st + VTABLE_HEAD_WORDS) : 0;
        /* the clock's fields are where they were read, and it is asked as the car's values are */
        ok = ok && st && (i != 1 || (st[PROP_HANDLER_SLOT] == kObcClockStatus1123S && st[PROP_SLOT_NOTIFY] == g_cc[CAR_CODE_NOTIFY].at));
    }
    g_obc_ok = ok;
    clog_val("on-board computer: arrival time and distance ready", ok);
}
/* The cluster's proxy if it can send (as car_tick asks for it), else 0. */
static char* obc_proxy() {
    char* p = (char*)((void* (*)(int))g_cc[CAR_CODE_CLUSTER].at)(0);
    return p && *(unsigned long*)p == g_car_vptr[1] && *(int*)(p + PROXY_STATE_AT) == PROXY_CONNECTED && *(void**)(p + PROXY_LINK_AT) ? p : 0;
}
/* One Set to a function of the cluster: its parameters, each 1 or 2 bytes wide as wide[] says. 1: sent. */
static int obc_send(char* kp, int at, unsigned long vptr, unsigned fkt, const unsigned char* b, const unsigned char* wide, unsigned fields) {
    char* fn = kp + at;
    if (*(unsigned long*)fn != vptr || *(char**)(fn + 20) != kp) { obc_not_read(at); return 0; }
    unsigned long m[16] = {0};
    ((void (*)(void*, int))g_hud_code[HUD_CODE_MAKE].at)(m, -1);
    int ok = ((int (*)(void*, void*, int))g_hud_code[HUD_CODE_ADDRESS].at)(fn, m, 0);
    unsigned char* h = (unsigned char*)m;
    if (ok && (h[MSG_BLOCK_AT] != OBC_FBLOCK || *(unsigned short*)(h + MSG_FKT_AT) != fkt)) {  /* not the function that was read: nothing goes */
        clog_val("on-board computer: off: the cluster's function has another number", *(unsigned short*)(h + MSG_FKT_AT));
        clog_val("  expected", (int)fkt); clog_val("  in block", h[MSG_BLOCK_AT]);
        g_obc_ok = 0; ok = 0;
    }
    for (unsigned i = 0; ok && i < fields; b += wide[i], ++i)
        ok = wide[i] == 2 ? ((int (*)(void*, unsigned))g_hud_code[HUD_CODE_ADD16].at)(m, (unsigned)b[0] << 8 | b[1])
                          : ((int (*)(void*, unsigned))g_hud_code[HUD_CODE_ADD8].at)(m, b[0]);
    if (ok) ok = ((int (*)(void*, void*))g_hud_code[HUD_CODE_SEND].at)(fn, m);
    ((void (*)(void*))g_hud_code[HUD_CODE_END].at)(m);
    if (!ok && g_obc_ok && g_obc_fail < 3) { ++g_obc_fail; clog_val("on-board computer: a message did not go, function", (int)fkt); }
    return ok;
}
static int obc_send_distance(char* kp, unsigned km) {
    static const unsigned char wide[8] = {2, 1, 1, 1, 2, 2, 1, 1};
    unsigned char b[OBC_DISTANCE_BYTES];
    obc_distance_bytes(b, km);
    return obc_send(kp, OBC_AT_OPERATION, g_obc_vptr[0], OBC_FKT_OPERATION, b, wide, 8);
}
static void obc_tick(long now) {
    if (!g_obc_ok) return;
    int busy = g_cp_busy && g_cp_busy();
    struct cpl_guidance g;
    int route = cicplay_guidance(&g) && busy && (g.left_s >= 0 || g.left_m >= 0);
    /* once a second; at once when the route is over and the cluster still has our distance */
    if (g_obc_at && now - g_obc_at < OBC_MS && (route || !g_obc_live)) return;
    g_obc_at = now ? now : 1;
    int bmw = hud_bmw();
    if (bmw > 0) {                                         /* BMW's own guidance: its numbers, not ours */
        if (g_obc_live) { g_obc_live = 0; g_obc_hour = g_obc_minute = g_obc_km = -1; clog("on-board computer: BMW's navigation guides: ours steps aside"); }
        return;
    }
    if (bmw < 0 && route) return;                          /* not known whether BMW's guides: nothing of ours goes */
    char* kp = obc_proxy();
    if (!kp) return;
    if (!route) {
        g_obc_route_at = 0;
        if (!g_obc_live) return;
        /* The route is over: the distance is taken back as BMW's navigation does it (kombi_obc.h), also when it is not
         * known whether BMW's guides (if it does, it sends its own again with its next update). */
        int back = obc_send_distance(kp, OBC_NO_DISTANCE);
        if (!back && ++g_obc_back_fails < OBC_BACK_TRIES) return;
        g_obc_live = 0; g_obc_back_fails = 0; g_obc_hour = g_obc_minute = g_obc_km = -1;
        clog(back ? "on-board computer: route over, distance taken back" : "on-board computer: route over, but the distance could not be taken back; given up");
        return;
    }
    int km = obc_km(g.left_m);
    if (km >= 0 && km != g_obc_km && obc_send_distance(kp, (unsigned)km)) {
        if (!g_obc_live) clog("on-board computer: distance to the destination sent");
        g_obc_km = km; g_obc_live = 1;
    }
    char* clock = kp + OBC_AT_CLOCK;
    int hour = 0, minute = 0;
    if (*(unsigned long*)clock != g_obc_vptr[1] || *(char**)(clock + 20) != kp) { obc_not_read(OBC_AT_CLOCK); return; }
    if (g_obc_asked != clock) { g_obc_asked = clock; ((int (*)(void*))g_cc[CAR_CODE_NOTIFY].at)(clock); }
    if (g.left_s < 0) return;                              /* the phone tells no time left: no arrival time */
    if (!g_obc_route_at) g_obc_route_at = now ? now : 1;
    int ch = *(unsigned char*)(clock + OBC_CLOCK_HOUR), cm = *(unsigned char*)(clock + OBC_CLOCK_MINUTE);
    int known = ((int (*)(void*))g_cc[CAR_CODE_VALID].at)(clock);
    if (!known || !obc_arrival(ch, cm, g.left_s, &hour, &minute)) {
        if (g_obc_clock_told != 2 && now - g_obc_route_at > OBC_CLOCK_WAIT_MS) {       /* said, not passed over */
            g_obc_clock_told = 2;
            clog_val("on-board computer: no arrival time: the cluster's clock is not there or is none; told", known);
            if (known) { clog_val("  hour as read", ch); clog_val("  minute as read", cm); }
        }
        return;
    }
    if (g_obc_clock_told != 1) {
        g_obc_clock_told = 1;
        clog_val("on-board computer: the cluster's clock as read, hour", ch); clog_val("  minute", cm);
    }
    if (hour == g_obc_hour && minute == g_obc_minute) return;
    static const unsigned char wide[4] = {1, 1, 1, 1};
    unsigned char b[OBC_TIME_BYTES];
    obc_time_bytes(b, hour, minute);
    if (obc_send(kp, OBC_AT_ARRIVAL, g_obc_vptr[2], OBC_FKT_ARRIVAL, b, wide, 4)) {
        if (g_obc_hour < 0) clog("on-board computer: arrival time sent");
        g_obc_hour = hour; g_obc_minute = minute;
    }
}

/* ---- the cluster's lists: the playing track (tracklist.on), calls and the phone's call list (calllist.on), the
 * songs of the playing album or playlist (songlist.on) ---- */
/* kombi_list.h has the three messages of a list and where they were read. They are sent here as HmiMain's own code
 * sends them: its stub of the cluster's lists (CStbKombiMiscFkts, kept by CPeerICWindow and made at the first use,
 * 0x089ed408) has a function object for each of the three; a message is made with the code the arrows use (make, add,
 * end), addressed by the stub's function (0x08d1c150, operation 12: Status), given the cluster's address as its
 * target and sent (0x08d1c1c8), which is what HmiMain's notification does for each device that asked (0x08d1c298).
 * The cluster's address is the one HmiMain's proxy of the cluster holds, as HmiMain itself takes it there to see
 * whether the cluster has asked for the lists (0x08d1c558); the same is asked here, and without it nothing is sent.
 * A text goes through HmiMain's writer (0x08d1f540), which knows the coding the stub is set to.
 * HmiMain's own lists stay its own: nothing of its state is written, and its next list replaces ours on the cluster,
 * as ours replaces its last. While ours is meant to show and HmiMain has sent one since, ours is sent again, twice
 * at most. The block and the function's number are checked in every message before it goes.
 * The track: with CPLSET/tracklist.on, for KL_TRACK_MS after a steering-wheel or panel key has sent the phone a
 * media action (next, previous, play, pause), the cluster shows the phone's playing title between BMW's two arrows,
 * and follows it while it shows. Titles are not logged.
 * Calls: with CPLSET/calllist.on libcicplay keeps who a call is with and follows the phone's list of recent calls
 * (cicplay_phone_view). A call that rings or is being set up is shown with who it is with, one that ended is said for
 * a moment. The telephone key without a call opens the phone's list in the cluster (and does what it did besides);
 * while it is open the scroll wheel is the list's (down: the next entry), and a push or the telephone key again has
 * the phone call the entry in focus (CICPLAY_IN_DIAL). Which of them shows when is kl_decide's (kombi_list.h, with
 * its host test). Names and numbers go to the cluster only and are never logged.
 * Songs: with CPLSET/songlist.on libcicplay asks the phone for its play queue's list and follows it
 * (cicplay_queue_view). While the phone has one and CarPlay's sound is the source, a turn of the scroll wheel does
 * not skip: it opens the list in the cluster on the playing entry and moves the focus, as with a CD; a push plays
 * the entry in focus (CICPLAY_IN_QUEUE_JUMP). The phone sends a window of the queue; at its edge another is asked
 * for (CICPLAY_IN_QUEUE_WINDOW), and when the list closes the window is the phone's again. Without a list from the
 * phone (an app that gives none) the wheel is as it was. Titles are not logged.
 * Read in B1107-501-1123S only. */
static const HudCode kKlCode1123S[] = {
    {0x089ed408UL, 0x78, 0x81e45002u},    /* CPeerICWindow's stub of the cluster's lists, made at the first call */
    {0x08d1c150UL, 0x6a, 0xa8e8aacdu},    /* a stub's function: address a message (function, message, operation) */
    {0x08d1c1c8UL, 0x50, 0xadfcf632u},    /* send it to the message's target (function, message) */
    {0x08d1c558UL, 0x3e, 0x58254a0du},    /* has this device asked to be told of the function? (function, address) */
    {0x08d1f540UL, 0x22, 0x3c8bc97du},    /* add a text in the stub's coding (message, characters, the most) */
};
enum { KL_CODE_STUB, KL_CODE_ADDRESS, KL_CODE_SEND, KL_CODE_ASKED, KL_CODE_TEXT };
enum { KL_TICK_MS = 150, KL_INFO_ID = 0x38 };
typedef char kl_words_in_i18n_order[CPL_LANG_EN == 0 && CPL_LANG_DE == 1 && CPL_LANG_FR == 2 && CPL_LANG_IT == 3 && CPL_LANG_ES == 4 &&
                                    CPL_LANG_NL == 5 && CPL_LANG_PT == 6 ? 1 : -1];
static int g_kl_ok = 0, g_kl_track = 0, g_kl_calls = 0, g_kl_songs = 0;
static struct cpl_queue_view g_kl_qv;                  /* .bss */
static const char* g_kl_song[CPL_VIEW_SONGS];
static unsigned g_kl_songs_gen = 0;                    /* the phone's song list as the cluster has it (cpl_queue_view.gen) */
static long g_kl_songs_gen_at = 0, g_kl_list_gen_at = 0;   /* since when the cluster has that content (kl_fresh) */
static int g_kl_songs_off = 0, g_kl_no_songs_told = 0, g_kl_window_told = 0;
typedef char kl_songs_fit_the_rows[CPL_VIEW_SONGS <= KL_ROWS_MOST && CPL_VIEW_RECENTS <= KL_ROWS_MOST ? 1 : -1];
static KlState g_kl_st;                                /* .bss */
static KlOut g_kl_out;                                 /* .bss; kept over a Connect: a list still on the cluster is still to go */
static struct cpl_phone_view g_kl_pv;
static const char* g_kl_rec[CPL_VIEW_RECENTS];
static unsigned g_kl_list_gen = 0;                     /* the phone's list as the cluster has it (cpl_phone_view.recents_gen) */
static unsigned long g_kl_vptr[3] = {0, 0, 0};         /* KIListInfo, KIListContent, KIListPosition */
static int g_kl_why = 0, g_kl_no_list_told = 0;
static unsigned g_kl_id = 0, g_kl_hmi_id = 0;          /* our last list number; HmiMain's when ours went */
static long g_kl_at = 0;
static struct cpl_now_playing g_kl_np;                 /* .bss: zeroed, as cpl_meta_get_now_playing wants it first */
static void klist_install(void* self) {
    g_kl_ok = 0; g_kl_why = 0; g_kl_at = 0; g_kl_no_list_told = 0;
    g_kl_songs_off = 0; g_kl_no_songs_told = 0; g_kl_window_told = 0;
    kl_state_clear(&g_kl_st);
    g_kl_track = file_exists(CPL_TRACKLIST_ON); g_kl_calls = file_exists(CPL_CALLLIST_ON); g_kl_songs = file_exists(CPL_SONGLIST_ON);
    if (!g_kl_track && !g_kl_calls && !g_kl_songs) { clog("cluster lists: off (no tracklist.on, no calllist.on, no songlist.on)"); return; }
    unsigned long lo = self ? (unsigned long)dlsym(self, "_btext") : 0, hi = self ? (unsigned long)dlsym(self, "_fini") : 0;
    static const char* const name[3] = {"_ZTVN17CStbKombiMiscFkts11CKIListInfoE", "_ZTVN17CStbKombiMiscFkts14CKIListContentE",
                                        "_ZTVN17CStbKombiMiscFkts15CKIListPositionE"};
    static const int hud[4] = {HUD_CODE_MAKE, HUD_CODE_ADD16, HUD_CODE_ADD8, HUD_CODE_END};                /* of kHudCode1123S: make, add two bytes, add a byte, end */
    int ok = lo && hi > lo && g_car_ok && g_cc == kCarCode1123S;
    for (unsigned i = 0; ok && i < IBA_N(kKlCode1123S); ++i)
        ok = hud_code_in(kKlCode1123S[i].at, kKlCode1123S[i].bytes, lo, hi) &&
             hud_fnv((const unsigned char*)kKlCode1123S[i].at, kKlCode1123S[i].bytes) == kKlCode1123S[i].fnv;
    for (unsigned i = 0; ok && i < 4; ++i) {
        const HudCode* c = &kHudCode1123S[hud[i]];
        ok = hud_code_in(c->at, c->bytes, lo, hi) && hud_fnv((const unsigned char*)c->at, c->bytes) == c->fnv;
    }
    for (int i = 0; ok && i < 3; ++i) {
        unsigned long* st = (unsigned long*)dlsym(self, name[i]);
        g_kl_vptr[i] = st ? (unsigned long)(st + VTABLE_HEAD_WORDS) : 0;
        ok = st != 0;
    }
    g_kl_ok = ok;
    if (!ok) clog("cluster lists: off: they need the HmiMain their code was read in (B1107-501-1123S)");
    else {
        clog("cluster lists: ready");
        if (g_kl_track) clog("  the playing track with the media keys (tracklist.on)");
        if (g_kl_calls) clog("  calls and the phone's call list (calllist.on)");
        if (g_kl_songs) clog("  the songs of the playing album or playlist with the scroll wheel (songlist.on)");
        if (g_kl_songs && !g_rol_slot[0]) clog("  but the scroll wheel's turn is not CarPlay's (mfl_wheel stock, or its hook is off): the list cannot be opened");
        if (g_kl_songs && !g_rol_slot[1]) clog("  but the scroll wheel's push is not CarPlay's (mfl_wheel_press stock, or its hook is off): no entry can be played");
    }
}
/* Why a list does not go: said when it changes, so once for as long as it lasts. */
static void klist_say(int why) {
    static const char* const t[] = {"", "cluster lists: no stub of the cluster's lists in HmiMain", "cluster lists: no connection to the cluster",
                                    "cluster lists: the cluster has not asked HmiMain for lists", "cluster lists: a list's message did not go",
                                    "cluster lists: HmiMain's list objects are not the ones that were read"};
    if (why == g_kl_why) return;
    g_kl_why = why;
    if (why) clog(t[why]);
}
/* One of the three messages. 1: sent; 0: not; -1: its object is not the one that was read. */
static int klist_msg(char* stub, int at, unsigned long vptr, unsigned fkt, unsigned target, const KlItem* it, unsigned n) {
    char* fn = stub + at;
    if (*(unsigned long*)fn != vptr || *(char**)(fn + 20) != stub) return -1;
    unsigned long m[16] = {0};
    ((void (*)(void*, int))kHudCode1123S[HUD_CODE_MAKE].at)(m, -1);
    int ok = ((int (*)(void*, void*, int))kKlCode1123S[KL_CODE_ADDRESS].at)(fn, m, KL_OP_STATUS);
    unsigned char* h = (unsigned char*)m;
    if (ok && (h[MSG_BLOCK_AT] != KL_FBLOCK || *(unsigned short*)(h + MSG_FKT_AT) != fkt)) {   /* not the function that was read: nothing goes */
        clog_val("cluster lists: off: the list's function has another number", *(unsigned short*)(h + MSG_FKT_AT));
        clog_val("  expected", (int)fkt); clog_val("  in block", h[MSG_BLOCK_AT]);
        g_kl_ok = 0; ok = 0;
    }
    if (ok) *(unsigned short*)(h + MSG_DEVICE_AT) = (unsigned short)target;
    for (unsigned i = 0; ok && i < n; ++i)
        ok = it[i].kind == KL_BYTE ? ((int (*)(void*, unsigned))kHudCode1123S[HUD_CODE_ADD8].at)(m, it[i].v)
           : it[i].kind == KL_WORD ? ((int (*)(void*, unsigned))kHudCode1123S[HUD_CODE_ADD16].at)(m, it[i].v)
           : ((int (*)(void*, const unsigned short*, unsigned))kKlCode1123S[KL_CODE_TEXT].at)(m, it[i].text, KL_TEXT_MOST);
    if (ok) ok = ((int (*)(void*, void*))kKlCode1123S[KL_CODE_SEND].at)(fn, m);
    ((void (*)(void*))kHudCode1123S[HUD_CODE_END].at)(m);
    return ok != 0;
}
/* A list to the cluster: content, position, info, with a new number, as HmiMain sends its own. 1: all three went. */
static int klist_send(const KlList* l) {
    char* stub = (char*)((void* (*)())kKlCode1123S[KL_CODE_STUB].at)();
    if (!stub) { klist_say(1); return 0; }
    char* kp = obc_proxy();
    if (!kp) { klist_say(2); return 0; }
    unsigned target = *(unsigned short*)(kp + 0x38);
    char* content = stub + KL_AT_CONTENT;
    if (*(unsigned long*)content != g_kl_vptr[1] || *(char**)(content + 20) != stub) { klist_say(5); return 0; }
    if (!((int (*)(void*, unsigned))kKlCode1123S[KL_CODE_ASKED].at)(content, target)) { klist_say(3); return 0; }
    KlItem it[KL_ITEMS_MOST];
    unsigned id = kl_next_id(g_kl_id);
    int rc = klist_msg(stub, KL_AT_CONTENT, g_kl_vptr[1], KL_FKT_CONTENT, target, it, kl_content(l, id, it));
    if (rc > 0) rc = klist_msg(stub, KL_AT_POSITION, g_kl_vptr[2], KL_FKT_POSITION, target, it, kl_position(l, id, it));
    if (rc > 0) rc = klist_msg(stub, KL_AT_INFO, g_kl_vptr[0], KL_FKT_INFO, target, it, kl_info(l, id, it));
    g_kl_id = id;
    g_kl_hmi_id = *(unsigned char*)(stub + KL_AT_INFO + KL_INFO_ID);
    klist_say(rc > 0 ? 0 : rc < 0 ? 5 : 4);
    return rc > 0;
}
/* HmiMain has sent a list of its own since ours went. */
static int klist_replaced() {
    char* stub = (char*)((void* (*)())kKlCode1123S[KL_CODE_STUB].at)();
    return stub && *(unsigned char*)(stub + KL_AT_INFO + KL_INFO_ID) != g_kl_hmi_id;
}
static int klist_owes() { return g_kl_ok && g_kl_out.up; }
/* The cluster has to be looked after: a list of ours is on it or has its time running, or the phone has a call (or
 * one has just ended) that a look would show. Asked on the HMI thread and by the poll thread, which wakes the
 * executor: what it reads of g_kl_st and g_kl_out is single numbers. */
static int klist_needs_tick() {
    if (!g_kl_ok) return 0;
    if (g_kl_out.up || kl_needs_tick(&g_kl_st)) return 1;
    if (!g_kl_calls || !g_cp_busy || !g_cp_busy()) return 0;
    struct cpl_phone_view v;                               /* its own: the HMI thread's is g_kl_pv */
    cicplay_phone_view(&v);
    return v.call == CPL_PV_CALL_SENDING || v.call == CPL_PV_CALL_RINGING || v.call == CPL_PV_CALL_CONNECTING || (g_kl_st.ended_known && v.ended != g_kl_st.ended_seen);
}
/* A media key of ours went to the phone: the track shows for a while. */
static void klist_poke() {
    if (!g_kl_ok || !g_kl_track) return;
    kl_ev_media(&g_kl_st, mono_ms());
    g_kl_at = 0;
}
/* The phone's calls and list as libcicplay has them now; 0 without calllist.on or a session. */
static const KlPhone* klist_phone(KlPhone* ph) {
    if (!g_kl_calls || !g_cp_busy || !g_cp_busy()) return 0;
    cicplay_phone_view(&g_kl_pv);
    for (int i = 0; i < CPL_VIEW_RECENTS; ++i) g_kl_rec[i] = g_kl_pv.recent[i];
    ph->call = g_kl_pv.call; ph->direction = g_kl_pv.direction; ph->who = g_kl_pv.who;
    ph->ended = g_kl_pv.ended; ph->ended_who = g_kl_pv.ended_who;
    ph->recents = g_kl_pv.recents; ph->recent = g_kl_rec; ph->gen = g_kl_pv.recents_gen;
    return ph;
}
/* The phone's play queue as libcicplay has it now; 0 without songlist.on or a session. */
static const KlSongs* klist_queue(KlSongs* q) {
    if (!g_kl_songs || !g_cp_busy || !g_cp_busy()) return 0;
    cicplay_queue_view(&g_kl_qv);
    for (int i = 0; i < CPL_VIEW_SONGS; ++i) g_kl_song[i] = g_kl_qv.title[i];
    q->available = g_kl_qv.available; q->index = g_kl_qv.index; q->count = g_kl_qv.count;
    q->start = g_kl_qv.start; q->n = g_kl_qv.n; q->title = g_kl_song; q->gen = g_kl_qv.gen;
    return q;
}
/* The cluster as it is meant to be now: what shows is decided (kl_decide_songs), what to do about it too
 * (kl_out_plan), and what came of it is kept and said (kl_out_done). */
static void klist_run(long now) {
    KlList want;
    KlPhone ph;
    KlSongs q;
    int show = KL_SHOW_NONE;
    kl_closed(&want);
    if (g_cp_busy && g_cp_busy()) {
        if (g_kl_track) cpl_meta_get_now_playing(&g_kl_np);    /* -1: the writer holds it; what was read last stays */
        int np = g_kl_track && g_kl_np.valid;
        show = kl_decide_songs(&g_kl_st, now, g_lang, klist_phone(&ph), klist_queue(&q), np ? g_kl_np.title : "",
                               np ? g_kl_np.artist : "", np && g_kl_np.state == CPL_PLAY_PAUSED, &want);
        /* The song list is closed and its window was moved for it: the phone places the window again. */
        if (kl_songs_release(&g_kl_st, now) && g_cp_input) g_cp_input(CICPLAY_IN_QUEUE_WINDOW, -1, 0);
    } else kl_state_clear(&g_kl_st);
    int had_list = kl_out_list_seen(&g_kl_out), had_songs = kl_out_songs_seen(&g_kl_out);
    int plan = kl_out_plan(&g_kl_out, show, &want, g_kl_out.up && klist_replaced());
    /* The same rows from another list of the phone's (texts that differ past what a row shows): sent again, so that
     * what the cluster has is known to be that list. */
    if (plan == KL_DO_NOTHING && ((show == KL_SHOW_SONGS && had_songs && g_kl_qv.gen != g_kl_songs_gen) ||
                                  (show == KL_SHOW_LIST && had_list && g_kl_pv.recents_gen != g_kl_list_gen))) plan = KL_DO_SEND;
    int ok = plan == KL_DO_SEND || plan == KL_DO_CLOSE ? klist_send(&want) : 1;     /* without a list to show, want is the closed one */
    /* Which of the phone's lists the cluster has, and since when: a list that has only just come there is not chosen
     * from (kl_fresh). A list sent again with another focus alone is the same content. */
    if (plan == KL_DO_SEND && ok && show == KL_SHOW_LIST && (!had_list || g_kl_pv.recents_gen != g_kl_list_gen)) {
        g_kl_list_gen = g_kl_pv.recents_gen; g_kl_list_gen_at = now;
    }
    if (plan == KL_DO_SEND && ok && show == KL_SHOW_SONGS && (!had_songs || g_kl_qv.gen != g_kl_songs_gen)) {
        g_kl_songs_gen = g_kl_qv.gen; g_kl_songs_gen_at = now;
    }
    if (plan == KL_DO_SEND && !ok && show == KL_SHOW_SONGS && !g_kl_songs_off) {
        g_kl_songs_off = 1;                                /* the wheel is not taken for a list that does not go */
        clog("cluster lists: the song list does not go to the cluster: off until the next Connect, the wheel is as it was");
    }
    switch (kl_out_done(&g_kl_out, plan, ok, show, &want, &g_kl_st)) {
    case KL_SAY_SHOWN:
        clog(show == KL_SHOW_TRACK ? "cluster lists: the playing track shown" : show == KL_SHOW_CALL ? "cluster lists: a call shown"
             : show == KL_SHOW_ENDED ? "cluster lists: a call's end shown"
             : show == KL_SHOW_SONGS ? "cluster lists: the songs of what plays shown" : "cluster lists: the phone's call list shown");
        break;
    case KL_SAY_AGAIN: clog("cluster lists: sent again after a list of HmiMain's"); break;
    case KL_SAY_TAKEN_AWAY: clog("cluster lists: list taken away"); break;
    case KL_SAY_FORGOT: clog("cluster lists: over; HmiMain's own list is there"); break;
    case KL_SAY_LOST: clog("cluster lists: given up for this time: HmiMain keeps sending a list of its own"); break;
    case KL_SAY_CLOSE_GAVE_UP: clog("cluster lists: the list could not be taken away; given up"); break;
    case KL_SAY_LIST_NOT_SHOWN: clog(show == KL_SHOW_SONGS ? "cluster lists: the song list could not be shown; closed" : "cluster lists: the phone's call list could not be shown; closed"); break;
    default: break;
    }
}
static void klist_dial() {
    int rc = g_cp_input ? g_cp_input(CICPLAY_IN_DIAL, kl_dial_place(&g_kl_st), (int)g_kl_list_gen) : -1;
    clog_val("cluster lists: the phone asked to call the row in focus, rc", rc);
}
/* The call list is open and on the cluster: only then are the wheel and the telephone key its. */
static int klist_list_seen(long now) { return kl_list_open(&g_kl_st, now) && kl_out_list_seen(&g_kl_out); }
/* The telephone key, pressed without a call the car knows of. 1: it called a row, nothing else is to happen. */
static int klist_tel() {
    if (!g_kl_ok || !g_kl_calls) return 0;
    long now = mono_ms();
    klist_run(now);                                        /* the cluster as it is meant to be, before the key counts */
    if (!klist_list_seen(now)) kl_list_close(&g_kl_st);    /* a list that is not on the cluster is not open */
    else if (kl_fresh(now, g_kl_list_gen_at)) return 1;    /* it has only just come there: this press chooses nothing */
    KlPhone ph;
    const KlPhone* p = klist_phone(&ph);
    int ev = kl_ev_tel(&g_kl_st, now, p);
    if (ev == KL_EV_DIAL) klist_dial();
    if (ev == KL_EV_NOT_OURS && p && !p->call && !g_kl_no_list_told) {
        g_kl_no_list_told = 1;
        clog_val("cluster lists: the telephone key: no call list from the phone to open; rows", p->recents);
    }
    klist_run(now);                                        /* a list that does not go is closed there, and said */
    if (ev == KL_EV_OPENED && klist_list_seen(now)) clog("cluster lists: the telephone key opened the phone's call list");
    return ev == KL_EV_DIAL;
}
/* While the call list is open and on the cluster the scroll wheel is its. */
static int klist_wheel_open() {
    return g_kl_ok && g_kl_calls && g_cp_busy && g_cp_busy() && klist_list_seen(mono_ms());
}
static void klist_wheel(int step, int push) {
    long now = mono_ms();
    klist_run(now);
    if (!klist_list_seen(now)) return;
    if (push && kl_fresh(now, g_kl_list_gen_at)) return;   /* it has only just come there: this push chooses nothing */
    KlPhone ph;
    if (kl_ev_wheel(&g_kl_st, now, step, push, klist_phone(&ph)) == KL_EV_DIAL) klist_dial();
    klist_run(now);
}
/* The song list and the scroll wheel. A turn is the list's while the list is open and on the cluster, and also to
 * open it: when the phone has a list and CarPlay's sound is the source (src: roller_source_ok). A push is the list's
 * only while it is open and on the cluster. With another source, or a call or Siri, an open list is closed. */
static int klist_songs_take(int push, int src) {
    if (!g_kl_ok || !g_kl_songs || g_kl_songs_off || !g_cp_busy || !g_cp_busy()) return 0;
    long now = mono_ms();
    int seen = kl_songs_open(&g_kl_st, now) && kl_out_songs_seen(&g_kl_out);
    if (seen && !src) { kl_songs_close(&g_kl_st); g_kl_at = 0; return 0; }
    if (seen) return 1;
    if (push || !src) return 0;
    KlSongs q;
    const KlSongs* p = klist_queue(&q);
    if (kl_songs_ready(p)) return 1;
    if (!g_kl_no_songs_told) {                             /* said once: why the wheel still skips */
        g_kl_no_songs_told = 1;
        clog_val("cluster lists: no song list from the phone, the wheel is as it was; the phone's \"a list is there\"", p ? p->available : -1);
        clog_val("  entries it sent", p ? p->n : 0); clog_val("  the playing entry's place told", p && p->index >= 0);
    }
    return 0;
}
/* A turn's step or a short push for the song list. 1: it was the list's; 0: it was not (the list is not on the
 * cluster, or cannot be): the wheel is as it was. */
static int klist_songs_wheel(int step, int push) {
    long now = mono_ms();
    klist_run(now);                                        /* the cluster as it is meant to be, before the wheel counts */
    if (!(kl_songs_open(&g_kl_st, now) && kl_out_songs_seen(&g_kl_out))) kl_songs_close(&g_kl_st);   /* not on the cluster: not open */
    else if (push && kl_fresh(now, g_kl_songs_gen_at)) return 1;   /* its entries have only just come there: this push plays nothing */
    KlSongs q;
    int ev = kl_ev_songs(&g_kl_st, now, step, push, klist_queue(&q));
    if (ev == KL_EV_NOT_OURS) return 0;
    if (ev == KL_EV_DIAL) {
        int rc = g_cp_input ? g_cp_input(CICPLAY_IN_QUEUE_JUMP, kl_dial_place(&g_kl_st), (int)g_kl_songs_gen) : -1;
        clog_val("cluster lists: the phone asked to play the entry in focus, rc", rc);
        klist_run(now);
        return 1;
    }
    long window = kl_take_window(&g_kl_st);
    if (window >= 0) {
        int rc = g_cp_input ? g_cp_input(CICPLAY_IN_QUEUE_WINDOW, (int)window, 0) : -1;
        if (rc != 0 && !g_kl_window_told) { g_kl_window_told = 1; clog_val("cluster lists: the next part of the song list could not be asked for, rc", rc); }
    }
    klist_run(now);                                        /* a list that does not go is closed there, and said */
    if (kl_songs_open(&g_kl_st, now) && kl_out_songs_seen(&g_kl_out)) return 1;
    kl_songs_close(&g_kl_st);                              /* something else shows, or it did not go: not the list's */
    return 0;
}
static void klist_tick(long now) {
    if (!g_kl_ok) return;
    int busy = g_cp_busy && g_cp_busy();
    if (g_kl_at && now - g_kl_at < KL_TICK_MS && (busy || !g_kl_out.up)) return;  /* at once when the session is over */
    g_kl_at = now ? now : 1;
    klist_run(now);
}

