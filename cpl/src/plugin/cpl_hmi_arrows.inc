/* cpl_hmi_arrows.inc: the phone's turn arrows, road, lanes and distance bar in the instrument cluster.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---- the phone's guidance in the instrument cluster: arrows, road, distance, lanes, bar ---- */
/* hud_arrow.h. Sent through HmiMain's own proxy of the cluster's drawing terminal (CPxyHUD_Terminal, FBlock 0x82, which
 * HmiMain uses for the HUD's settings): a message is made and addressed as its setters do, then gets our function number.
 * Operation 6 (start with result), whose sender handle is the area's number: that is how BMW's navigation here sends it
 * (CicHighEceUsaSecond, SetVisibility at 0x089e70c4) and how the cluster finds the area. HmiMain knows no
 * such functions: their answers end in its "unknown function" entry (vtable entry 11), which is wrapped only to count
 * them for the log. BMW's navigation draws from another process into the same areas and goes first: nothing is sent
 * while HmiMain says its guidance is on (CRG_GuidanceActive), or as long as that is not known.
 * Only with CPLSET/arrows.on, only in the build whose code was read (fingerprints), only on the HMI thread. */
enum { HUD_CODE_PROXY, HUD_CODE_MAKE, HUD_CODE_ADDRESS, HUD_CODE_ADD16, HUD_CODE_ADD8, HUD_CODE_SEND, HUD_CODE_END,
       HUD_CODE_IN, HUD_CODE_NAV, HUD_CODE_GATE, HUD_CODE_CHANNEL_OPEN, HUD_CODE_CHANNEL_WRITE };   /* kHudCode's rows */
static const HudCode kHudCode1123B[] = {
    {0x08ce691cUL, 0x3a, 0xf3ddadc0u},    /* the proxy, 0 if there is none */
    {0x08d1e904UL, 0x2a, 0x8bc69e75u},    /* message: make */
    {0x08d1a3a8UL, 0xc2, 0xa4112d55u},    /*          address */
    {0x08d1df84UL, 0x20, 0x86584b49u},    /*          add 16 bits */
    {0x08d1de34UL, 0x20, 0x16478591u},    /*          add 8 bits */
    {0x08d1a490UL, 0xa6, 0xe98ef3e2u},    /*          send */
    {0x0820cac0UL, 0x14, 0xed2848d2u},    /*          end */
    {0x08d15dccUL, 0xe8, 0xed3900e7u},    /* a message comes in: entry 11 is called with it in r11 */
    {0x08c103ccUL, 0x3a, 0xc10c1b1eu},    /* the navigation's proxy, as BMW's menus get it; 0 if there is none */
    {0x08d08108UL, 0x3ac, 0xf7330806u},   /* CSvcPlatformHB: a MOST message to the gateway (vtable entry 18) */
    {0x08d07060UL, 0x52, 0xd9eec5fau},    /* the gateway's channel: open? */
    {0x08d070bcUL, 0x90, 0x0e9fcb70u},    /*                        write */
};
/* The same code in B1107-501-1123S Build 46 (F30 HmiMain, read in Ghidra): every entry has the 1123B bytes at its own
 * address but CSvcPlatformHB's (entry 9: same size and work, other bytes; its 1123S decompilation was compared). */
static const HudCode kHudCode1123S[] = {
    {0x08ce7ce4UL, 0x3a, 0xf3ddadc0u},
    {0x08d1fcccUL, 0x2a, 0x8bc69e75u},
    {0x08d1b770UL, 0xc2, 0xa4112d55u},
    {0x08d1f34cUL, 0x20, 0x86584b49u},
    {0x08d1f1fcUL, 0x20, 0x16478591u},
    {0x08d1b858UL, 0xa6, 0xe98ef3e2u},
    {0x0820cc80UL, 0x14, 0xed2848d2u},
    {0x08d17194UL, 0xe8, 0xed3900e7u},
    {0x08c11640UL, 0x3a, 0xc10c1b1eu},
    {0x08d094d0UL, 0x3ac, 0x6d1ef3c3u},
    {0x08d08428UL, 0x52, 0xd9eec5fau},
    {0x08d08484UL, 0x90, 0x0e9fcb70u},
};
/* A build: its code, what HUD_Terminal's vtable entry 11 holds there before it is wrapped, and where CSvcPlatformHB keeps
 * HmiMain's own address. Entry 9 puts that address into bytes 4-5 of the gateway's header for an operation below 9 (a
 * command), the device's only for a report; 0 where it was not read, and the device's is sent as before (1123B). */
struct HudBuild { const char* name; const HudCode* code; unsigned n; unsigned long unknown; unsigned own_at; };
static const HudBuild kHudBuilds[] = {
    {"B1107-501-1123B", kHudCode1123B, IBA_N(kHudCode1123B), 0x08d0c960UL, 0},
    {"B1107-501-1123S", kHudCode1123S, IBA_N(kHudCode1123S), 0x08d0dd28UL, 0x8f0},   /* 0x08d094d0; set to 0xffff by 0x08d088fc */
};
static const HudCode* g_hud_code = 0;              /* the running build's, once hud_install found it */
static unsigned g_hud_own_at = 0;                  /* its HudBuild::own_at */
static volatile unsigned g_hud_gate_addr = 0, g_hud_gate_dev = 0;   /* the first header's address and the device, for the log */
/* The dispatcher (entry 7) calls entry 11 with jsr at +0x38: it returns to +0x3c. Only a call from there has the
 * message in r11; any other caller's r11 is not looked at. */
enum { HUD_DISPATCH_RET = 0x3c };
/* HUD_Terminal's "unknown function" entry (11), CSvcPlatformHB's message to the gateway (entry 18); operations from 9 on
 * are reports, below 9 commands (entry 9 of kHudCode). */
enum { HUD_SLOT_UNKNOWN = 11, HUD_GATE_SLOT = 18, HUD_OP_REPORT = 9 };
static unsigned long g_hud_dispatch_ret = 0;
enum { HUD_PROXY_FN = 1736, HUD_NAV_ACTIVE = 5312, HUD_PER_TICK = 14 };
static volatile int g_hud_ok = 0;                  /* code checked, areas found, switch on */
static unsigned long g_hud_vptr = 0, g_hud_nav_vptr = 0;
static HudQueue g_hud_q;
static int g_hud_shown = 0, g_hud_why = -1, g_hud_logged = 0;
static unsigned g_hud_buf = 0; static int g_hud_kind = -1, g_hud_deg = 0;
static char g_hud_dist[8] = {1, 0}, g_hud_unit[4] = {1, 0};   /* {1}: nothing sent yet, so the first text always goes out */
/* dirty: something of ours may be on the cluster (set when a frame is begun, cleared when its hud_end is out or BMW's
 * guidance takes the areas). hud_forget() keeps it, so an arrow left behind by a channel that went away, a send that
 * failed or a state that was not known for a moment is still taken off: at the next tick that can send, or at the next
 * Connect. ending: the queue holds that hud_end. fail: ticks in a row that could not send the command at the head. */
static int g_hud_dirty = 0, g_hud_ending = 0, g_hud_fail = 0;
enum { HUD_SEND_TRIES = 8 };                       /* 2 s of ticks before the arrows are given up until the next Connect */
static unsigned short g_hud_road[HUD_STREET_MAX]; static int g_hud_road_n = -1;   /* the road on show, -1 none sent */
/* The cluster's answer to the road's text, for the log: its first bytes (the area's number, then what the cluster says of
 * the text; BMW's navigation reads from it how many characters did not fit). A message's data is a CHmiBufferStream at
 * +12: vptr, data, size, room (0x08d64c78 in 1123S). */
static unsigned long g_hud_stream_vptr = 0;
static unsigned char g_hud_street_ans[6]; static volatile unsigned g_hud_street_ans_n = 0, g_hud_street_ans_op = 0, g_hud_street_seq = 0;
static void hud_street_answer(const unsigned char* msg, unsigned op) {
    const unsigned long* st = (const unsigned long*)(msg + MSG_STREAM_AT);
    const unsigned char* d = (const unsigned char*)st[1];
    unsigned size = (unsigned)st[2], room = (unsigned)st[3];
    if (!g_hud_stream_vptr || st[0] != g_hud_stream_vptr || !d || size < 2 || size > room || size > 4096) return;
    if (!HUD_STREET || d[0] || d[1] != HUD_STREET) return;
    unsigned n = size < sizeof g_hud_street_ans ? size : (unsigned)sizeof g_hud_street_ans;
    for (unsigned i = 0; i < n; ++i) g_hud_street_ans[i] = d[i];
    g_hud_street_ans_n = n; g_hud_street_ans_op = op; g_hud_street_seq = g_hud_street_seq + 1;
}
static unsigned long* g_hud_slot = 0; static unsigned long g_hud_orig = 0;
static volatile unsigned g_hud_sent = 0, g_hud_good = 0, g_hud_bad = 0;
static volatile unsigned g_hud_bad_fkt = 0, g_hud_bad_op = 0;
typedef int (*HudUnknown)(void*, unsigned);
extern "C" int cpl_hud_answer(void* self, unsigned fkt, const unsigned char* msg, unsigned long ret) {
    if (ret != g_hud_dispatch_ret || !g_hud_dispatch_ret) msg = 0;
    if (msg && *(const unsigned short*)(msg + MSG_FKT_AT) == fkt && hud_is_drawing(HUD_FBLOCK, fkt, HUD_OP_START_RESULT)) {   /* ours only */
        unsigned op = msg[MSG_OP_AT];
        if (fkt == HUD_FKT_TEXT) hud_street_answer(msg, op);
        if (op == 0x0d || op == MSG_OP_STATUS) g_hud_good = g_hud_good + 1;
        else { g_hud_bad = g_hud_bad + 1; g_hud_bad_fkt = fkt; g_hud_bad_op = op; }
        return 1;                                  /* known: HmiMain makes no error of it */
    }
    return ((HudUnknown)g_hud_orig)(self, fkt);
}
#if defined(__SH4__) || defined(__sh__)
/* The dispatcher keeps the message in r11 (checked by fingerprint): pass it on as the third argument, and the return
 * address as the fourth, so that cpl_hud_answer uses r11 only when the dispatcher called. PR is not touched (braf). */
extern "C" int cpl_hud_unknown(void*, unsigned);
__asm__(".text\n\t.align 2\n\t.globl cpl_hud_unknown\n\t.type cpl_hud_unknown,@function\n"
        "cpl_hud_unknown:\n\tsts pr,r7\n\tmov.l 1f,r0\n\tbraf r0\n\tmov r11,r6\n"
        "\t.align 2\n1:\t.long cpl_hud_answer-cpl_hud_unknown-8\n");
#else
extern "C" int cpl_hud_unknown(void* self, unsigned fkt) { return cpl_hud_answer(self, fkt, 0, 0); }
#endif
/* ---- the gateway: our drawing commands sent with the area kept ---- */
/* Every MOST message of HmiMain comes by here, on its way to the gateway and under the caller's lock. Only our drawing
 * commands are sent by us, with the area kept (hud_gate_message); all others go on as they were. */
enum { HUD_GATE_CHANNEL = 2320 };                  /* the channel, in CSvcPlatformHB */
typedef int (*HudGate)(void*, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, unsigned, const unsigned char*);
static unsigned long* g_hud_gate_slot = 0; static unsigned long g_hud_gate_orig = 0;
static volatile unsigned g_hud_kept = 0, g_hud_lost = 0;
extern "C" int cpl_hud_gate(void* self, unsigned own, unsigned device, unsigned block, unsigned instance, unsigned fkt, unsigned op,
                            unsigned len, const unsigned char* data) {
    if (hud_is_drawing(block & 255, fkt & 0xffff, op)) {
        unsigned char m[HUD_GATE_BYTES];
        char* channel = (char*)self + HUD_GATE_CHANNEL;
        /* As entry 9 does: a command (operation below 9) has HmiMain's own address there. Its byte 11, 1 if the function
         * is not one of the twelve of 0x08d088fc (FBlocks CA, E7, CF, ED, 24), is 1 for all of ours. */
        unsigned addr = g_hud_own_at && op < HUD_OP_REPORT ? *(const unsigned short*)((const char*)self + g_hud_own_at) : device & 0xffff;
        if (!g_hud_gate_dev) { g_hud_gate_addr = addr; g_hud_gate_dev = (device & 0xffff) | 0x10000; }
        unsigned n = hud_gate_message(m, addr, block & 255, instance & 255, fkt & 0xffff, op, data, len);
        int ok = n && ((int (*)(void*))g_hud_code[HUD_CODE_CHANNEL_OPEN].at)(channel) &&
                 ((int (*)(void*, const void*, unsigned))g_hud_code[HUD_CODE_CHANNEL_WRITE].at)(channel, m, n);
        if (ok) g_hud_kept = g_hud_kept + 1; else g_hud_lost = g_hud_lost + 1;
        return ok;
    }
    return ((HudGate)g_hud_gate_orig)(self, own, device, block, instance, fkt, op, len, data);
}
static void hud_log(int why) {
    static const char* const t[] = {"drawing", "no guidance from the phone", "BMW's navigation guides: ours steps aside",
                                    "BMW's guidance state not known yet", "no channel to the cluster", "channel not connected"};
    if (why == g_hud_why) return;
    g_hud_why = why;
    clog("cluster arrows:"); clog(t[why]);
}
/* HmiMain's proxy if it can send, else 0. */
static char* hud_proxy(int say = 1) {
    char* p = (char*)((void* (*)(int))g_hud_code[HUD_CODE_PROXY].at)(0);
    if (!p || *(unsigned long*)p != g_hud_vptr) { if (say) hud_log(4); return 0; }
    char* fn = p + HUD_PROXY_FN;
    if (*(char**)(fn + 20) != p || *(int*)(p + PROXY_STATE_AT) != PROXY_CONNECTED || !*(void**)(p + PROXY_LINK_AT)) { if (say) hud_log(5); return 0; }
    return fn;
}
static HudAddress g_hud_bmw_at;                    /* BMW's navigation's address of the cluster */
static int hud_send(char* fn, const HudCmd* c) {
    unsigned long m[16] = {0};
    ((void (*)(void*, int))g_hud_code[HUD_CODE_MAKE].at)(m, -1);
    int ok = ((int (*)(void*, void*, int))g_hud_code[HUD_CODE_ADDRESS].at)(fn, m, HUD_OP_START_RESULT);
    unsigned char* h = (unsigned char*)m;
    if (g_logs && !g_hud_logged) {
        g_hud_logged = 1;
        char t[120]; unsigned n = put_str(t, 0, "cluster arrows: channel device="); n = put_hex(t, n, *(unsigned short*)(h + MSG_DEVICE_AT));
        n = put_str(t, n, " block="); n = put_int(t, n, h[MSG_BLOCK_AT]); n = put_str(t, n, "."); n = put_int(t, n, h[MSG_INSTANCE_AT]);
        n = put_str(t, n, " addressed="); n = put_int(t, n, ok); t[n] = 0; clog(t);
    }
    if (ok && h[MSG_BLOCK_AT] == HUD_FBLOCK) {
        if (g_hud_bmw_at.known && h[MSG_INSTANCE_AT] != g_hud_bmw_at.instance) {     /* as BMW's navigation says it */
            static int told = 0;
            if (!told) { told = 1; clog_val("cluster arrows: BMW's instance used instead of", h[MSG_INSTANCE_AT]); }
            h[MSG_INSTANCE_AT] = (unsigned char)g_hud_bmw_at.instance;
        }
        *(unsigned short*)(h + MSG_FKT_AT) = c->fkt;
        ok = ((int (*)(void*, unsigned))g_hud_code[HUD_CODE_ADD16].at)(m, (unsigned)c->b[0] << 8 | c->b[1]);      /* the area */
        for (int i = 2; ok && i < c->len; ++i) ok = ((int (*)(void*, unsigned))g_hud_code[HUD_CODE_ADD8].at)(m, c->b[i]);
        if (ok) ok = ((int (*)(void*, void*))g_hud_code[HUD_CODE_SEND].at)(fn, m);
        if (ok) g_hud_sent = g_hud_sent + 1;
    } else ok = 0;
    ((void (*)(void*))g_hud_code[HUD_CODE_END].at)(m);
    return ok;
}
/* BMW's own guidance: 1 on, 0 off, -1 not known. Asked of the navigation BMW's menus use, and of the one the GPS data
 * comes from if that is another: on in either is on. */
static int hud_bmw() {
    static int told = 0;
    void* nav[2] = {((void* (*)(int))g_hud_code[HUD_CODE_NAV].at)(0), g_nav_obj};
    int state = -1, seen = 0;
    for (int i = 0; i < 2; ++i) {
        if (!nav[i] || (i && nav[1] == nav[0])) continue;
        char* a = (char*)nav[i] + HUD_NAV_ACTIVE;
        seen |= 1 << (4 * i);
        if (*(unsigned long*)a != g_hud_nav_vptr) continue;
        seen |= 2 << (4 * i);
        if (!((int (*)(void*))iba_a(kIbaPropValid))(a)) continue;
        seen |= 4 << (4 * i);
        if (*(int*)(a + PROP_DATA_STD)) return 1;
        state = 0;
    }
    if (g_logs && told != seen + 1) {                      /* per navigation: 1 found, 2 recognised, 4 has a value */
        told = seen + 1;
        char b[80]; unsigned n = put_str(b, 0, "cluster arrows: BMW's guidance flag, seen="); n = put_hex(b, n, (unsigned long)seen); b[n] = 0; clog(b);
    }
    return state;
}
/* Once per Connect with CPLSET/arrowtest.on, when the channel is ready and nobody guides: a left arrow with "2" in frame 2 for
 * 12 s, then a right arrow with "1" in frame 1. Which of them is seen tells which frame this cluster shows. Then for 20 s
 * the colour chart (hud_chart) in place of the arrow, in frame 1 if the cluster has it: what its colour numbers are. */
enum { HUD_TEST_MS = 12000, HUD_CHART_MS = 20000, HUD_METRES_WAIT_MS = 1500 };
static HudAreas g_hud_own, g_hud_frames[2];        /* the frame for the guidance; both as read */
/* The lanes (hud_arrow.h), with CPLSET/lanes.on: BMW's two lane areas as its navigation has their numbers, used only
 * while the guidance is in frame 1, whose they are (BMW takes its lanes away in frame 2: actRemoveLG, 0x089c6628); the
 * one on show, and the number of the picture in it. */
static int g_hud_lanes = 0;
static int g_hud_junction = 0;                     /* CPLSET/junction.on: the junction's other roads with the turn */
static int g_hud_bars = 0;                         /* CPLSET/bar.on: BMW's distance bar */
static unsigned g_hud_bar_id = 0;                  /* its area, 0: this cluster made none, or not in the frame in use */
static int g_hud_bar = -1;                         /* how full it is on show, -1: not on show */
static HudBar g_hud_bar_run = {0, 0};              /* how it is counted (hud_bar_step) */
static int g_hud_bar_new = 0;                      /* another maneuver's picture since the bar was counted: it begins anew */
static unsigned g_hud_roads_sig = 0;               /* the roads in the picture on show (hud_roads_sig), 0 none */
static int g_hud_two = 0;                          /* the frame goes by how far the maneuver is (hud_near) */
static unsigned g_hud_lane_id[2] = {0, 0}, g_hud_lane_on = 0, g_hud_lane_sig = 0;
static HudLaneBox g_hud_lane_box = HUD_LANE_BOX;
static HudLaneBox g_hud_lane_base = HUD_LANE_BOX;  /* that box in the cluster's own display: BMW's place for the lanes, or lanes.txt's */
static int g_hud_lane_user = 0;                    /* it is lanes.txt's: used as it is, whatever the display */
static HudDisplay g_hud_disp = {HUD_SEL_KOMBI, 0};             /* the display BMW's navigation draws for, as the pictures are made (hud_shape) */
static volatile int g_hud_disp_seen = -1;          /* as last read in BMW's navigation (hud_display_pack), -1: not read */
static volatile int g_hud_watch = 0;               /* a session is on: keep reading it (hud_watch_thread) */
static int g_hud_disp_w = 0, g_hud_disp_h = 0;     /* the display of BMW's drawer; 0: not read, the pictures do not go by it */
static int g_hud_frame_own = 1;                    /* which frame g_hud_own is */
static int g_hud_redraw = 0;                       /* the picture on show is to be drawn again: its place has changed */
static int g_hud_reshape = 0;                      /* a Connect since the places were made: made again in the tick, look or no look */
static int g_hud_test = 0;                         /* 0 none, 1 to do, 2 on */
enum { HUD_TEST_TO_DO = 1, HUD_TEST_ON = 2, HUD_TEST_WAIT_MS = 60000 /* the channel not free for a minute: no test */ };
static long g_hud_test_at = 0;
static long g_hud_first_at = 0;                    /* the first command of this Connect; -1 looked at */
static void hud_forget() { g_hud_bar = -1; g_hud_bar_run.range = 0; g_hud_bar_new = 0; g_hud_redraw = 0; g_hud_lane_on = 0; g_hud_lane_sig = 0; g_hud_q.n = 0; g_hud_shown = 0; g_hud_kind = -1; g_hud_dist[0] = g_hud_unit[0] = 1; g_hud_dist[1] = g_hud_unit[1] = 0; g_hud_road_n = -1; g_hud_ending = 0; }
/* The pictures' places by the display BMW's navigation draws for (hud_arrow.h, hud_display_from): the full frame's box,
 * the small picture's spot and the lanes' box. At the look (on its thread, while the tick waits for it) and in the tick
 * when the display in use has changed during a session. */
static void hud_shape(HudDisplay d) {
    HudShape s = hud_shape_for(d, g_hud_disp_w, g_hud_disp_h, g_hud_lane_base, g_hud_lane_user);
    g_hud_disp = d;
    if (s.half && g_hud_frames[0].area) {
        HudAreas& f = g_hud_frames[0];
        f.cx = s.cx; f.cy = s.cy; f.half = s.half; f.grow = 1;
        if (g_hud_frame_own == 1) { g_hud_own.cx = f.cx; g_hud_own.cy = f.cy; g_hud_own.half = f.half; g_hud_own.grow = 1; }
        if (g_hud_at.area == f.area) { g_hud_at.cx = f.cx; g_hud_at.cy = f.cy; g_hud_at.half = f.half; g_hud_at.grow = 1; }
    }
    g_hud_small = s.small;
    g_hud_lane_box = s.lanes;
}
static void hud_shape_log(const char* when) {
    if (!g_logs) return;
    static const char* const kFor[3] = {"the cluster's own display", "a head-up display", "a head-up display with L7"};
    char t[360]; unsigned n = put_str(t, 0, "cluster arrows: "); n = put_str(t, n, when);
    n = put_str(t, n, " display in use="); n = put_int(t, n, g_hud_disp.sel);
    n = put_str(t, n, " (2: the cluster's own, else a head-up display) L7="); n = put_int(t, n, g_hud_disp.l7);
    n = put_str(t, n, "; symbols as for "); n = put_str(t, n, kFor[hud_symbols_for(g_hud_disp)]);
    n = put_str(t, n, ", junction and lanes as for "); n = put_str(t, n, kFor[hud_junction_for(g_hud_disp)]); t[n] = 0; clog(t);
    n = put_str(t, 0, "cluster arrows: ");
    if (g_hud_disp_w) {
        n = put_str(t, n, "the full frame's picture around "); n = put_int(t, n, g_hud_frames[0].cx); t[n++] = ','; n = put_int(t, n, g_hud_frames[0].cy);
        n = put_str(t, n, " half its size "); n = put_int(t, n, g_hud_frames[0].half);
        n = put_str(t, n, "; the small one around "); n = put_int(t, n, g_hud_small.cx); t[n++] = ','; n = put_int(t, n, g_hud_small.cy);
        n = put_str(t, n, " half "); n = put_int(t, n, g_hud_small.half); n = put_str(t, n, "; ");
    } else n = put_str(t, n, "BMW's display was not read, the pictures do not go by it; ");
    n = put_str(t, n, g_hud_lane_user ? "the lanes' box is lanes.txt's " : "the lanes' box ");
    n = put_int(t, n, g_hud_lane_box.x); t[n++] = ' '; n = put_int(t, n, g_hud_lane_box.y); t[n++] = ' ';
    n = put_int(t, n, g_hud_lane_box.w); t[n++] = ' '; n = put_int(t, n, g_hud_lane_box.h); t[n] = 0; clog(t);
}
static int hud_needs_tick() {
    struct cpl_guidance g;
    return g_hud_ok && (g_hud_shown || g_hud_q.n || g_hud_test || g_hud_dirty || (cicplay_guidance(&g) && g.active));
}
/* ---- the cluster's areas, read in BMW's navigation (another process) ---- */
/* The areas' numbers, from the memory of BMW's navigation (another process): only read, once per Connect, on a thread of
 * its own. 0 not looked yet, 1 looking, 2 done. The object's place is kept for the next Connect. */
static volatile int g_hud_look = 0;
enum { HUD_LOOK_RUNNING = 1, HUD_LOOK_DONE = 2 };
static int g_hud_nav_pid = 0; static unsigned long g_hud_nav_at = 0;
static int hud_peek(int fd, unsigned long at, void* to, unsigned n) {
    return lseek(fd, (long)at, SEEK_SET) == (long)at ? read(fd, to, n) : -1;
}
/* Where the look for BMW's object begins (hud_arrow.h hud_scan_*), if not where it usually is: the address it was last
 * found at when that was far from where the look began, 8 hex digits. Written here, as dark_save writes: beside the old
 * one first. Only a place to begin: what is found there is checked as ever. No installer touches it. */
#define CPL_HUD_SCAN_TXT CPL_DIR "/hudscan.txt"
static int hud_scan_save(unsigned long at) {
    char w[10]; unsigned n = put_hex(w, 0, at); w[n++] = '\n';
    int f = open(CPL_HUD_SCAN_TXT ".new", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (f < 0) return 0;
    int ok = write(f, w, n) == (int)n; fsync(f); close(f);
    return ok && rename(CPL_HUD_SCAN_TXT ".new", CPL_HUD_SCAN_TXT) == 0;
}
static int hud_open_as(int pid) {
    char p[32]; unsigned n = put_str(p, 0, "/proc/"); n = put_int(p, n, pid); n = put_str(p, n, "/as"); p[n] = 0;
    return open(p, O_RDONLY);
}
/* The state BMW's navigation keeps of the cluster (what is on show, the display's role): from +2812 on. Its error counters
 * (+2978...: create, show, switch, text, polygon, bar, add to frame; +2977 how often it set everything up again after more
 * than four of a kind) tell whether the cluster refused something. */
static void hud_state_log(const char* when, const unsigned char* o) {
    {
        static const char* const k[8] = {" set up again=", " create=", " show=", " switch=", " text=", " polygon=", " bar=", " add="};
        char t[200]; unsigned n = put_str(t, 0, "cluster arrows: errors BMW counted "); n = put_str(t, n, when); n = put_str(t, n, ":");
        for (int i = 0; i < 8; ++i) { n = put_str(t, n, k[i]); n = put_int(t, n, o[HUDR_ERRORS + i]); }
        t[n] = 0; clog(t);
    }
    for (int at = HUDR_STATE; at < HUDR_BYTES; at += 96) {
        char t[400]; unsigned n = put_str(t, 0, "cluster arrows: BMW's state "); n = put_str(t, n, when); n = put_str(t, n, " +"); n = put_int(t, n, at); t[n++] = ':';
        int any = 0;
        for (int k = at; k < at + 96 && k + 4 <= HUDR_BYTES; k += 4) { unsigned v = hud_word(o + k); t[n++] = ' '; if (v < 100000) n = put_int(t, n, (int)v); else n = put_hex(t, n, v); any |= v != 0; }
        t[n] = 0; if (any) clog(t);
    }
}
static const unsigned long kHudNavMarkAt = 0x089cda2cUL;   /* code[8] below: this program, this build */
static void* hud_look_thread(void*) {
    static unsigned char block[16384], o[HUDR_BYTES];
    static const unsigned char code[8] = {0x86, 0x2f, 0x53, 0x68, 0x96, 0x2f, 0x63, 0x69};   /* at 0x089cda2c: this program, this build */
    int fd = -1, found = 0, kept = 0, opened = 0; long t0 = mono_ms(), t_found = 0; unsigned long read_kb = 0;
    if (g_hud_nav_pid) {
        fd = hud_open_as(g_hud_nav_pid);
        found = fd >= 0 && g_hud_nav_at && hud_peek(fd, g_hud_nav_at, o, sizeof o) == (int)sizeof o && hud_is_renderer(o);
        if (!found) { if (fd >= 0) close(fd); fd = -1; g_hud_nav_pid = 0; g_hud_nav_at = 0; }
        kept = found;                                      /* the place of the last Connect still holds */
    }
    /* Every process /proc lists (cp_proc_pids): a QNX pid is not small (the slot's generation is in its upper bits, as
     * 4099, 8196...). HmiMain itself is among them: its bytes there are its own code, not the marker. */
    static int pids[512];
    int npids = fd < 0 ? cp_proc_pids(pids, (int)(sizeof pids / sizeof pids[0])) : 0;
    for (int i = 0; fd < 0 && i < npids; ++i) {
        int pid = pids[i];
        unsigned char c[8] = {0};
        int f = hud_open_as(pid);
        if (f < 0) continue;
        ++opened;
        int same = hud_peek(f, kHudNavMarkAt, c, 8) == 8;
        for (int i = 0; i < 8; ++i) same &= c[i] == code[i];
        if (same) { fd = f; g_hud_nav_pid = pid; } else close(f);
    }
    if (fd < 0) clog(npids < 0 ? "cluster arrows: /proc not readable" : "cluster arrows: BMW's navigation program not found in /proc");
    t_found = mono_ms() - t0;                              /* to here: finding the program */
    /* The scan, in the order hud_scan_next gives: outward from where the object usually is, or from where the file says
     * it was on this car. The file is read only when a scan is needed, and it only says where to begin: every candidate
     * is read whole and checked. An object that lies across two pieces is found by its first word, which is in one. */
    unsigned misses = 0, pieces = 0; unsigned long from = 0, hint = HUD_SCAN_TYPICAL; int hint_file = 0, scanned = 0;
    if (fd >= 0 && !found) {
        char t[16]; int f = open(CPL_HUD_SCAN_TXT, O_RDONLY), got = f < 0 ? 0 : read(f, t, sizeof t);
        if (f >= 0) {
            close(f);
            if (hud_scan_hint_from(t, got < 0 ? 0 : got, HUD_SCAN_LO, HUD_SCAN_HI, &hint)) hint_file = 1;
            else clog("cluster arrows: " CPL_HUD_SCAN_TXT " ignored (want 8 hex digits, an address BMW's object can be at): the look begins where it usually is");
        }
        HudScan s; hud_scan_begin(&s, HUD_SCAN_LO, HUD_SCAN_HI, HUD_SCAN_PIECE, hint);
        from = s.up; scanned = 1;
        unsigned long at = 0;
        while (!found && hud_scan_next(&s, &at)) {
            ++pieces;
            for (unsigned long end = at + HUD_SCAN_PIECE; !found && at < end;) {
                unsigned want = end - at < sizeof block ? (unsigned)(end - at) : (unsigned)sizeof block;   /* never past its piece */
                int n = hud_peek(fd, at, block, want);
                if (n < 4) {                                   /* nothing there: most of the range, so not in one go */
                    at += PAGE_BYTES;
                    if (!(++misses & 255)) { struct timespec ts = {0, 5000000}; nanosleep(&ts, 0); }
                    continue;
                }
                for (int i = 0; i + 4 <= n && !found; i += 4)
                    if (hud_word(block + i) == HUDR_VPTR && hud_peek(fd, at + i, o, sizeof o) == (int)sizeof o && hud_is_renderer(o)) {
                        found = 1; g_hud_nav_at = at + i;
                    }
                at += n & ~3; read_kb += n >> 10;
                if (!(read_kb & 255)) { struct timespec ts = {0, 5000000}; nanosleep(&ts, 0); }
            }
        }
    }
    int frame = found ? hud_frame_of(o) : 1, own = 0;
    for (int i = 0; found && i < 2; ++i) {
        g_hud_frames[i] = g_hud_at; g_hud_frames[i].area = 0;
        if (hud_areas_from(o, i + 1, &g_hud_frames[i]) && i + 1 == frame) own = 1;
    }
    if (found && !own && frame == 2 && g_hud_frames[0].area) { frame = 1; own = 1; }
    /* Both frames, and not coded to stay in the first: the small one while the maneuver is far, the full one near it, as
     * BMW's own (hud_near). */
    g_hud_two = found && own && o[HUDR_KIND] == HUD_KIND_TWO_FRAMES && o[HUDR_TIMING] != HUD_TIMING_PERMANENT && g_hud_frames[0].area && g_hud_frames[1].area;
    if (own) g_hud_at = g_hud_frames[frame - 1];
    else { g_hud_ok = 0; clog("cluster arrows: off, the cluster's areas were not found in BMW's navigation"); }
    g_hud_lane_id[0] = g_hud_lane_id[1] = 0;
    g_hud_bar_id = 0;
    if (g_hud_bars && found && own) {                       /* BMW's bar: an area of the full frame */
        const HudAreas& f = g_hud_frames[0];
        unsigned v = hud_word(o + HUDR_BARGRAPH);
        int ok = v && v < 256 && f.area && v != f.area && v != f.a && v != f.b && v != f.dist && v != f.unit && v != f.street &&
                 (frame == 1 || g_hud_two);
        if (ok) g_hud_bar_id = v;
        clog_val(ok ? "cluster bar: area" : "cluster bar: off, no area for it in the frame in use; BMW's number", (int)v);
    }
    if (g_hud_lanes && found && own) {                     /* BMW's lane areas: its numbers for them, if they are areas of their own */
        unsigned v[2] = {hud_word(o + HUDR_LANE1), hud_word(o + HUDR_LANE2)};
        const HudAreas& f = g_hud_frames[0];
        for (int i = 0; i < 2; ++i)
            if (!v[i] || v[i] > 255 || v[i] == f.area || v[i] == f.a || v[i] == f.b || v[i] == f.dist || v[i] == f.unit || v[i] == f.street) v[i] = 0;
        if (v[0] == v[1]) v[1] = 0;
        if (!v[0]) { v[0] = v[1]; v[1] = 0; }
        int in_1 = frame == 1 || g_hud_two;                /* the guidance is in frame 1 at some time */
        if (in_1 && v[0]) { g_hud_lane_id[0] = v[0]; g_hud_lane_id[1] = v[1]; }
        char t[120]; unsigned n = put_str(t, 0, !v[0] ? "cluster lanes: off, this cluster made no lane areas"
                                                  : !in_1 ? "cluster lanes: off, the guidance is in frame 2, which has no lanes: areas " : "cluster lanes: areas ");
        if (v[0]) { n = put_int(t, n, (int)v[0]); n = put_str(t, n, "/"); n = put_int(t, n, (int)v[1]); }
        t[n] = 0; clog(t);
    }
    unsigned char mid[8] = {0}, size[8] = {0};
    int middle = fd >= 0 && hud_peek(fd, HUDD_MIDDLE, mid, 8) == 8 && hud_middle_from(mid, &g_hud_at);
    int squared = fd >= 0 && hud_peek(fd, HUDD_SIZE, size, 8) == 8 && middle && own && o[HUDR_KIND] == HUD_KIND_TWO_FRAMES && hud_square_from(size, &g_hud_at);
    for (int i = 0; i < 2; ++i) { g_hud_frames[i].cx = g_hud_at.cx; g_hud_frames[i].cy = g_hud_at.cy; g_hud_frames[i].half = g_hud_at.half; g_hud_frames[i].grow = 0; }
    g_hud_at.grow = 0;
    g_hud_own = g_hud_at; g_hud_frame_own = frame;
    g_hud_disp_w = squared ? (int)hud_word(size) : 0; g_hud_disp_h = squared ? (int)hud_word(size + 4) : 0;
    {   /* the full frame's box, the small picture's spot and the lanes' box: by the display BMW draws for */
        HudDisplay disp = {HUD_SEL_KOMBI, 0};                           /* its navigation not found: as for the cluster's own display */
        if (found) disp = hud_display_from(o);
        hud_shape(disp);
        g_hud_disp_seen = found ? hud_display_pack(disp) : -1;
        hud_shape_log("at this Connect:");
    }
    HudAddress bmw = {0, 0, 0, 0};
    {
        unsigned char b[HUDT_BYTES]; unsigned long to = found ? hud_word(o + HUDR_DEVICE) : 0;
        if (to && hud_peek(fd, to + HUDT_VISIBLE, b, HUDT_BYTES) == HUDT_BYTES && (to = hud_connection_of(b)) != 0 &&
            hud_peek(fd, to, b, HUDC_BYTES) == HUDC_BYTES) hud_address_from(b, &bmw);
    }
    g_hud_bmw_at = bmw;
    if (g_logs) {
        char t[160]; unsigned n = put_str(t, 0, "cluster arrows: BMW's address known="); n = put_int(t, n, bmw.known);
        n = put_str(t, n, " device="); n = put_hex(t, n, bmw.device); n = put_str(t, n, " block="); n = put_int(t, n, (int)bmw.block);
        n = put_str(t, n, "."); n = put_int(t, n, (int)bmw.instance); t[n] = 0; clog(t);
    }
    if (g_logs && found) hud_state_log("at Connect", o);
    if (g_logs) {
        char t[240]; unsigned n = put_str(t, 0, "cluster arrows: BMW's navigation pid="); n = put_int(t, n, g_hud_nav_pid);
        n = put_str(t, n, " object="); n = put_hex(t, n, g_hud_nav_at); n = put_str(t, n, " ms="); n = put_int(t, n, (int)(mono_ms() - t0));
        n = put_str(t, n, " KB="); n = put_int(t, n, (int)read_kb);
        /* where the time went: kept (the last Connect's place still held), the processes opened to find the program
         * and the ms that took, the empty 4 KB pages probed in the scan; from: where the scan began (0: none was
         * needed), by the file's hint or the usual place; pieces: the 256 KB pieces it took */
        n = put_str(t, n, " kept="); n = put_int(t, n, kept); n = put_str(t, n, " processes="); n = put_int(t, n, opened);
        n = put_str(t, n, " find_ms="); n = put_int(t, n, (int)t_found); n = put_str(t, n, " empty_pages="); n = put_int(t, n, (int)misses);
        n = put_str(t, n, " from="); n = put_hex(t, n, from); n = put_str(t, n, " hint="); n = put_str(t, n, !scanned ? "none" : hint_file ? "file" : "usual");
        n = put_str(t, n, " pieces="); n = put_int(t, n, (int)pieces);
        t[n] = 0; clog(t);
        if (found) {
            n = put_str(t, 0, "cluster arrows: BMW's areas kind="); n = put_int(t, n, o[HUDR_KIND]);
            n = put_str(t, n, " connected="); n = put_int(t, n, (int)hud_word(o + HUDR_CONNECTED)); n = put_str(t, n, " areas=");
            for (int k = HUDR_FRAME; k <= 3092 && n < 220; k += 4) { n = put_int(t, n, (int)hud_word(o + k)); t[n++] = ' '; }
            t[n] = 0; clog(t);
            /* How the car is coded to time its guidance (hud_near), and whether the frame goes by the distance here. */
            n = put_str(t, 0, "cluster arrows: BMW's guiding timing coded="); n = put_int(t, n, o[HUDR_TIMING]);
            n = put_str(t, n, " (0 a distance, 1 dynamic, 2 permanent, 3 not active) metres km="); n = put_int(t, n, o[HUDR_TIMING_KM] | o[HUDR_TIMING_KM + 1] << 8);
            n = put_str(t, n, " miles="); n = put_int(t, n, o[HUDR_TIMING_MLS] | o[HUDR_TIMING_MLS + 1] << 8);
            n = put_str(t, n, "; small frame far, full frame near="); n = put_int(t, n, g_hud_two);
            t[n] = 0; clog(t);
            /* Whether this cluster has BMW's lane areas at all (hud_arrow.h): what lanes in the cluster would need. */
            n = put_str(t, 0, "cluster arrows: BMW's lane areas 1="); n = put_int(t, n, (int)hud_word(o + HUDR_LANE1));
            n = put_str(t, n, " 2="); n = put_int(t, n, (int)hud_word(o + HUDR_LANE2));
            n = put_str(t, n, " bargraph="); n = put_int(t, n, (int)hud_word(o + HUDR_BARGRAPH));
            n = put_str(t, n, " shrinking arrows="); n = put_int(t, n, (int)hud_word(o + HUDR_SHRINK1));
            n = put_str(t, n, "/"); n = put_int(t, n, (int)hud_word(o + HUDR_SHRINK2));
            n = put_str(t, n, " (0: this cluster made none)"); t[n] = 0; clog(t);
            n = put_str(t, 0, "cluster arrows: BMW's junction views coded="); n = put_int(t, n, (int)hud_word(o + HUDR_JV_CODED));
            n = put_str(t, n, " frame 3="); n = put_int(t, n, (int)hud_word(o + HUDR_FRAME3));
            n = put_str(t, n, " views="); n = put_int(t, n, (int)hud_word(o + HUDR_JV1));
            n = put_str(t, n, "/"); n = put_int(t, n, (int)hud_word(o + HUDR_JV2));
            n = put_str(t, n, " bar="); n = put_int(t, n, (int)hud_word(o + HUDR_BARGRAPH3)); t[n] = 0; clog(t);
        }
        n = put_str(t, 0, own ? "cluster arrows: areas from this cluster:" : "cluster arrows: areas not read:");
        n = put_str(t, n, " frame="); n = put_int(t, n, HUD_AREA); n = put_str(t, n, " arrow="); n = put_int(t, n, HUD_BUF_A);
        n = put_str(t, n, "/"); n = put_int(t, n, HUD_BUF_B); n = put_str(t, n, " distance="); n = put_int(t, n, HUD_DIST);
        n = put_str(t, n, " unit="); n = put_int(t, n, HUD_UNIT); n = put_str(t, n, " road="); n = put_int(t, n, HUD_STREET);
        n = put_str(t, n, " instead of frame="); n = put_int(t, n, g_hud_at.other); n = put_str(t, n, " colour="); n = put_int(t, n, g_hud_at.colour); t[n] = 0; clog(t);
        n = put_str(t, 0, middle ? "cluster arrows: drawn around " : "cluster arrows: drawn, not read, around "); n = put_int(t, n, g_hud_at.cx);
        n = put_str(t, n, ","); n = put_int(t, n, g_hud_at.cy); n = put_str(t, n, " display="); n = put_int(t, n, (int)hud_word(size));
        n = put_str(t, n, "x"); n = put_int(t, n, (int)hud_word(size + 4)); t[n] = 0; clog(t);
    }
    /* Before g_hud_look is 2: no second look can be writing the file meanwhile. */
    if (scanned && found && hud_scan_far(hint, g_hud_nav_at, HUD_SCAN_FAR)) {
        int ok = hud_scan_save(g_hud_nav_at);
        clog(ok ? "cluster arrows: BMW's object was far from where the look began: the next CIC start begins there (" CPL_HUD_SCAN_TXT ")"
                : "cluster arrows: " CPL_HUD_SCAN_TXT " not written: the next CIC start looks as long again");
    }
    if (fd >= 0) close(fd);
    g_hud_look = HUD_LOOK_DONE;
    return 0;
}
/* 5 s after the first commands of a Connect, and after the self-test: did BMW's navigation see answers to our commands
 * (its error counters)? */
enum { HUD_AFTER_MS = 5000 };
static void* hud_after_thread(void*) {
    static unsigned char o[HUDR_BYTES];
    int fd = g_hud_nav_pid && g_hud_nav_at ? hud_open_as(g_hud_nav_pid) : -1;
    if (fd < 0) return 0;
    if (hud_peek(fd, g_hud_nav_at, o, sizeof o) == (int)sizeof o && hud_is_renderer(o)) hud_state_log("after ours", o);
    close(fd);
    return 0;
}
/* Which display BMW's navigation draws for can change during a session (what makes the cluster tell another was not
 * read; a driver who switches the head-up display on or off is the likely cause): read again every 2 s while one is on,
 * on a thread of its own as every look into that process; the tick makes the pictures anew when it differs (hud_shape).
 * One thread for good: the plugin is never unloaded. */
enum { HUD_WATCH_S = 2 };
static void* hud_watch_thread(void*) {
    for (;;) {
        struct timespec pause = {HUD_WATCH_S, 0}; nanosleep(&pause, 0);
        if (!g_hud_watch || g_hud_look != HUD_LOOK_DONE) continue;
        int pid = g_hud_nav_pid; unsigned long at = g_hud_nav_at;
        int fd = pid && at ? hud_open_as(pid) : -1;
        if (fd < 0) continue;
        unsigned char v[4], b[HUD_DISPLAY_BYTES];
        if (hud_peek(fd, at, v, 4) == 4 && hud_word(v) == HUDR_VPTR && hud_peek(fd, at + HUDR_L7, b, sizeof b) == (int)sizeof b &&
            g_hud_look == HUD_LOOK_DONE) g_hud_disp_seen = hud_display_pack(hud_display_at(b));
        close(fd);
    }
    return 0;
}
/* ---- the tick: the phone's guidance to the cluster (hud_lanes_tick, hud_tick) ---- */
/* HMI thread, every tick. */
/* The lanes before the maneuver, or the test's three with its ruler: drawn when they are others than those on show.
 * Called with nothing else waiting to be sent: a picture can take most of the queue. */
static void hud_lanes_tick(const struct cpl_guidance* g, int test) {
    static HudLanePicture d;
    HudLane l[8]; int n = 0;
    if (test) {
        static const HudLane kTest[3] = {{0, 0, -90, {0, 0}}, {2, 1, 0, {45, 0}}, {1, 0, 90, {0, 0}}};
        for (; n < 3; ++n) l[n] = kTest[n];
    } else {
        for (; n < g->lanes && n < (int)IBA_N(l); ++n) {
            l[n].status = g->lane[n].status; l[n].angle = g->lane[n].angle;
            l[n].more = g->lane[n].more < 2 ? g->lane[n].more : 2;
            l[n].other[0] = g->lane[n].other[0]; l[n].other[1] = g->lane[n].other[1];
        }
    }
    unsigned sig = n ? hud_lanes_sig(l, n, &g_hud_lane_box, test) : 0;
    if (sig == g_hud_lane_sig) return;
    g_hud_lane_sig = sig;
    if (!sig) { hud_lanes_off(&g_hud_q, g_hud_lane_on, g_hud_lane_id[0], g_hud_lane_id[1]); g_hud_lane_on = 0; if (g_logs) clog("cluster lanes: none now"); return; }
    int m = hud_lanes_draw(&d, l, n, &g_hud_lane_box, test);
    g_hud_lane_on = hud_lanes_send(&g_hud_q, g_hud_lane_on, g_hud_lane_id[0], g_hud_lane_id[1], &d);
    static int told = 0;
    if (g_logs && told < 60) {
        ++told;
        int best = 0;
        for (int i = 0; i < n; ++i) if (l[i].status == HUD_LANE_PREFERRED) best |= 1 << i;
        char t[120]; unsigned k = put_str(t, 0, test ? "cluster lanes: test, lanes " : "cluster lanes: lanes "); k = put_int(t, k, n);
        k = put_str(t, k, " drawn "); k = put_int(t, k, m); k = put_str(t, k, " preferred (bits from the left) "); k = put_int(t, k, best);
        k = put_str(t, k, " into area "); k = put_int(t, k, (int)g_hud_lane_on); k = put_str(t, k, " shapes "); k = put_int(t, k, d.n); t[k] = 0; clog(t);
    }
}
static void hud_tick(long now) {
    if (!g_hud_ok || g_hud_look != HUD_LOOK_DONE) return;
    {   /* BMW's navigation draws for another display than the pictures were made for, or a Connect has set the lanes'
         * box anew (hud_install; its look may not have run): their places anew */
        int seen = g_hud_disp_seen;
        int other = seen >= 0 && seen != hud_display_pack(g_hud_disp);
        if (other || g_hud_reshape) {
            hud_shape(seen >= 0 ? hud_display_of(seen) : g_hud_disp);
            g_hud_reshape = 0;
            static int said = 0;
            if (other) { g_hud_redraw = 1; if (said < 20) { ++said; hud_shape_log("BMW draws for another display now:"); } }
        }
    }
    struct cpl_guidance g;
    int want = cicplay_guidance(&g) && g.active && g_cp_busy && g_cp_busy(), deg = 0;
    int kind = want ? hud_kind(g.type, g.has_angle, g.angle, g.left_hand, &deg) : HUD_NOTHING;
    if (kind == HUD_NOTHING) want = 0;
    const HudAreas* use = &g_hud_own;
    static int near = 1; static long first_at = 0;
    int hold = 0;
    if (!want) { near = 1; first_at = 0; }                 /* each guidance from the start */
    if (want && g_hud_two) {                               /* far: the small frame; near: the full one */
        /* A guidance that begins before the phone has told how far: a moment for that, with nothing on show, so that one
         * far from its maneuver does not begin in the full frame and change at once. */
        if (!first_at) first_at = now ? now : 1;
        hold = g.metres < 0 && !g_hud_shown && !g_hud_dirty && now - first_at < HUD_METRES_WAIT_MS;
        int was = near;
        use = &g_hud_frames[hud_near(&near, g.metres) ? 0 : 1];
        if (g_logs && was != near) clog_val(near ? "cluster arrows: near the maneuver, the full frame; metres" : "cluster arrows: far from the maneuver, the small frame; metres", g.metres);
    }
    if (want) g_hud_test = 0;                              /* the phone's guidance goes first */
    if (hold) want = 0;
    if (g_hud_test == HUD_TEST_TO_DO && g_cp_busy && g_cp_busy() && !hud_bmw() && hud_proxy(0)) { g_hud_test = HUD_TEST_ON; g_hud_test_at = now; clog("cluster arrows: test starts"); }
    if (g_hud_test == HUD_TEST_TO_DO && now - g_hud_test_at > HUD_TEST_WAIT_MS) { g_hud_test = 0; clog("cluster arrows: no test, the channel was not free for a minute"); }
    if (g_hud_test == HUD_TEST_ON) {
        long t = now - g_hud_test_at;
        int step = t < HUD_TEST_MS ? 0 : t < 2 * HUD_TEST_MS ? 1 : t < 2 * HUD_TEST_MS + HUD_CHART_MS ? 2 : 3;
        int frame = step == 0 ? 2 : step == 1 || g_hud_frames[0].area ? 1 : 2;      /* the chart: in frame 1 if there is one */
        if (step == 3) { g_hud_test = 0; clog("cluster arrows: test over"); if (g_hud_look == HUD_LOOK_DONE && spawn(&hud_after_thread) != 0) clog("cluster arrows: state not read again"); }
        else if (g_hud_frames[frame - 1].area) {
            use = &g_hud_frames[frame - 1];
            want = 1; g.type = 0; g.unit = 1;
            g.distance[0] = (char)('0' + frame); g.distance[1] = 0;
            if (step == 2) { kind = HUD_TEST_CHART; deg = 0; g.roads = 0; }
            else {
                kind = HUD_TURN; deg = frame == 2 ? -90 : 90;
                g.roads = 2; g.road_angle[0] = -90; g.road_angle[1] = 0;  /* a crossroads, for junction.on */
            }
        }
    }
    if (g_hud_at.area != use->area) {                      /* another frame: the one on show goes first */
        if (g_hud_shown || g_hud_dirty) want = 0;          /* dirty: ours may still be in the frame we leave */
        else if (!g_hud_q.n) { g_hud_at = *use; if (g_logs) clog_val("cluster arrows: now in frame area", g_hud_at.area); }
    }
    if (!want && !g_hud_shown && !g_hud_q.n && !g_hud_dirty) { hud_log(1); return; }
    static int checked = 0;
    if (g_logs && !checked) {                              /* once: the channel's state, whatever BMW's guidance says */
        checked = 1;
        char* p = (char*)((void* (*)(int))g_hud_code[HUD_CODE_PROXY].at)(0);
        char b[120]; unsigned n = put_str(b, 0, "cluster arrows: channel found="); n = put_int(b, n, p != 0);
        if (p) {
            int known = *(unsigned long*)p == g_hud_vptr;
            n = put_str(b, n, " recognised="); n = put_int(b, n, known);
            if (known) { n = put_str(b, n, " state="); n = put_int(b, n, *(int*)(p + PROXY_STATE_AT)); n = put_str(b, n, " (2 connected) link="); n = put_int(b, n, *(void**)(p + PROXY_LINK_AT) != 0); }
        }
        b[n] = 0; clog(b);
    }
    int bmw = hud_bmw();
    if (bmw) { hud_log(bmw > 0 ? 2 : 3); hud_forget(); if (bmw > 0) g_hud_dirty = 0; return; }   /* > 0: what is there is BMW's now */
    char* fn = hud_proxy();
    if (!fn) { hud_forget(); return; }
    if (!g_hud_q.n) {                                      /* the last change is out */
        if (want) {
            hud_log(0);
            if (!g_hud_shown) { hud_begin(&g_hud_q); g_hud_shown = 1; g_hud_dirty = 1; g_hud_buf = HUD_BUF_B; g_hud_road_n = -1; }
            /* In the small frame of a cluster that has both: the maneuver small, beside the distance (hud_spot). A
             * change of frame takes the picture away first, so it is drawn anew in the other size. */
            int small = g_hud_two && g_hud_at.area == g_hud_frames[1].area;
            /* The junction's other roads, with a turn's picture where it is large (junction.on). */
            unsigned roads = g_hud_junction && !small && kind == HUD_TURN ? hud_roads_sig(g.road_angle, g.roads) : 0;
            if (kind != g_hud_kind || deg != g_hud_deg || roads != g_hud_roads_sig || g_hud_redraw) {
                HudPicture d;
                if (kind == HUD_TEST_CHART) hud_chart(&d);
                else if (roads) hud_draw_roads(&d, kind, deg, g.road_angle, g.roads);
                else hud_draw(&d, kind, deg);
                if (kind == HUD_TEST_CHART) clog("cluster arrows: test, the colour chart: numbers 0 to 19, five in a row from the upper left, in a frame");
                if (kind != g_hud_kind || deg != g_hud_deg) g_hud_bar_new = 1;     /* not for its roads alone: the same maneuver */
                g_hud_buf = hud_picture(&g_hud_q, g_hud_buf, &d, small); g_hud_kind = kind; g_hud_deg = deg; g_hud_roads_sig = roads; g_hud_redraw = 0;
                if (g_logs && roads) clog_val("cluster arrows: the junction's other roads, told by the phone", g.roads);
                if (g_logs && small) clog("cluster arrows: the maneuver as the small picture beside the distance");
                if (g_logs) { clog_val("cluster arrows: maneuver kind of the phone", g.type); clog_val("  its angle (999: none)", g.has_angle ? g.angle : 999); clog_val("  picture", kind); clog_val("  drawn at degrees", deg); }
            }
            char s[8]; hud_distance(s, g.distance, g.unit >= HUD_UNIT_FIRST_WHOLE);
            if (g.type == IAP2_MANEUVER_START) s[0] = 0;                    /* "start": the phone gives 0 or a few yards to the road, no turn to count down to */
            const char* u = s[0] ? hud_unit(g.unit) : "";
            if (!str_eq(s, g_hud_dist) || !str_eq(u, g_hud_unit)) {        /* both: a new distance takes the unit off the display */
                hud_text(&g_hud_q, HUD_DIST, s); hud_text(&g_hud_q, HUD_UNIT, u);
                if (HUD_UNIT) hud_show(&g_hud_q, HUD_UNIT, 1);             /* as BMW's setDistance (0x089cbb18) */
                copy_str(g_hud_dist, s, sizeof g_hud_dist); copy_str(g_hud_unit, u, sizeof g_hud_unit);
                static int texts = 0;
                if (g_logs && texts < 100) { ++texts; char t[80]; unsigned n = put_str(t, 0, "cluster arrows: distance \""); n = put_str(t, n, s); n = put_str(t, n, "\" \""); n = put_str(t, n, u); n = put_str(t, n, "\""); t[n] = 0; clog(t); }
            }
            if (HUD_STREET) {                              /* the road after the turn, into BMW's ComingStreet area */
                unsigned short r[HUD_STREET_MAX + 1];
                int n = hud_street_fit(r, hud_utf16(g.road, r, HUD_STREET_MAX + 1), HUD_STREET_MAX), same = n == g_hud_road_n;
                for (int i = 0; same && i < n; ++i) same = r[i] == g_hud_road[i];
                if (!same) {
                    hud_text16(&g_hud_q, HUD_STREET, r, n);
                    for (int i = 0; i < n; ++i) g_hud_road[i] = r[i];
                    g_hud_road_n = n;
                    static int roads = 0;                  /* its length only: a street name is not logged */
                    if (g_logs && roads < 100) { ++roads; clog_val("cluster arrows: road after the turn, characters", n); }
                }
            }
            if (g_hud_bar_id && g_hud_at.area == g_hud_frames[0].area) {     /* the bar: how near the maneuver is */
                int began = g_hud_bar_run.range;
                static int starts = 0;      /* said as its picture comes, or as a bar goes for it; before g_hud_bar_new is cleared */
                if (g_logs && g_hud_test != HUD_TEST_ON && g.type == IAP2_MANEUVER_START && (g_hud_bar_new || g_hud_bar >= 0) && starts < 20) { ++starts; clog("cluster bar: none for the phone's start maneuver (kind 11)"); }
                int v = g_hud_test == HUD_TEST_ON ? 160 : hud_bar_step(&g_hud_bar_run, hud_bar_metres(g.type, g.metres), g_hud_bar_new);
                g_hud_bar_new = 0;
                static int ranges = 0;
                if (g_logs && g_hud_test != HUD_TEST_ON && g_hud_bar_run.range && g_hud_bar_run.range != began && ranges < 60) { ++ranges; clog_val("cluster bar: begins, its range in metres", g_hud_bar_run.range); }
                if (v != g_hud_bar) {
                    if (v < 0) hud_show(&g_hud_q, g_hud_bar_id, 0);
                    else { hud_bargraph(&g_hud_q, g_hud_bar_id, v); if (g_hud_bar < 0) hud_show(&g_hud_q, g_hud_bar_id, 1); }
                    static int told = 0;
                    if (g_logs && told < 80) { ++told; clog_val("cluster bar: value of 255 (-1: off show)", v); }
                    g_hud_bar = v;
                }
            } else g_hud_bar_run.range = 0;                 /* the small frame has none: the next begins with the full one */
            if (g_hud_lane_id[0] && !g_hud_q.n && g_hud_at.area == g_hud_frames[0].area) hud_lanes_tick(&g, g_hud_test == HUD_TEST_ON);
        } else {
            hud_lanes_off(&g_hud_q, g_hud_lane_on, g_hud_lane_id[0], g_hud_lane_id[1]); g_hud_lane_on = 0; g_hud_lane_sig = 0;
            if (g_hud_bar >= 0) { hud_show(&g_hud_q, g_hud_bar_id, 0); g_hud_bar = -1; }
            g_hud_bar_run.range = 0; g_hud_bar_new = 0;
            hud_end(&g_hud_q); g_hud_ending = 1;
            g_hud_shown = 0; g_hud_kind = -1; g_hud_dist[0] = g_hud_unit[0] = 1; g_hud_dist[1] = g_hud_unit[1] = 0; g_hud_road_n = -1;
            hud_log(1);
        }
    }
    for (int i = 0; i < HUD_PER_TICK && g_hud_q.n; ++i) {
        if (!hud_send(fn, &g_hud_q.c[g_hud_q.at])) {
            if (++g_hud_fail < HUD_SEND_TRIES) return;     /* the same command again at the next tick */
            clog_val("cluster arrows: not sent, function", g_hud_q.c[g_hud_q.at].fkt); hud_forget(); g_hud_ok = 0; g_hud_fail = 0; return;
        }
        g_hud_fail = 0;
        g_hud_q.at = (g_hud_q.at + 1) % HUD_MAX_CMD; --g_hud_q.n;
        if (!g_hud_first_at) g_hud_first_at = now ? now : 1;
    }
    if (!g_hud_q.n && g_hud_ending) { g_hud_ending = 0; g_hud_dirty = 0; }     /* our hud_end is out */
    if (g_logs && g_hud_first_at > 0 && now - g_hud_first_at >= HUD_AFTER_MS) { g_hud_first_at = -1; if (spawn(&hud_after_thread) != 0) clog("cluster arrows: state not read"); }
    static int gate_said = 0;
    if (g_logs && !gate_said && g_hud_gate_dev) {
        gate_said = 1;
        char t[120]; unsigned n = put_str(t, 0, "cluster arrows: gateway header address "); n = put_hex(t, n, g_hud_gate_addr);
        n = put_str(t, n, " (the device's "); n = put_hex(t, n, g_hud_gate_dev & 0xffff); n = put_str(t, n, ")"); t[n] = 0; clog(t);
    }
    static unsigned street_seen = 0, street_said = 0;
    if (g_logs && g_hud_street_seq != street_seen && street_said < 40) {
        street_seen = g_hud_street_seq; ++street_said;
        char t[120]; unsigned n = put_str(t, 0, "cluster arrows: the cluster's answer to the road, op "); n = put_int(t, n, (int)g_hud_street_ans_op);
        n = put_str(t, n, ":");
        for (unsigned i = 0; i < g_hud_street_ans_n && i < sizeof g_hud_street_ans; ++i) { n = put_str(t, n, " "); n = put_hex(t, n, g_hud_street_ans[i]); }
        t[n] = 0; clog(t);
    }
    static unsigned told = 0, lines = 0; static long told_at = 0;      /* also when the cluster does not answer */
    if (g_logs && !g_hud_q.n && lines < 60 && now - told_at >= 2000 && g_hud_sent + g_hud_good + g_hud_bad != told) {
        told = g_hud_sent + g_hud_good + g_hud_bad; told_at = now; ++lines;
        char t[160]; unsigned n = put_str(t, 0, "cluster arrows: sent "); n = put_int(t, n, (int)g_hud_sent);
        n = put_str(t, n, " accepted "); n = put_int(t, n, (int)g_hud_good); n = put_str(t, n, " refused "); n = put_int(t, n, (int)g_hud_bad);
        n = put_str(t, n, " area kept "); n = put_int(t, n, (int)g_hud_kept); n = put_str(t, n, " lost "); n = put_int(t, n, (int)g_hud_lost);
        if (g_hud_bad) { n = put_str(t, n, " last function "); n = put_hex(t, n, g_hud_bad_fkt); n = put_str(t, n, " op "); n = put_int(t, n, (int)g_hud_bad_op); }
        t[n] = 0; clog(t);
    }
}
/* ---- install at Connect, restore at the session's end ---- */
static void hud_install(void* self) {
    g_hud_why = -1;
    if (!self || !file_exists(CPL_ARROWS_ON)) { g_hud_ok = 0; clog("cluster arrows: off (no arrows.on)"); return; }
    /* No version name is asked for: the code itself is compared. HmiMain's code is between _btext and _fini, so nothing
     * outside of this program is read in a build where it is elsewhere. */
    unsigned long* vt = (unsigned long*)dlsym(self, "_ZTV16CPxyHUD_Terminal");
    unsigned long* nt = (unsigned long*)dlsym(self, "_ZTVN14CPxyNavigation18CRG_GuidanceActiveE");
    unsigned long* gt = (unsigned long*)dlsym(self, "_ZTV14CSvcPlatformHB");
    unsigned long lo = (unsigned long)dlsym(self, "_btext"), hi = (unsigned long)dlsym(self, "_fini");
    /* The first build whose every entry has its bytes here (the slots are compared only before they are ours). */
    const HudBuild* build = 0;
    for (unsigned k = 0; vt && nt && gt && lo && hi > lo && !build && k < IBA_N(kHudBuilds); ++k) {
        const HudBuild* b = &kHudBuilds[k];
        int same = (g_hud_slot || vt[HUD_SLOT_UNKNOWN] == b->unknown) && (g_hud_gate_slot || gt[HUD_GATE_SLOT] == b->code[HUD_CODE_GATE].at);
        for (unsigned i = 0; same && i < b->n; ++i)
            same = hud_code_in(b->code[i].at, b->code[i].bytes, lo, hi) &&
                   hud_fnv((const unsigned char*)b->code[i].at, b->code[i].bytes) == b->code[i].fnv;
        if (same) build = b;
    }
    int ok = build && hud_code_in(iba_a(kIbaPropValid), 4, lo, hi);
    if (ok) {
        g_hud_code = build->code; g_hud_own_at = build->own_at; g_hud_dispatch_ret = build->code[HUD_CODE_IN].at + HUD_DISPATCH_RET;
        clog("cluster arrows: HmiMain"); clog(build->name);
    }
    if (ok && !g_hud_slot) { g_hud_orig = vt[HUD_SLOT_UNKNOWN]; g_hud_slot = vt + HUD_SLOT_UNKNOWN; *g_hud_slot = (unsigned long)&cpl_hud_unknown; }
    if (ok && !g_hud_gate_slot) { g_hud_gate_orig = gt[HUD_GATE_SLOT]; g_hud_gate_slot = gt + HUD_GATE_SLOT; *g_hud_gate_slot = (unsigned long)&cpl_hud_gate; }
    if (ok) { g_hud_vptr = (unsigned long)(vt + VTABLE_HEAD_WORDS); g_hud_nav_vptr = (unsigned long)(nt + VTABLE_HEAD_WORDS); }
    if (ok && !g_hud_stream_vptr) {
        unsigned long* bt = (unsigned long*)dlsym(self, "_ZTV16CHmiBufferStream");
        g_hud_stream_vptr = bt ? (unsigned long)(bt + VTABLE_HEAD_WORDS) : 0;
    }
    g_hud_ok = ok; g_hud_logged = 0; g_hud_first_at = 0; g_hud_fail = 0;
    clog_val("cluster arrows ready", ok);
    g_hud_test = ok && file_exists(CPL_ARROWTEST_ON);
    g_hud_test_at = mono_ms();
    g_hud_lanes = ok && file_exists(CPL_LANES_ON);
    g_hud_bars = ok && file_exists(CPL_BAR_ON);
    g_hud_junction = ok && file_exists(CPL_JUNCTION_ON);
    if (g_hud_junction) clog("cluster arrows: the junction's other roads with a turn (junction.on)");
    if (g_hud_lanes) {                                     /* where in BMW's lane area: lanes.txt, else as read (hud_arrow.h) */
        char b[48]; int fd = open(CPL_LANES_TXT, O_RDONLY, 0), got = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
        if (fd >= 0) close(fd);
        HudLaneBox box = HUD_LANE_BOX;
        g_hud_lane_user = 0;
        if (got > 0) { b[got] = 0; if (hud_lane_box_from(b, &box)) g_hud_lane_user = 1; else clog("cluster lanes: " CPL_LANES_TXT " ignored: want \"x y width height\""); }
        g_hud_lane_base = g_hud_lane_box = box;             /* moved to the display in use at the look and in the tick (hud_shape) */
        char t[100]; unsigned n = put_str(t, 0, "cluster lanes: on, box "); n = put_int(t, n, box.x); t[n++] = ' '; n = put_int(t, n, box.y);
        t[n++] = ' '; n = put_int(t, n, box.w); t[n++] = ' '; n = put_int(t, n, box.h); t[n] = 0; clog(t);
    }
    if (g_hud_own.area) g_hud_at = g_hud_own; else g_hud_own = g_hud_at;
    if (ok && g_hud_look != HUD_LOOK_RUNNING) { g_hud_look = HUD_LOOK_RUNNING; if (spawn(&hud_look_thread) != 0) g_hud_look = HUD_LOOK_DONE; }
    static int watching = 0;
    if (ok && !watching) {
        if (spawn(&hud_watch_thread) == 0) watching = 1;
        else clog("cluster arrows: no thread to follow the display in use during a session; read at each Connect only");
    }
    g_hud_watch = ok;
    g_hud_reshape = 1;
}
/* Session end: the phone's guidance is over (cicplay), one more tick takes the arrow away. The wrapped entry stays: answers
 * may still come, and it only counts. */
static void hud_restore() { g_hud_watch = 0; if (g_hud_shown || g_hud_q.n || g_hud_dirty || obc_owes() || klist_owes()) hmi_post(JOB_VOICE); }

