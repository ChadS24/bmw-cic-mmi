/* Turn arrows in the instrument cluster: the pictures and the command bytes. No HmiMain in here.
 *
 * The cluster has a drawing terminal on MOST ("HUDTerminal", FBlock 0x82). Commands as documented by
 * JayJay3071/nbt-android-auto (docs/CLUSTER-GUIDANCE.md, CLUSTER-HUDTERMINAL.md). Which areas there are depends on the
 * cluster: BMW's navigation creates them by name at its start and gets their numbers (hud_areas_from). Without those:
 * the F10 / F11 numbers of Sq00ky/Supra-iDrive6-Android-Auto, issue 242 (arrow 4 / 5, texts 13 / 14; an F20 has 5 / 6, 3 / 4);
 * the pictures and this code are our own. A command starts with the area (2 bytes), nothing before it. Numbers are big-endian, coordinates grow to the right and down.
 *   204 [area][0|1]                      hide / show
 *   20E [old area][new area]             show the one instead of the other (picture buffers, frames)
 *   210 [area][00][UTF-16BE text][00 00] text (the F11 takes no other encoding)
 *   21B [area][colour]
 *   21D [area][item][03][n][n * x, y]    filled convex polygon
 *   220 [area]                           remove everything in it */
#ifndef CPL_HUD_ARROW_H
#define CPL_HUD_ARROW_H
#include "hmi_object.h"
/* The terminal's FBlock, the operation the drawing commands go with (6, start with result) and the functions above. */
enum { HUD_FBLOCK = 0x82, HUD_OP_START_RESULT = 6,
       HUD_FKT_SHOW = 0x204, HUD_FKT_SWITCH = 0x20e, HUD_FKT_TEXT = 0x210, HUD_FKT_COLOUR = 0x21b, HUD_FKT_POLYGON = 0x21d,
       HUD_FKT_CLEAR = 0x220, HUD_FKT_BAR = 0x227 /* the distance bar: below */ };

/* Two frames. BMW's navigation for this kind of cluster ("L6 Kombi HUD", kind 2) shows the second one from the start of the
 * guidance (setRouteGuideState, 0x089ca224: the arrow areas' visibility, then 20E from frame 1 to frame 2) and the first one,
 * which has the next street too, only close to a turn, or always if so coded; it draws each arrow into both. other: the
 * frame that is not used, 0 if there is only one. cx, cy: the picture's middle. */
/* grow: a picture smaller than its square is made as large as it (hud_full_frame). */
struct HudAreas { unsigned char area, dist, unit, a, b, colour; short cx, cy; unsigned char other, half, street, grow; };
static HudAreas g_hud_at = {1, 13, 14, 4, 5, 2, 59, 42, 0, 38, 0, 0};
#define HUD_AREA g_hud_at.area
#define HUD_DIST g_hud_at.dist
#define HUD_UNIT g_hud_at.unit
#define HUD_BUF_A g_hud_at.a
#define HUD_BUF_B g_hud_at.b
#define HUD_STREET g_hud_at.street
/* BMW's renderer object (CPRgsHUDRenderer in CicHighEceUsaSecond B1107-501-1123B), found by its three vtable pointers. */
enum { HUDR_BYTES = 3684, HUDR_VPTR = 0x09ad6238, HUDR_VPTR24 = 0x09ad63ec, HUDR_VPTR76 = 0x09ad6418,
       HUDR_KIND = 2948, HUDR_FRAME = 2988, HUDR_DIST = 2996, HUDR_UNIT = 3000, HUDR_ICON1 = 3004, HUDR_ICON2 = 3008,
       HUDR_FRAME2 = 3032, HUDR_DIST2 = 3036, HUDR_UNIT2 = 3040, HUDR_ICON2_1 = 3044, HUDR_ICON2_2 = 3048,
       HUDR_TIMING = 3680,        /* fGUIDING_TIMING_KM as BMW keeps it: 0 a distance, 1 dynamic, 2 permanent, 3 not active */
       HUDR_TIMING_KM = 3076, HUDR_TIMING_MLS = 3078 /* 16 bits each: that distance in metres, for km and for miles */ };
/* HUDR_KIND 2: a cluster with the two frames ("L6 Kombi HUD"); HUDR_TIMING 2: permanent. With kind 2 BMW draws in
 * colour 4, else in 2 (hud_areas_from). */
enum { HUD_KIND_TWO_FRAMES = 2, HUD_TIMING_PERMANENT = 2, HUD_COLOUR_HUD = 4, HUD_COLOUR_KOMBI = 2 };
/* BMW's state of the cluster from +2812 on: its error counters from +2978, +2977 how often it set everything up again
 * (cpl_hmi_arrows.inc hud_state_log); +2848 logged as "connected". */
enum { HUDR_STATE = 2812, HUDR_ERRORS = 2977, HUDR_CONNECTED = 2848 };
/* The road after the turn: BMW's "ComingStreet" text area, in frame 1 only (setTurnToStreet, 0x089cb836, sends its text
 * to +2992; TopFrame2 has none). BMW sends it if +2820 is 0 or +2952 is not, else an empty text and "suppressed coming
 * street due to coding fCOMINGSTREET_KOMBI_HUD inactive". */
enum { HUDR_STREET = 2992, HUDR_STREET_IF_0 = 2820, HUDR_STREET_IF_SET = 2952 };
/* More of what BMW's navigation creates in the cluster (createHUDInstancesForNavi, 0x089c8c98: "Bargraph",
 * "1.LaneGuidance", "2.LaneGuidance", "1.DecreasingArrow", "2.DecreasingArrow"), where it keeps their numbers
 * (0x089cda3a logs them as mBargraphInstanceID ...): 0 where the cluster made none. The two "DecreasingArrow" areas
 * are only read and logged: nothing is drawn into them. They belong to BMW's junction view (hud_full_frame), which
 * draws its way and the arrow into them and its roads into the symbols' areas (CPHUDIZRenderer keeps the four numbers
 * at +3112 .. +3115). The renderer's own log calls them IZ1 and IZ2 as it puts them in the frame (0x089ccb60), and it
 * hides and clears them when it draws a turn symbol (setManeuver 0x089d0cd0). BMW draws its lanes as vector graphics
 * (CPLrHUDRenderer, 0x089c5320 actDrawLG: a background and paths of points with a stroke and a fill, "drawing LR with
 * %d points to instance %d"); how it places them is read (hud_lane_box_for), the map's lane graphics are not. */
enum { HUDR_BARGRAPH = 3012, HUDR_LANE1 = 3016, HUDR_LANE2 = 3020, HUDR_SHRINK1 = 3024, HUDR_SHRINK2 = 3028 };
/* BMW's third frame, "TopFrame3", with two "JunctionView" areas, a distance, a unit and a bar of its own. It is for a
 * head-up display, not for the cluster's own display. Read in CicHighEceUsaSecond:
 *  - It is made only if +2964 is 1: the coding NCoding::gHMI::fJUNCTION_VIEW_HUD ("JUNCTION_VIEW_HUD active",
 *    0x089c69ec; mbHUDJunctionViewsCodedActive in the log of setRouteGuideState 0x089ca224).
 *  - A junction view is shown only while the display in use (below) is 3, which the code calls FCHUD (0x089cfbc8:
 *    "not showing MapviewerJV - FCHUD not selected"; its activation 0x089caa34: "transferred JV to deactivated
 *    FCHUD"), and one on show is taken away when the selection becomes another ("FCHUD de-selected").
 *  - The view is a bitmap: BMW's map viewer makes it for the maneuver, it is compressed and sent to the view's area
 *    in packets ("sent JV packet %d of %d", 0x089cf4a0). The frame then takes the place of the one on show
 *    (setVisibilityTopFrame3 0x089c7640, JunctionView1 / 2 0x089c718c / 0x089c70fc, Bargraph3 0x089c6fe8).
 * So in a cluster's own display BMW never shows this frame, coded or not, and the phone's guidance has no such
 * picture: nothing is drawn into it here. It is read and logged. */
enum { HUDR_JV_CODED = 2964, HUDR_FRAME3 = 3052, HUDR_JV1 = 3064, HUDR_JV2 = 3068, HUDR_BARGRAPH3 = 3072 };
static unsigned hud_word(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static int hud_is_renderer(const unsigned char* o) {
    return hud_word(o) == HUDR_VPTR && hud_word(o + 24) == HUDR_VPTR24 && hud_word(o + 76) == HUDR_VPTR76;
}
/* Where that object is looked for in BMW's navigation, and in which order. It is an allocation of its own (operator new
 * of 0xe64 bytes at 0x0805a478 in CicHighEceUsaSecond, the only place that calls its constructor 0x089d19ec), so its
 * address differs from one CIC start to the next: the car's log showed 0x0b93d194 .. 0x0c018194 in seven starts, no two
 * alike, so a kept address would find nothing. How often that place runs in one process was not read. From the lowest
 * address up that was 25 to 32 MB to read. So: pieces of HUD_SCAN_PIECE, the one that holds the hint first, then the
 * next below, the next above, and so on; when one side is used up the other goes on. Every piece of lo .. hi once
 * (hi - lo is a multiple of step). A hint outside lo .. hi: from lo up. The first object met that passes
 * hud_is_renderer is taken, as it was when the look went from the lowest address up. */
enum { HUD_SCAN_LO = 0x0a000000, HUD_SCAN_HI = 0x14000000, HUD_SCAN_PIECE = 0x40000,
       HUD_SCAN_TYPICAL = 0x0bd80000,   /* the middle one of the seven: where the look begins if no file says another */
       HUD_SCAN_FAR = 0x800000 };       /* found this far from the hint or further: kept as the next hint (CPL_HUD_SCAN_TXT) */
struct HudScan { unsigned long lo, hi, step, up, down; int turn; };
static void hud_scan_begin(HudScan* s, unsigned long lo, unsigned long hi, unsigned long step, unsigned long hint) {
    if (hint < lo || hint >= hi) hint = lo;
    s->lo = lo; s->hi = hi; s->step = step; s->turn = 0;
    s->up = s->down = lo + (hint - lo) / step * step;
}
/* 1: *at is the next piece's first address; 0: all done. */
static int hud_scan_next(HudScan* s, unsigned long* at) {
    int up = s->up < s->hi, down = s->down > s->lo;
    if (!up && !down) return 0;
    if (up && (!down || !s->turn)) { *at = s->up; s->up += s->step; s->turn = 1; }
    else { s->down -= s->step; *at = s->down; s->turn = 0; }
    return 1;
}
/* The hint file's text: 8 hex digits, then the end, a line end or a blank; an address in lo .. hi, a multiple of 4.
 * 0: not that (*to untouched). */
static int hud_scan_hint_from(const char* s, int n, unsigned long lo, unsigned long hi, unsigned long* to) {
    unsigned long v = 0;
    if (n < 8) return 0;
    for (int i = 0; i < 8; ++i) {
        char c = s[i];
        unsigned d = c >= '0' && c <= '9' ? (unsigned)(c - '0') : c >= 'a' && c <= 'f' ? (unsigned)(c - 'a' + 10)
                   : c >= 'A' && c <= 'F' ? (unsigned)(c - 'A' + 10) : 16u;
        if (d > 15) return 0;
        v = v << 4 | d;
    }
    if (n > 8 && s[8] != '\n' && s[8] != '\r' && s[8] != ' ') return 0;
    if (v < lo || v >= hi || (v & 3)) return 0;
    *to = v;
    return 1;
}
static int hud_scan_far(unsigned long hint, unsigned long found, unsigned long far) {
    return (found > hint ? found - hint : hint - found) >= far;
}
/* For which of the cluster's displays BMW's navigation draws. Read in CicHighEceUsaSecond:
 *  - The cluster tells which of its displays is in use (onKombi_DisplaySelectionUpdate 0x089cc790), kept as a byte at
 *    +2976: 2 is "Kombi" in BMW's log, any other "HUD". It is 0 from the start (0x089d1b90) until the cluster tells.
 *  - +2968 is 1 if the car's product line is coded 7, "L7" (fPRODUKTLINIE, 0x089c6b54), else 0.
 *  - The turn symbols' code tests "not 2" (drawRGS 0x089d2cb0 ..): for the cluster's own display twice as large and
 *    moved by 63, 58; for another display moved by 52, 58, or with L7 1.18 by 1.1 as large and moved by 72, 28.
 *  - The junction view and the lanes are told "1 or 3" (0x089cc7e4, by 0x089e7e44 to 0x089e0ffc and 0x089c49ec): so a
 *    display not told yet (0), or one that is neither, has them as the cluster's own display has.
 *  - Nothing else goes by the display: not the texts or the bar, and BMW's drawer keeps its size (0x089d5538 is
 *    called by constructors only). The change between the two frames goes by it in one case only: with 3, while a
 *    junction view (above) is on show or waiting, the frame stays (0x089cf744, 0x089ca224). 1 and 3 differ in
 *    nothing else.
 *  - What makes the cluster tell another display was not read; a driver who switches the head-up display on or off is
 *    the likely cause.
 * The pictures here follow it: hud_shape_for (hud_full_frame, hud_small_spot, hud_lane_box_for). */
enum { HUDR_L7 = 2968, HUDR_DISPLAY = 2976, HUD_DISPLAY_BYTES = HUDR_DISPLAY - HUDR_L7 + 1 };
enum { HUD_FOR_KOMBI = 0, HUD_FOR_HUD = 1, HUD_FOR_HUD_L7 = 2 };
enum { HUD_LANES_KOMBI = 0, HUD_LANES_HUD = 1, HUD_LANES_HUD_L7 = 2, HUD_LANES_KOMBI_L7 = 3 };
struct HudDisplay { unsigned char sel, l7; };
enum { HUD_SEL_HUD = 1, HUD_SEL_KOMBI = 2, HUD_SEL_FCHUD = 3 };   /* +2976: 2 "Kombi", 1 or 3 a head-up display (3 FCHUD) */
static HudDisplay hud_display_at(const unsigned char* l7) {          /* the HUD_DISPLAY_BYTES from +2968 on */
    HudDisplay d = {l7[HUDR_DISPLAY - HUDR_L7], (unsigned char)(hud_word(l7) == 1)};
    return d;
}
static HudDisplay hud_display_from(const unsigned char* o) { return hud_display_at(o + HUDR_L7); }
static int hud_display_pack(HudDisplay d) { return d.sel | d.l7 << 8; }
static HudDisplay hud_display_of(int packed) { HudDisplay d = {(unsigned char)(packed & 255), (unsigned char)(packed >> 8 & 1)}; return d; }
static int hud_symbols_for(HudDisplay d) { return d.sel == HUD_SEL_KOMBI ? HUD_FOR_KOMBI : d.l7 ? HUD_FOR_HUD_L7 : HUD_FOR_HUD; }
static int hud_junction_for(HudDisplay d) { return d.sel != HUD_SEL_HUD && d.sel != HUD_SEL_FCHUD ? HUD_FOR_KOMBI : d.l7 ? HUD_FOR_HUD_L7 : HUD_FOR_HUD; }
static int hud_lanes_for(HudDisplay d) {
    if (d.sel != HUD_SEL_HUD && d.sel != HUD_SEL_FCHUD) return d.l7 ? HUD_LANES_KOMBI_L7 : HUD_LANES_KOMBI;
    return d.l7 ? HUD_LANES_HUD_L7 : HUD_LANES_HUD;
}
/* How that navigation reaches the terminal: renderer +2824 its device, there +1932 the SetVisibility function (number at +24),
 * there +172 the connection: +16 the block, +84 its instance, +18 the device's address (0x7fff: none yet). */
enum { HUDR_DEVICE = 2824, HUDT_VISIBLE = 1932, HUDT_BYTES = 176, HUDC_BYTES = 88,
       HUDT_FKT_AT = 24, HUDT_CONN_AT = 172, HUDC_BLOCK = 16, HUDC_DEVICE = 18, HUDC_INSTANCE = 84, HUD_DEVICE_NONE = 0x7fff };
struct HudAddress { int known; unsigned block, instance, device; };
static unsigned long hud_connection_of(const unsigned char* fn) {
    return (fn[HUDT_FKT_AT] | fn[HUDT_FKT_AT + 1] << 8) == HUD_FKT_SHOW ? hud_word(fn + HUDT_CONN_AT) : 0;
}
static int hud_address_from(const unsigned char* c, HudAddress* to) {
    to->block = c[HUDC_BLOCK]; to->instance = c[HUDC_INSTANCE]; to->device = c[HUDC_DEVICE] | (unsigned)c[HUDC_DEVICE + 1] << 8;
    return to->known = to->block == HUD_FBLOCK && to->device && to->device != HUD_DEVICE_NONE;
}
/* BMW's drawer (CPHUDRGSDrawer, a static object): the middle its arrows are drawn around, from the display's size. Its
 * constructor has 160 x 160 and 42, 42 (0x089d58c4); the junction renderer's then tells it 126 x 126 (0x089e550c), and
 * the middle is a quarter of that, 31, 31, where the coding fGUIDING_KOMBI_HUD is 2, else half of it and 5, halved: 34, 34
 * (setDisplayResolution 0x089d5538). The 226 x 160 is another drawer's, the lane renderer's own. A point of BMW's arrow
 * is the middle plus half its shape's coordinates. */
enum { HUDD_MIDDLE = 0x09feb9a8 + 556, HUDD_SIZE = 0x09feb9a8 + 616 };
static int hud_middle_from(const unsigned char* m, HudAreas* to) {
    unsigned x = hud_word(m), y = hud_word(m + 4);
    if (x < 16 || x > 400 || y < 16 || y > 400) return 0;
    to->cx = (short)x; to->cy = (short)y;
    unsigned half = (x < y ? x : y) - 2;
    to->half = (unsigned char)(half < 38 ? half : 38);
    return 1;
}
/* A square for a picture where nothing better is known (a cluster of kind 2 whose frames or display were not read):
 * the display's middle and a quarter of it, 32 .. 94 of 126. Ours around the drawer's "middle" 31, 31 was drawn over
 * the distance and its unit (17 Dec 2026). BMW's own turn symbols are not in such a square: the map's symbol data
 * (style record "rgs", the vectors of the archive's first XVP chunk) has them around their own origin, which the
 * drawer puts at 62.5, 60 of 126 (twice as large, moved by 63, 58, halved, at 31), and a turn's arrow is turned about
 * that origin in steps of 15 degrees and reaches 54 from it. A cluster with both frames is not drawn by this square:
 * hud_full_frame and hud_small_spot. */
static int hud_square_from(const unsigned char* size, HudAreas* to) {
    unsigned w = hud_word(size), h = hud_word(size + 4);
    if (w < 64 || w > 400 || h < 64 || h > 400) return 0;
    to->cx = (short)(w / 2); to->cy = (short)(h / 2);
    to->half = (unsigned char)((w < h ? w : h) / 4);
    return 1;
}
/* Which of the two frames while a guidance runs. BMW's navigation, in a cluster with both (kind 2) that is not coded to
 * stay in the first, shows the second while the maneuver is far, the small one with the arrow and the distance, and
 * the first from 450 m before the maneuver, the full one with the next road, the lanes and the bar. Read in
 * CicHighEceUsaSecond:
 *  - showVorhinweis (0x089cac58), dynamic coding: "Switch to layout 2!" above 450, "Switch to layout 1!" from there.
 *  - The cluster's own request for a frame (0x089cf744): the second only above 450 ("No topframe switching in TF1
 *    situations !"), and never with the permanent coding. So the line holds for every coding but that one.
 *  - The 450 is metres: the coding fGUIDING_TIMING_KM (0x089d19ec) is permanent (+3680 = 2), not active (3), dynamic
 *    (1) or a number n (0), kept as n * 500 + 1 at +3076 and fGUIDING_TIMING_MLS * 805 + 1 at +3078, half kilometres
 *    and half miles in metres, and those are compared with the same distance (+3544) as the 450.
 * Seen in a 6WA cluster: the small frame 44 and 12 miles before a maneuver, the full one at 150 and 100 ft.
 * What BMW draws in the small frame is another picture than near the maneuver (hud_spot): the maneuver small, beside
 * the distance, and a large arrow towards it.
 * Here the same with the phone's metres; back to the small one only above HUD_FAR_M, so that a distance that goes up
 * and down around the line does not switch each time. Not told how far: the full one. */
enum { HUD_NEAR_M = 450, HUD_FAR_M = 500 };
static int hud_near(int* near, int metres) {
    if (metres < 0 || metres <= HUD_NEAR_M) *near = 1;
    else if (metres > HUD_FAR_M) *near = 0;
    return *near;
}
/* Which frame BMW starts a guidance in: 2 or 1. */
static int hud_frame_of(const unsigned char* o) { return o[HUDR_KIND] == HUD_KIND_TWO_FRAMES && o[HUDR_TIMING] != HUD_TIMING_PERMANENT ? 2 : 1; }
/* 1: *to has the cluster's own numbers for that frame; 0: BMW's navigation has none (then *to is untouched). */
static int hud_areas_from(const unsigned char* o, int frame, HudAreas* to) {
    static const short at[2][5] = {{HUDR_FRAME, HUDR_DIST, HUDR_UNIT, HUDR_ICON1, HUDR_ICON2},
                                   {HUDR_FRAME2, HUDR_DIST2, HUDR_UNIT2, HUDR_ICON2_1, HUDR_ICON2_2}};
    unsigned v[5], other = hud_word(o + at[frame != 2][0]);
    for (int i = 0; i < 5; ++i) v[i] = hud_word(o + at[frame == 2][i]);
    if (!v[0] || v[0] > 255 || !v[3] || v[3] > 255 || !v[4] || v[4] > 255 || v[3] == v[4] || v[3] == v[0] || v[4] == v[0]) return 0;
    to->area = (unsigned char)v[0]; to->a = (unsigned char)v[3]; to->b = (unsigned char)v[4];
    to->dist = (unsigned char)(v[1] < 256 ? v[1] : 0); to->unit = (unsigned char)(v[2] < 256 ? v[2] : 0);
    to->other = (unsigned char)(o[HUDR_KIND] == HUD_KIND_TWO_FRAMES && other < 256 && other != v[0] ? other : 0);
    to->colour = o[HUDR_KIND] == HUD_KIND_TWO_FRAMES ? HUD_COLOUR_HUD : HUD_COLOUR_KOMBI;        /* with a head-up display BMW draws in 4, else in 2 */
    unsigned st = hud_word(o + HUDR_STREET);
    int coded = hud_word(o + HUDR_STREET_IF_0) == 0 || hud_word(o + HUDR_STREET_IF_SET) != 0;
    to->street = (unsigned char)(frame != 2 && coded && st && st < 256 && st != v[0] && st != v[1] && st != v[2] &&
                                 st != v[3] && st != v[4] ? st : 0);
    return 1;
}
enum { HUD_X0 = 48, HUD_X1 = 124, HUD_Y0 = 37, HUD_Y1 = 107 };
enum { HUD_MAX_POLY = 24, HUD_MAX_CMD = 72, HUD_CMD_BYTES = 72 };
/* A text command: the area (2), 0, the characters (2 each), 0 0. The road is cut shorter: how much the cluster's area
 * holds is not known here (BMW's navigation sends it whole and cuts as many characters as the cluster's answer says did
 * not fit, then sends it again). */
enum { HUD_TEXT_MAX = (HUD_CMD_BYTES - 5) / 2, HUD_STREET_MAX = 24 };

struct HudPoly { int n; short xy[16]; };
struct HudPicture { int n; HudPoly p[HUD_MAX_POLY]; unsigned char c[HUD_MAX_POLY]; };    /* c: its colour, 0 the area's own */
enum { HUD_COLOUR_IS = 0x80 };                     /* in c: the colour is the rest of the byte, 0 too */
struct HudCmd { unsigned short fkt; unsigned char len; unsigned char b[HUD_CMD_BYTES]; };
struct HudQueue { int at, n; HudCmd c[HUD_MAX_CMD]; };

/* HmiMain reaches the MOST network through the navigation's gateway (MTP). In messages with operation 6, 7 or 8 that gateway
 * puts a number of its own in place of the sender handle, here the area (CicHighEceUsaSecond, 0x08260918), so a drawing
 * command loses its area. It leaves them alone if the header's subtype is 1, which HmiMain sets for a few functions of its
 * own only (0x08d083ce), so ours are put together here. The header as at 0x08d08294: length of it all, 2 (a MOST message),
 * subtype, address (HmiMain's own for a command, the device's for a report), block, instance, function, operation,
 * flags (1: not one of HmiMain's twelve listed functions). */
enum { HUD_GATE_HEAD = 12, HUD_GATE_BYTES = HUD_GATE_HEAD + HUD_CMD_BYTES };
static int hud_is_drawing(unsigned block, unsigned fkt, unsigned op) {
    return block == HUD_FBLOCK && op == HUD_OP_START_RESULT &&
           (fkt == HUD_FKT_SHOW || fkt == HUD_FKT_SWITCH || fkt == HUD_FKT_TEXT || fkt == HUD_FKT_COLOUR ||
            fkt == HUD_FKT_POLYGON || fkt == HUD_FKT_CLEAR || fkt == HUD_FKT_BAR);
}
/* The bytes to send, 0 if it does not fit. */
static unsigned hud_gate_message(unsigned char* to, unsigned address, unsigned block, unsigned instance, unsigned fkt, unsigned op,
                                 const unsigned char* data, unsigned len) {
    if (!data || len < 2 || len > HUD_CMD_BYTES) return 0;
    unsigned all = HUD_GATE_HEAD + len;
    to[0] = (unsigned char)(all >> 8); to[1] = (unsigned char)all; to[2] = 2; to[3] = 1;
    to[4] = (unsigned char)(address >> 8); to[5] = (unsigned char)address; to[6] = (unsigned char)block; to[7] = (unsigned char)instance;
    to[8] = (unsigned char)(fkt >> 8); to[9] = (unsigned char)fkt; to[10] = (unsigned char)op; to[11] = 1;
    for (unsigned i = 0; i < len; ++i) to[HUD_GATE_HEAD + i] = data[i];
    return all;
}

/* HmiMain's code that is called or wrapped: where it is in the build it was read from, its length and what its bytes add
 * up to (FNV-1a). It is used only if the same bytes are there. */
struct HudCode { unsigned long at; unsigned bytes, fnv; };
static unsigned hud_fnv(const unsigned char* p, unsigned n) {
    unsigned h = FNV1A_BASIS;
    for (unsigned i = 0; i < n; ++i) h = ((h ^ p[i]) * FNV1A_PRIME) & 0xffffffffu;
    return h;
}
/* Is code of that many bytes at that address inside the program's code (lo .. hi)? Asked before any of it is read. */
static int hud_code_in(unsigned long at, unsigned bytes, unsigned long lo, unsigned long hi) {
    return lo && hi > lo && !(at & 1UL) && at >= lo && at < hi && bytes <= hi - at;
}
/* 1024 * sin, every 15 degrees */
static int hud_sin(int deg) {
    static const short q[7] = {0, 265, 512, 724, 887, 989, 1024};
    while (deg < 0) deg += 360;
    deg %= 360;
    int i = deg / 15 % 12, s = i <= 6 ? q[i] : q[12 - i];
    return deg < 180 ? s : -s;
}
static int hud_cos(int deg) { return hud_sin(deg + 90); }
static int hud_div(int v) { return v >= 0 ? (v + 512) / 1024 : -((-v + 512) / 1024); }
/* A point: from (cx, cy), along up to the direction (degrees clockwise, 0 up), side to its right. */
static void hud_pt(HudPoly* p, int cx, int cy, int deg, int along, int side) {
    int x = cx + hud_div(along * hud_sin(deg) + side * hud_cos(deg));
    int y = cy + hud_div(-along * hud_cos(deg) + side * hud_sin(deg));
    p->xy[2 * p->n] = (short)x; p->xy[2 * p->n + 1] = (short)y; ++p->n;
}
static HudPoly* hud_add(HudPicture* d) { HudPoly* p = &d->p[d->n < HUD_MAX_POLY ? d->n++ : HUD_MAX_POLY - 1]; p->n = 0; return p; }
static void hud_bar(HudPicture* d, int cx, int cy, int deg, int from, int to, int half) {
    HudPoly* p = hud_add(d);
    hud_pt(p, cx, cy, deg, from, -half); hud_pt(p, cx, cy, deg, to, -half);
    hud_pt(p, cx, cy, deg, to, half); hud_pt(p, cx, cy, deg, from, half);
}
static void hud_head(HudPicture* d, int cx, int cy, int deg, int from, int to, int half) {
    HudPoly* p = hud_add(d);
    hud_pt(p, cx, cy, deg, from, -half); hud_pt(p, cx, cy, deg, to, 0); hud_pt(p, cx, cy, deg, from, half);
}
static void hud_dot(HudPicture* d, int cx, int cy, int r) {
    HudPoly* p = hud_add(d);
    for (int i = 0; i < 8; ++i) hud_pt(p, cx, cy, 45 * i, r, 0);
}
static void hud_ring(HudPicture* d, int cx, int cy, int in, int out) {
    for (int i = 0; i < 8; ++i) {
        HudPoly* p = hud_add(d);
        hud_pt(p, cx, cy, 45 * i, in, 0); hud_pt(p, cx, cy, 45 * i, out, 0);
        hud_pt(p, cx, cy, 45 * i + 45, out, 0); hud_pt(p, cx, cy, 45 * i + 45, in, 0);
    }
}
static void hud_poly(HudPicture* d, int n, const short* xy) {
    HudPoly* p = hud_add(d);
    for (int i = 0; i < 2 * n && i < 16; ++i) p->xy[i] = xy[i];
    p->n = n < 8 ? n : 8;
}
enum { HUD_NOTHING, HUD_TURN, HUD_U_LEFT, HUD_U_RIGHT, HUD_ROUND, HUD_ARRIVE,
       HUD_FORK, HUD_EXIT, HUD_MERGE, HUD_ARRIVE_SIDE, HUD_FERRY, HUD_KINDS,
       HUD_TEST_CHART = HUD_KINDS };               /* no maneuver's: the test's colour chart (hud_chart) */
/* What to draw for the phone's maneuver kind (iAP2 0x5202 parameter 3); *deg: the turn, clockwise from straight on.
 *
 * The kind decides the picture and its side, as on the phone's own display. The angle of the way out (parameter 11) is the
 * shape of the junction: at a fork where the road bends it can point to the other side ("keep left" with +80 was drawn as a
 * turn to the right, 18 Dec 2026). It is used only where the kind has no direction: at a roundabout, and for a kind that
 * is not in this list.
 *    0 no turn            1 left               2 right              3 straight on        4 U-turn
 *    5 follow the road    6 into roundabout    7 out of roundabout  8 off ramp           9 on ramp
 *   10 end of navigation 11 start             12 destination       13 keep left         14 keep right
 *   15 onto a ferry      16 off a ferry       17 change ferry      18 start with U-turn 19 U-turn at roundabout
 *   20 left at the end   21 right at the end  22 off ramp left     23 off ramp right    24 destination left
 *   25 destination right 26 U-turn when possible                   27 end of directions
 *   28..46 roundabout, exit 1..19             47 sharp left        48 sharp right       49 slight left
 *   50 slight right      51 change highway    52 change highway left                    53 change highway right */
enum { IAP2_MANEUVER_START = 11 };
static int hud_kind(int type, int has_angle, int angle, int left_hand, int* deg) {
    int k = HUD_TURN, a = 0, by_angle = 0;
    const int slip = left_hand ? -1 : 1;                 /* the side of slip roads, and of the way out of a roundabout */
    if (!has_angle || angle < -180 || angle > 180) has_angle = 0;
    switch (type) {
    case 0: case 3: case 5: case 11: case 51: break;
    case 1: case 20: a = -90; break;
    case 2: case 21: a = 90; break;
    case 49: a = -45; break;
    case 50: a = 45; break;
    case 47: a = -135; break;
    case 48: a = 135; break;
    case 13: case 52: k = HUD_FORK; a = -30; break;
    case 14: case 53: k = HUD_FORK; a = 30; break;
    case 8: k = HUD_EXIT; a = 45 * slip; break;
    case 22: k = HUD_EXIT; a = -45; break;
    case 23: k = HUD_EXIT; a = 45; break;
    case 9: k = HUD_MERGE; a = -30 * slip; break;        /* from the slip road's side towards the road */
    case 4: case 18: case 26: k = left_hand ? HUD_U_RIGHT : HUD_U_LEFT; break;
    case 10: case 12: case 27: k = HUD_ARRIVE; break;
    case 24: k = HUD_ARRIVE_SIDE; a = -90; break;
    case 25: k = HUD_ARRIVE_SIDE; a = 90; break;
    case 15: case 16: case 17: k = HUD_FERRY; break;
    case 6: k = HUD_ROUND; by_angle = 1; break;
    case 7: k = HUD_ROUND; a = 45 * slip; by_angle = 1; break;
    case 19: k = HUD_ROUND; a = -135 * slip; break;      /* back out beside the way in */
    default:
        if (type >= 28 && type <= 46) {                  /* without an angle: exit 1 to the near side, 2 ahead, 3 across */
            int n = type - 27;
            k = HUD_ROUND; by_angle = 1;
            a = n == 1 ? 90 * slip : n == 2 ? 0 : n == 3 ? -90 * slip : -135 * slip;
        } else if (has_angle) by_angle = 1;
        else k = HUD_NOTHING;
    }
    if (by_angle && has_angle) {
        a = (angle + (angle >= 0 ? 7 : -7)) / 15 * 15;
        if (k == HUD_TURN && (a == 15 || a == -15)) a *= 2;                  /* too close to straight on to see */
        if (k == HUD_TURN && (a > 150 || a < -150)) k = a > 0 ? HUD_U_RIGHT : HUD_U_LEFT;
    }
    *deg = k == HUD_U_LEFT || k == HUD_U_RIGHT || k == HUD_ARRIVE || k == HUD_FERRY || k == HUD_NOTHING ? 0 : a;
    return k;
}
/* The turn's picture: its stem's line, and where it turns (sharp: further up); hud_draw_roads draws from there too. */
enum { HUD_TURN_CX = 86, HUD_TURN_CY = 70, HUD_SHARP_CY = 56 };
static void hud_draw(HudPicture* d, int kind, int deg) {
    const int cx = HUD_TURN_CX, s = deg < 0 ? -1 : 1;
    d->n = 0;
    for (int i = 0; i < HUD_MAX_POLY; ++i) d->c[i] = 0;
    if (kind == HUD_TURN && !deg) { hud_bar(d, cx, 107, 0, 0, 48, 6); hud_head(d, cx, 107, 0, 46, 70, 16); }
    else if (kind == HUD_TURN) {
        int sharp = deg > 90 || deg < -90, cy = sharp ? HUD_SHARP_CY : HUD_TURN_CY;
        hud_bar(d, cx, 107, 0, 0, 107 - cy, 6); hud_dot(d, cx, cy, 6);
        if (sharp) { hud_bar(d, cx, cy, deg, 0, 30, 6); hud_head(d, cx, cy, deg, 28, 44, 11); }   /* clear of the stem */
        else { hud_bar(d, cx, cy, deg, 0, 20, 6); hud_head(d, cx, cy, deg, 18, 36, 14); }
    } else if (kind == HUD_U_LEFT || kind == HUD_U_RIGHT) {
        int u = kind == HUD_U_LEFT ? -1 : 1, x0 = cx - 14 * u, x1 = cx + 14 * u;
        hud_bar(d, x0, 107, 0, 0, 58, 6); hud_bar(d, cx, 49, 90, -20, 20, 6);
        hud_bar(d, x1, 49, 180, 0, 28, 6); hud_head(d, x1, 49, 180, 26, 48, 14);
    } else if (kind == HUD_ROUND) {
        hud_ring(d, cx, 72, 9, 16); hud_bar(d, cx, 107, 0, 0, 20, 5);
        if (deg > 135 || deg < -135) deg = deg > 0 ? 135 : -135;       /* beside the way in */
        hud_bar(d, cx, 72, deg, 15, 23, 5); hud_head(d, cx, 72, deg, 21, 35, deg >= 120 || deg <= -120 ? 8 : 11);
    } else if (kind == HUD_ARRIVE) { hud_ring(d, cx, 72, 22, 30); hud_dot(d, cx, 72, 11); }
    else if (kind == HUD_FORK) {                           /* two ways on: ours with the arrow, the other one thin */
        hud_bar(d, cx, 107, 0, 0, 31, 6); hud_dot(d, cx, 76, 6);
        hud_bar(d, cx, 76, -30 * s, 0, 30, 3);
        hud_bar(d, cx, 76, 30 * s, 0, 24, 6); hud_head(d, cx, 76, 30 * s, 22, 42, 14);
    } else if (kind == HUD_EXIT) {                         /* the road goes on thin, we leave it */
        hud_bar(d, cx, 107, 0, 0, 33, 6); hud_dot(d, cx, 74, 6);
        hud_bar(d, cx, 74, 0, 0, 38, 3);
        hud_bar(d, cx, 74, 45 * s, 0, 24, 6); hud_head(d, cx, 74, 45 * s, 22, 42, 14);
    } else if (kind == HUD_MERGE) {                        /* from beside the road (thin) onto it; s: the way we move */
        int x0 = cx - 16 * s;
        hud_bar(d, cx, 107, 0, 0, 50, 3);
        hud_bar(d, x0, 107, 0, 0, 22, 6); hud_dot(d, x0, 85, 6);
        hud_bar(d, x0, 85, 30 * s, 0, 32, 6); hud_dot(d, cx, 57, 6);
        hud_bar(d, cx, 57, 0, 0, 8, 6); hud_head(d, cx, 57, 0, 6, 28, 15);
    } else if (kind == HUD_ARRIVE_SIDE) {                  /* the place beside the road */
        int x0 = cx - 12 * s, x1 = cx + 16 * s;
        hud_bar(d, x0, 107, 0, 0, 40, 6); hud_head(d, x0, 107, 0, 38, 62, 15);
        hud_ring(d, x1, 62, 9, 15); hud_dot(d, x1, 62, 5);
    } else if (kind == HUD_FERRY) {
        static const short hull[8] = {52, 82, 120, 82, 108, 98, 64, 98}, cabin[8] = {66, 68, 104, 68, 104, 79, 66, 79},
                           funnel[8] = {80, 54, 92, 54, 92, 65, 80, 65};
        hud_poly(d, 4, hull); hud_poly(d, 4, cabin); hud_poly(d, 4, funnel);
        hud_bar(d, 86, 104, 90, -34, 34, 2);
    }
}

/* ---- commands ---- */
static HudCmd* hud_cmd(HudQueue* q, unsigned fkt, unsigned area) {
    if (q->n >= HUD_MAX_CMD) return 0;
    HudCmd* c = &q->c[(q->at + q->n++) % HUD_MAX_CMD];
    c->fkt = (unsigned short)fkt; c->len = 2; c->b[0] = 0; c->b[1] = (unsigned char)area;
    return c;
}
static void hud_u8(HudCmd* c, int v) { if (c && c->len < HUD_CMD_BYTES) c->b[c->len++] = (unsigned char)v; }
static void hud_u16(HudCmd* c, int v) { hud_u8(c, v >> 8 & 0xff); hud_u8(c, v & 0xff); }
static void hud_show(HudQueue* q, unsigned area, int on) { if (area) hud_u8(hud_cmd(q, HUD_FKT_SHOW, area), on ? 1 : 0); }
static void hud_clear(HudQueue* q, unsigned area) { hud_cmd(q, HUD_FKT_CLEAR, area); }
static void hud_text(HudQueue* q, unsigned area, const char* s) {
    if (!area) return;
    HudCmd* c = hud_cmd(q, HUD_FKT_TEXT, area);
    hud_u8(c, 0);
    for (int i = 0; s[i] && i < 8; ++i) hud_u16(c, (unsigned char)s[i]);
    hud_u16(c, 0);
}
/* Text of UTF-16 characters (the road's name). */
static void hud_text16(HudQueue* q, unsigned area, const unsigned short* u, int n) {
    if (!area) return;
    HudCmd* c = hud_cmd(q, HUD_FKT_TEXT, area);
    hud_u8(c, 0);
    for (int i = 0; i < n && i < HUD_TEXT_MAX; ++i) hud_u16(c, u[i]);
    hud_u16(c, 0);
}
/* UTF-8 to UTF-16, at most max characters; what is not a character of the BMP, and control characters, become '?'.
 * Returns how many were written. */
static int hud_utf16(const char* s, unsigned short* to, int max) {
    const unsigned char* p = (const unsigned char*)s;
    int n = 0;
    while (*p && n < max) {
        unsigned c = *p++, need = 0, min = 0;
        if (c >= 0xf0 && c < 0xf8) { c &= 0x07; need = 3; min = 0x10000; }
        else if (c >= 0xe0 && c < 0xf0) { c &= 0x0f; need = 2; min = 0x800; }
        else if (c >= 0xc0 && c < 0xe0) { c &= 0x1f; need = 1; min = 0x80; }
        else if (c >= 0x80) c = '?';                   /* a continuation byte on its own, or 0xf8.. */
        unsigned i = 0;
        for (; i < need && (*p & 0xc0) == 0x80; ++i) c = c << 6 | (*p++ & 0x3f);
        if (i < need || (need && c < min) || c > 0xffff || (c >= 0xd800 && c < 0xe000)) c = '?';
        if (c == '\t' || c == 0xa0) c = ' ';
        else if (c < 0x20 || c == 0x7f) c = '?';
        to[n++] = (unsigned short)c;
    }
    return n;
}
/* A road's name made to fit max characters. u has n of them, converted with room for max + 1, so n > max means it is
 * longer: then it is cut at the last space after half of max if there is one, else at max. Spaces at the end go. */
static int hud_street_fit(const unsigned short* u, int n, int max) {
    if (n > max) {
        int cut = max;
        while (cut > max / 2 && u[cut] != ' ') --cut;  /* u[max]: the first character that did not fit */
        n = cut > max / 2 ? cut : max;
    }
    while (n && u[n - 1] == ' ') --n;
    return n;
}
static void hud_switch(HudQueue* q, unsigned from, unsigned to) { hud_u16(hud_cmd(q, HUD_FKT_SWITCH, from), (int)to); }
/* The frame comes up, as BMW's does when a guidance starts: the first arrow area off, the second on, both empty, then the
 * frame instead of the other one. The second arrow area is the one on show then. */
static void hud_begin(HudQueue* q) {
    hud_clear(q, HUD_BUF_A); hud_clear(q, HUD_BUF_B);
    hud_show(q, HUD_BUF_A, 0); hud_show(q, HUD_BUF_B, 1);
    hud_show(q, HUD_DIST, 1); hud_show(q, HUD_UNIT, 1); hud_show(q, HUD_STREET, 1);
    if (g_hud_at.other) hud_switch(q, g_hud_at.other, HUD_AREA);
    hud_show(q, HUD_AREA, 1);
}
static void hud_end(HudQueue* q) {
    hud_clear(q, HUD_BUF_A); hud_clear(q, HUD_BUF_B);
    hud_text(q, HUD_DIST, ""); hud_text(q, HUD_UNIT, ""); hud_text(q, HUD_STREET, "");
    hud_show(q, HUD_AREA, 0);
}
/* Draws into the buffer that is not shown, then shows it. Returns the buffer shown. */
/* The picture moved to the middle of its square, and made smaller if it is larger than that. */
struct HudFit { int x, y, size; };                 /* x, y: twice the middle; size: the larger side */
static HudFit hud_fit_of(const HudPicture* d) {
    int lo[2] = {9999, 9999}, hi[2] = {-9999, -9999};
    for (int i = 0; i < d->n; ++i)
        for (int k = 0; k < 2 * d->p[i].n; ++k) {
            int v = d->p[i].xy[k];
            if (v < lo[k & 1]) lo[k & 1] = v;
            if (v > hi[k & 1]) hi[k & 1] = v;
        }
    HudFit f = {lo[0] + hi[0], lo[1] + hi[1], hi[0] - lo[0] > hi[1] - lo[1] ? hi[0] - lo[0] : hi[1] - lo[1]};
    if (f.size < 2 * g_hud_at.half && !g_hud_at.grow) f.size = 2 * g_hud_at.half;
    return f;
}
static int hud_fit(int v, int mid2, int size, int to, int half) {
    int r = (2 * v - mid2) * half;
    return to + (r >= 0 ? r + size / 2 : r - size / 2) / size;
}
/* Where a picture goes: the square around the middle, or, small, the place of BMW's advance notice.
 * Far from a maneuver BMW's navigation shows two things in the small frame (photos of a 6WA cluster, 44 and 12 miles
 * before a maneuver): the maneuver itself as a small picture to the right of the distance (its "Vorhinweis"), and
 * under it a large hollow arrow that points to where the maneuver is. Both are one symbol of the map's data, number
 * 11 (style record "rgs", read in the map and in the interpreter 0x0948d438): it moves up by 30, draws one of the
 * small vectors 0x22 .. 0x2c, moves back, and draws a large arrow (vector 1, and vector 3 in a dark colour inside
 * it) turned about 0, 14 by the direction the symbol carries, in steps of a sixteenth of a turn in the map's data.
 * That this direction is the bearing to the maneuver is taken from the photos, not read. That arrow is not drawn here: the
 * phone tells how far the maneuver is and what it is, not where (0x5201 and 0x5202 have no position and no bearing),
 * and an arrow that always pointed ahead would say something that is not known.
 * The small picture's place is that of BMW's small arrow "ahead" in frame 2 (vector 0x22, one path of 8 points,
 * -9.8125 .. 10.25 across and -27.9375 .. 0 down):
 *  - A symbol's vector is made twice as large, moved by 63, 58 (52, 58 where the display in use is not the cluster's
 *    own; with L7 there 1.18 by 1.1 and 72, 28), halved and put at the drawer's middle, 31 (drawRGS 0x089d2be4;
 *    hud_display_from). (The large arrow's two vectors can be moved 5 more for each point: not of concern here.)
 *  - Frame 2's copy of a small vector is moved right by a number for each of its points, 7 for 0x22 ("PreAdvice ID
 *    %d moved right by %d units", table 0x089d3388, in the loop over the points 0x089d3298 .. 0x089d3440): 56 here.
 *  - So of 126 it is 80.7 .. 100.75 by 2.1 .. 30 (75.2 .. 95.25 across for the other display). The photos gave a
 *    picture about 27 wide around 91, 15 before this was read.
 *  - With L7 and another display than the cluster's own, BMW draws arrows of its own instead (0x089d6ea0). The one
 *    for "ahead" has its points as numbers in its code (0x089d6d24), frame 2's 31 further right and 6 higher than
 *    frame 1's: 91 .. 105 by 2 .. 21.
 * BMW's other small vectors are other sizes and are moved by other numbers; the picture here is one square for all.
 * BMW shows its own only as its coding says (showVorhinweis); here it is there all the time the small frame is. */
enum { HUD_PRE_X0 = -157, HUD_PRE_X1 = 164, HUD_PRE_Y0 = -447, HUD_PRE_Y1 = 0, HUD_PRE_UNIT = 16,     /* vector 0x22, sixteenths */
       HUD_PRE_UP = 30, HUD_PRE_RIGHT = 7 * 8, HUD_SYM_SCALE = 2, HUD_SYM_X = 63, HUD_SYM_X_HUD = 52, HUD_SYM_Y = 58 };
struct HudSpot { int cx, cy, half; };
static int hud_round_div(int n, int d) { return n >= 0 ? (n + d / 2) / d : -((-n + d / 2) / d); }
static HudSpot hud_small_spot(int display_w, int display_h, int symbols_for) {
    HudSpot s = {98, 12, 10};                              /* L7 and another display: BMW's own drawing, as sent */
    if (symbols_for == HUD_FOR_HUD_L7) return s;
    int move = HUD_PRE_UNIT * ((symbols_for == HUD_FOR_HUD ? HUD_SYM_X_HUD : HUD_SYM_X) + HUD_PRE_RIGHT);
    int x0 = HUD_SYM_SCALE * HUD_PRE_X0 + move, x1 = HUD_SYM_SCALE * HUD_PRE_X1 + move;          /* sixteenths, not halved yet */
    int y0 = HUD_SYM_SCALE * (HUD_PRE_Y0 - HUD_PRE_UNIT * HUD_PRE_UP) + HUD_PRE_UNIT * HUD_SYM_Y;
    int y1 = HUD_SYM_SCALE * (HUD_PRE_Y1 - HUD_PRE_UNIT * HUD_PRE_UP) + HUD_PRE_UNIT * HUD_SYM_Y;
    int w = x1 - x0, h = y1 - y0, unit = 2 * HUD_PRE_UNIT;                                         /* the halving */
    s.cx = (display_w >> 2) + hud_round_div(x0 + x1, 2 * unit);
    s.cy = (display_h >> 2) + hud_round_div(y0 + y1, 2 * unit);
    s.half = ((w > h ? w : h) + 2 * unit - 1) / (2 * unit);
    if (s.cy < s.half) s.cy = s.half;                      /* a display lower than BMW's: not above its edge */
    return s;
}
/* That spot once the display was read (half 0: not); else the place measured in the photos from the square: 0.9 of its
 * half to the right of the middle, 1.5 above it, 0.43 of its size. */
static HudSpot g_hud_small = {0, 0, 0};
enum { HUD_SMALL_X = 90, HUD_SMALL_Y = -150, HUD_SMALL_SIZE = 43 };       /* hundredths of the square's half */
static HudSpot hud_spot(int small) {
    HudSpot s = {g_hud_at.cx, g_hud_at.cy, g_hud_at.half};
    if (small && g_hud_small.half) return g_hud_small;
    if (small) {
        s.cx += g_hud_at.half * HUD_SMALL_X / 100; s.cy += g_hud_at.half * HUD_SMALL_Y / 100;
        s.half = g_hud_at.half * HUD_SMALL_SIZE / 100;
        if (s.cy < s.half) s.cy = s.half;                  /* an area lower than BMW's: not above its edge */
    }
    return s;
}
static unsigned hud_picture(HudQueue* q, unsigned shown, const HudPicture* d, int small) {
    unsigned next = shown == HUD_BUF_A ? HUD_BUF_B : HUD_BUF_A;
    HudFit f = hud_fit_of(d);
    HudSpot at = hud_spot(small);
    hud_clear(q, next);
    int colour = -1;
    for (int i = 0; i < d->n; ++i) {
        int want = d->c[i] & HUD_COLOUR_IS ? d->c[i] & 0x7f : d->c[i] ? d->c[i] : g_hud_at.colour;
        if (want != colour) { colour = want; hud_u8(hud_cmd(q, HUD_FKT_COLOUR, next), colour); }
        HudCmd* c = hud_cmd(q, HUD_FKT_POLYGON, next);
        hud_u16(c, i + 1); hud_u8(c, 3); hud_u8(c, d->p[i].n);
        for (int k = 0; k < d->p[i].n; ++k) {
            hud_u16(c, hud_fit(d->p[i].xy[2 * k], f.x, f.size, at.cx, at.half));
            hud_u16(c, hud_fit(d->p[i].xy[2 * k + 1], f.y, f.size, at.cy, at.half));
        }
    }
    hud_switch(q, shown, next);
    hud_clear(q, shown);
    return next;
}
/* The turn picture in the full frame of a cluster with both frames (kind 2): in the box that BMW's own junction view has
 * there, which is larger than the square above. Read in CicHighEceUsaSecond and in the map:
 *  - Near a maneuver BMW's navigation draws the junction and the way through it in place of the symbol (its "IZ":
 *    CPHUDIZRenderer, drawIZ 0x089e2f60, "switching to IZ-mode" 0x089e5a00). Each point is moved and then made
 *    smaller (roads 0x089e2808, the way 0x089e4368, its arrow 0x089e1e8c, the same numbers in each), then halved and
 *    put at the drawer's middle (0x089d52a8), which is a quarter of the display (0x089d5538): 31, 31 of 126.
 *      the cluster's own display: moved by -65, -50, 0.95 as large (a roundabout -65, -45 and 0.9)
 *      a head-up display:         moved by -68, -65, 0.92 x 0.95 as large (a roundabout -67, -60 and 0.85)
 *      a head-up display, L7:     moved by 6, -80, 0.5 as wide and 0.56 as high (a roundabout -2, -78, 0.95 x 0.58)
 *    Its roundabout's circle is sent at 61, 65, at 57, 58 or at 66, 43 (0x089e1094).
 *  - The points come from the map: its style record "izview_kombi" (Road Map North America Premium 2023) has the
 *    junction at 130, 121 and keeps the way and its arrow inside 2, 2 .. 256, 238; the record for an L7 head-up
 *    display, "HUDL7_iz", has the same two. Through the above that is, of 126:
 *      the cluster's own display: the junction at 62, 65, the box 1 .. 122 by 8 .. 120
 *      a head-up display:         the junction at 58, 55, the box 2 .. 113 by 3 .. 107
 *      a head-up display, L7:     the junction at 65, 42, the box 33 .. 97 by 9 .. 75
 *    Another map's record may differ; the plugin cannot read it.
 *  - Photos of a 6WA cluster's own display, measured against this file's own test arrow, show BMW's crossroads 121
 *    wide and 114 high, which is that box, but 6 lower (14 .. 128). The numbers of the code are used here; why the
 *    photos' measure is lower by that much is not known. (BMW's roads are in the symbols' areas, as the picture here
 *    is.) BMW's turn symbol, which it shows where it has no junction view for the maneuver ("no IZ found or
 *    showBargraph=false", 0x089e5a00), reaches about as far: 54 around 62.5, 60 (hud_square_from).
 * The picture here is put in the square in that box's middle and made as large as it (grow); a roundabout's is not
 * told apart. */
enum { HUD_IZ_X0 = 2, HUD_IZ_Y0 = 2, HUD_IZ_X1 = 256, HUD_IZ_Y1 = 238 };       /* the map's box for the way and its arrow */
struct HudIz { short move_x, move_y, scale_x, scale_y; };                     /* scale: thousandths, the halving in it */
static const HudIz kHudIz[3] = {{-65, -50, 475, 475}, {-68, -65, 437, 437}, {6, -80, 250, 280}};       /* by HUD_FOR_... */
/* As BMW's point function rounds (0x089d5268): the whole of middle + half the point, a half away from 0. */
static int hud_iz(int v, int move, int scale, int middle) {
    int t = middle * 1000 + (v + move) * scale;
    return t >= 0 ? (t + 500) / 1000 : -((-t + 500) / 1000);
}
static void hud_full_frame(HudAreas* f, int display_w, int display_h, int junction_for) {
    const HudIz& z = kHudIz[junction_for == HUD_FOR_HUD || junction_for == HUD_FOR_HUD_L7 ? junction_for : HUD_FOR_KOMBI];
    int x0 = hud_iz(HUD_IZ_X0, z.move_x, z.scale_x, display_w >> 2), x1 = hud_iz(HUD_IZ_X1, z.move_x, z.scale_x, display_w >> 2);
    int y0 = hud_iz(HUD_IZ_Y0, z.move_y, z.scale_y, display_h >> 2), y1 = hud_iz(HUD_IZ_Y1, z.move_y, z.scale_y, display_h >> 2);
    f->cx = (short)((x0 + x1) / 2); f->cy = (short)((y0 + y1) / 2);
    f->half = (unsigned char)((x1 - x0 < y1 - y0 ? x1 - x0 : y1 - y0) / 2);
    f->grow = 1;
}
/* The test's colour chart (arrowtest.on): what each colour number is in this cluster, at one look. A square for each of
 * the numbers 0 to 19, five in a row from the upper left (0 to 4, 5 to 9, 10 to 14, 15 to 19), in a thin frame in the
 * area's own colour. A number the cluster has no colour for leaves its place empty, and the frame tells which place:
 * it is the square a picture is put in (hud_spot), so the photo also shows where that square is.
 * Twenty numbers: BMW's navigation in the CIC uses 2 to 7 and 9 (the lanes, its junctions, drawRGS); a cluster in an
 * NBT car is told to take a colour's number up to 19 and, a 6WA, to show nothing from 12 on (valinet/nbt-aacp,
 * docs/CLUSTER-HUDTERMINAL.md and CLUSTER-GUIDANCE.md, whose own colour test this follows). What a number looks like
 * goes by day and by night. */
enum { HUD_CHART_COLOURS = 20, HUD_CHART_ROW = 5 };
static void hud_chart_rect(HudPicture* d, int c, int x0, int y0, int x1, int y1) {
    if (d->n >= HUD_MAX_POLY) return;
    HudPoly* p = &d->p[d->n]; d->c[d->n++] = (unsigned char)c;
    p->xy[0] = (short)x0; p->xy[1] = (short)y0; p->xy[2] = (short)x1; p->xy[3] = (short)y0;
    p->xy[4] = (short)x1; p->xy[5] = (short)y1; p->xy[6] = (short)x0; p->xy[7] = (short)y1;
    p->n = 4;
}
static void hud_chart(HudPicture* d) {
    d->n = 0;
    for (int i = 0; i < HUD_MAX_POLY; ++i) d->c[i] = 0;
    hud_chart_rect(d, 0, 0, 0, 100, 2); hud_chart_rect(d, 0, 0, 98, 100, 100);         /* the frame: 100 x 100 */
    hud_chart_rect(d, 0, 0, 2, 2, 98); hud_chart_rect(d, 0, 98, 2, 100, 98);
    for (int n = 0; n < HUD_CHART_COLOURS; ++n) {
        int x = 4 + 19 * (n % HUD_CHART_ROW), y = 4 + 24 * (n / HUD_CHART_ROW);
        hud_chart_rect(d, HUD_COLOUR_IS | n, x, y, x + 16, y + 20);
    }
}
/* The other roads of the junction, with the turn's picture: BMW's own picture is the junction as its map has it, the
 * roads grey and the way white on them. The phone tells the roads' directions only (iAP2 0x5202 parameter 10,
 * JunctionElementAngle), so each is a band from where the turn is, as wide as the way, with the way drawn over them.
 * Their colour is BMW's for them. Its picture of a junction is drawn by code of its own in CicHighEceUsaSecond, the
 * roads by 0x089e2f60 and the way by 0x089e4368: the roads' lines in colour 3 and then once more in 2, the way in 4.
 * A photo of it in a 6WA cluster, measured: the roads are the grey of the lanes' ground, which is 3 as well
 * (HUD_LANE_SURFACE) and of the bar's empty part, with thin light edges; the way is white. So in a cluster where the
 * way is 4 the roads are 3; the light edges are left out. In another cluster the roads have the way's colour and are
 * told from it by being drawn first.
 * (BMW's symbols have another rule, drawRGS 0x089d2be4: 9 for their dark shapes in such a cluster. The roads here were
 * first given that 9: it is the symbols', not this picture's.)
 * The directions are taken as the way out is: clockwise from straight on. Left out: a road within 30 degrees of the
 * way out, and the road the car comes on. With CPLSET/junction.on. */
enum { HUD_JUNCTION_ROADS = 6, HUD_ROAD_COLOUR = 3, HUD_ROAD_LONG = 30, HUD_ROAD_HALF = 6 };
static int hud_road_deg(int a) {
    a = ((a % 360) + 540) % 360 - 180;
    return a >= 0 ? (a + 7) / 15 * 15 : -((-a + 7) / 15 * 15);
}
static void hud_draw_roads(HudPicture* d, int kind, int deg, const short* road, int n) {
    hud_draw(d, kind, deg);
    if (kind != HUD_TURN) return;
    const HudPicture way = *d;
    const int cx = HUD_TURN_CX, cy = !deg ? 76 : deg > 90 || deg < -90 ? HUD_SHARP_CY : HUD_TURN_CY;
    const int colour = g_hud_at.colour == HUD_COLOUR_HUD ? HUD_ROAD_COLOUR : 0;
    d->n = 0;
    for (int i = 0; i < n && d->n < HUD_JUNCTION_ROADS; ++i) {
        int a = hud_road_deg(road[i]), off = a - deg;
        if (off > 180) off -= 360;
        if (off < -180) off += 360;
        if (off > -30 && off < 30) continue;               /* the way out, or too near it to tell from it */
        if (a > 150 || a < -150) continue;                 /* the road the car comes on: the stem */
        int twice = 0;
        for (int k = 0; k < i; ++k) if (hud_road_deg(road[k]) == a) twice = 1;
        if (twice) continue;
        hud_bar(d, cx, cy, a, 0, HUD_ROAD_LONG, HUD_ROAD_HALF);
        d->c[d->n - 1] = (unsigned char)colour;
    }
    for (int i = 0; i < way.n && d->n < HUD_MAX_POLY; ++i) { d->p[d->n] = way.p[i]; d->c[d->n] = 0; ++d->n; }     /* the way, over the roads */
}
static unsigned hud_roads_sig(const short* road, int n) {
    unsigned h = FNV1A_BASIS;
    for (int i = 0; i < n; ++i) h = ((h ^ (unsigned)(hud_road_deg(road[i]) + 512)) * FNV1A_PRIME) & 0xffffffffu;
    return n > 0 ? (h ? h : 1) : 0;
}
/* ---- the distance bar ---- */
/* BMW's navigation has a bar beside the turn's picture in the full frame ("Bargraph", HUDR_BARGRAPH): the cluster draws
 * it, the navigation only says how full it is. Read in CicHighEceUsaSecond:
 *  - The command is function 0x227 of the cluster's block (its sender object is made at 0x089f15e8, the 19th of the
 *    block's functions; 0x226 and 0x229 beside it set the bar up, which BMW's navigation has done when the cluster
 *    came up: setBargraphAttributes 0x089c9ff4). After the area it takes a number of four bytes and a signed byte:
 *    the renderer (0x089e7270) sets the value and then 2. The same pair, number and signed byte, is three times in
 *    0x229, where BMW sets 0 / 0, 255 / 2 and 0 / 0: the bar goes from 0 to 255, with that 2.
 *    That the number is four bytes is taken from its place among the setters (bool, signed byte, byte, word, .., this
 *    one) and from its constructor comparing whole ints (0x080adfa0). A capture of BMW's navigation in an NBT car,
 *    whose cluster takes the same command, has it so: area, 00 00 00 xx, 02 (valinet/nbt-aacp,
 *    docs/CLUSTER-HUDTERMINAL.md).
 *  - The value is a byte from the navigation's core (IS_DistanceToNextManeuver, "BarGraph=%d", 0x09419b70). It is shown
 *    and hidden as any area (setVisibilityBargraph 0x089c7078: 204).
 * The bar runs down: full as it begins, empty at the turn. How BMW's core counts it (0x093c1ff4, its state at
 * 0x0a10ea00; nothing between it and the cluster changes the byte: 0x0935ea30 into the message, setDistance 0x089cbb18
 * on to the area):
 *  - As a maneuver's bar begins, the distance to it is kept as the range, at least 80 m. No bar begins at 0 or over
 *    9999 m.
 *  - The value is 255 x (distance - 5) / range, not over 255: empty from 5 m on, and no steps.
 *  - The distance is taken only as it falls, or as it is 50 m or more further.
 * What is this file's own, because the phone does not tell it:
 *  - BMW's bar begins with its spoken main announcement, whose distance is a table of the core (0x09e33738: 400, 320
 *    or 230 m, 800 or 1000 m in its first row). Here it begins as the full frame comes on show (HUD_NEAR_M) or with
 *    another maneuver's picture (fresh), and the distance then is the range. None begins further than HUD_NEAR_M:
 *    a cluster that stays in the full frame has no bar far from a turn, as BMW's has none before its announcement.
 *  - BMW knows another maneuver by its number, and for the same one takes a distance 50 m or more further with the
 *    range it has. Here such a distance begins a bar anew: with the same picture that is the next maneuver far more
 *    often than the same one.
 * A photo of BMW's own guidance in a 6WA cluster 100 ft before a turn fits: of the bar's height the top 7 to 10 % are
 * white, and 255 x 25 / range is 6 to 11 % for 400 to 230 m. With CPLSET/bar.on. */
struct HudBar { int range, d; };                   /* range: the distance its bar began at, 0: none runs; d: where it stands */
enum { HUD_BAR_FULL = 255, HUD_BAR_RANGE_MIN = 80, HUD_BAR_END_M = 5, HUD_BAR_JUMP_M = 50 };
static int hud_bar_step(HudBar* b, int metres, int fresh) {
    if (metres < 0) { b->range = 0; return -1; }                                  /* not told how far: no bar */
    if (fresh || !b->range || metres - b->d >= HUD_BAR_JUMP_M) {
        if (metres < 1 || metres > HUD_NEAR_M) { b->range = 0; return -1; }       /* none begins there */
        b->d = metres; b->range = metres < HUD_BAR_RANGE_MIN ? HUD_BAR_RANGE_MIN : metres;
    } else if (metres < b->d) b->d = metres;
    int left = b->d - HUD_BAR_END_M;
    return left <= 0 ? 0 : left * HUD_BAR_FULL / b->range;         /* d is never over the range here: under 255 */
}
/* The distance the bar is counted from. The phone's "start" (maneuver kind 11) gives 0 or a few yards to the road and
 * no turn to count down to: as not told how far, so no bar is on show and none runs (the next maneuver begins its own). */
static int hud_bar_metres(int type, int metres) { return type == IAP2_MANEUVER_START ? -1 : metres; }
static void hud_bargraph(HudQueue* q, unsigned area, int value) {
    HudCmd* c = hud_cmd(q, HUD_FKT_BAR, area);
    hud_u16(c, value >> 16 & 0xffff); hud_u16(c, value & 0xffff); hud_u8(c, 2);
}
/* ---- lanes ---- */
/* The lanes before a maneuver, into BMW's lane areas ("1.LaneGuidance", "2.LaneGuidance": HUDR_LANE1, HUDR_LANE2).
 * Read in CicHighEceUsaSecond (CPLrHUDRenderer):
 *  - The commands are those of the arrows (220 clear, 21B colour, 21D polygon, 204 show): the lanes' drawPolygon
 *    0x089db440 and the arrows' 0x089db89c end in the same sender (0x089e6464), the colour is 0x089d563c for both.
 *  - Both lane areas are on show for as long as a guidance shows its distance (setDistance 0x089cbb18 shows lane
 *    area 1 and 2 together, and hides them together); the lanes are drawn into one of them, then into the other
 *    (the renderer's area number at +4456 goes from one to the other, 0x089c4978). Not one shown and one hidden, as
 *    this file had it before, and nothing was seen of that in a 6WA cluster (24 Dec 2026).
 *  - The colours: the road's surface under the lanes in 3 (drawBackground 0x089c5120), what is on it in 7, 5 or 3
 *    (drawLRVectorGraphic 0x089c590c). The arrows' 4 is not among them. Here: the surface in 3, the lanes in 7.
 *  - The points: BMW's lane drawer is told a display of 226 x 160 (0x089c62e0), whatever the cluster says of its own,
 *    and a point is x = middle + 15 + x' / 2, y = middle + 80 - y' / 2 (0x089d5994, "XY_LG"), the middle being a
 *    quarter of that display (0x089d5538, kind 2: 56, 40) and x', y' the map's lane graphic through the renderer's
 *    matrix (hud_lane_box_for has it: moved and made larger, twice). So the lanes count from the corner of an area
 *    of 226 x 160 and are low in it.
 * Where in it BMW's lanes are is measured, the map's graphics not being at hand: in a photo of a 6WA cluster they
 * are a strip about 196 wide, in the middle, from about 130 down to the lower edge: HUD_LANE_BOX.
 * CPLSET/lanes.txt sets another box ("x y width height").
 * BMW's own lane pictures come from its map and are not copied: here a strip for the road's surface, as BMW's, and on
 * it an arrow for each lane, from the lane's foot up and then the way the lane goes, thick for a preferred lane,
 * thinner for a good one, thin for the others; a lane with no direction told is a short stem. The other directions of
 * a lane are thin arms. A lane is 46 of the box's 196 wide (hud_lane_cell).
 * The test (arrowtest.on) draws, beside three lanes, what tells the area's place and its colours at one look: the
 * area's edges (the upper and the left one in the arrows' colour 4, the lower and the right one in 7) and six blocks
 * in the lanes' strip, in the colours 2, 3, 4 left of the lanes and 5, 6, 7 right of them. */
#define HUD_LANE_BOX {15, 130, 196, 30}
enum { HUD_LANE_W = 226, HUD_LANE_H = 160, HUD_LANE_SURFACE = 3, HUD_LANE_MARK = 7,
       HUD_LANE_BOX_MIN_W = 12, HUD_LANE_BOX_MIN_H = 16 };         /* the least box that holds lanes (hud_lanes_draw) */
struct HudLane { signed char status; unsigned char more; short angle, other[2]; };
enum { HUD_LANE_GOOD = 1, HUD_LANE_PREFERRED = 2 };   /* status: the others 0 */
struct HudLaneBox { short x, y, w, h; };
/* The lanes' box by the display BMW draws for. Read in CicHighEceUsaSecond (actDrawLG 0x089c5320, XY_LG 0x089d5994):
 * BMW's lane renderer moves a point of the map's lane graphic and makes it larger, s (p + t), and does that twice,
 * once itself and once more in the point function with the height turned over in between; then half of it is put at
 * the middle 56, 40 with 15 and 80 added:
 *      the cluster's own display: t = -43, 40 (with L7 -43, 150), s = 1.1
 *      a head-up display:         t = -45, -45, s = 1
 *      a head-up display, L7:     t = -45, -45, s = 0.76, and 7 and -47 added
 * So a point p of the graphic is at a p + (x0, y0), with a = s s / 2, x0 = 56 + s (s + 1) tx / 2 + 15 and
 * y0 = 40 + s (s - 1) ty / 2 + 80: below a in ten-thousandths and x0, y0 in thousandths, by HUD_LANES_... .
 * The box measured in a cluster's own display (HUD_LANE_BOX) goes over to the head-up display by that, from the own
 * display of the same car: of an L7 car to its head-up display, of another to its. Between the two own displays
 * nothing is moved, though BMW's numbers differ by 6 down: whether the car the box was measured in is L7 is not known
 * (plugin.log tells: "L7="). On an L7 car's head-up display BMW's lanes come out 14 high; ours need 16
 * (HUD_LANE_BOX_MIN_H), so the box is that, with its lower edge kept (hud_lane_box_fit). */
struct HudLaneMap { int a, x0, y0; };
static const HudLaneMap kHudLaneMap[4] = {{6050, 21335, 122200}, {5000, 26000, 120000}, {2888, 47904, 77104}, {6050, 21335, 128250}};
static int hud_lane_over(int v, int from0, int to0, int from_a, int to_a) {
    int milli = (v * 1000 - from0) * to_a;                 /* at most 226000 x 6050: an int holds it */
    milli = (milli >= 0 ? milli + from_a / 2 : milli - from_a / 2) / from_a + to0;
    return milli >= 0 ? (milli + 500) / 1000 : -((-milli + 500) / 1000);
}
/* A box that holds lanes and is in BMW's lane area: not under the least size (the lower edge and the middle stay), not
 * larger than the area, and moved into it. */
static HudLaneBox hud_lane_box_fit(HudLaneBox b) {
    if (b.w > HUD_LANE_W) b.w = HUD_LANE_W;
    if (b.h > HUD_LANE_H) b.h = HUD_LANE_H;
    if (b.h < HUD_LANE_BOX_MIN_H) { b.y = (short)(b.y - (HUD_LANE_BOX_MIN_H - b.h)); b.h = HUD_LANE_BOX_MIN_H; }
    if (b.w < HUD_LANE_BOX_MIN_W) { b.x = (short)(b.x - (HUD_LANE_BOX_MIN_W - b.w) / 2); b.w = HUD_LANE_BOX_MIN_W; }
    if (b.x < 0) b.x = 0;
    if (b.y < 0) b.y = 0;
    if (b.x + b.w > HUD_LANE_W) b.x = (short)(HUD_LANE_W - b.w);
    if (b.y + b.h > HUD_LANE_H) b.y = (short)(HUD_LANE_H - b.h);
    return b;
}
static HudLaneBox hud_lane_box_for(HudLaneBox own, int lanes_for) {
    if (lanes_for != HUD_LANES_HUD && lanes_for != HUD_LANES_HUD_L7) return own;      /* a cluster's own display, or none */
    const HudLaneMap& k = kHudLaneMap[lanes_for == HUD_LANES_HUD_L7 ? HUD_LANES_KOMBI_L7 : HUD_LANES_KOMBI];
    const HudLaneMap& m = kHudLaneMap[lanes_for];
    HudLaneBox b;
    b.x = (short)hud_lane_over(own.x, k.x0, m.x0, k.a, m.a); b.y = (short)hud_lane_over(own.y, k.y0, m.y0, k.a, m.a);
    b.w = (short)hud_lane_over(own.w, 0, 0, k.a, m.a); b.h = (short)hud_lane_over(own.h, 0, 0, k.a, m.a);
    return hud_lane_box_fit(b);
}
/* All that goes by the display BMW's navigation draws for, each by BMW's own test for it (hud_display_from): the full
 * frame's box and the lanes' box by "1 or 3", the small picture's spot by "not 2". half 0, small.half 0: BMW's display
 * was not read, and neither is known. A box from lanes.txt is used as it is. */
struct HudShape { short cx, cy; unsigned char half; HudSpot small; HudLaneBox lanes; };
static HudShape hud_shape_for(HudDisplay d, int display_w, int display_h, HudLaneBox lane_own, int lane_user) {
    HudShape s; s.cx = s.cy = 0; s.half = 0; s.small.cx = s.small.cy = s.small.half = 0;
    if (display_w > 0 && display_h > 0) {
        HudAreas f = g_hud_at;
        hud_full_frame(&f, display_w, display_h, hud_junction_for(d));
        s.cx = f.cx; s.cy = f.cy; s.half = f.half;
        s.small = hud_small_spot(display_w, display_h, hud_symbols_for(d));
    }
    s.lanes = lane_user ? lane_own : hud_lane_box_for(lane_own, hud_lanes_for(d));
    return s;
}
/* A lane's width. BMW's lanes in a cluster's own display, by a trace of its lane picture (approximate): the surface's
 * lower edge is 50, 96, 142, 188 wide for 1 to 4 lanes, 46 a lane and 2 each side, in the middle; from 5 lanes on they
 * share about 190. So 46 of the box's 196 (HUD_LANE_BOX), by the box's width for another display or a box of
 * lanes.txt; never under 30, which it was for every box before (a box under 128 wide has its lanes as it had them);
 * never more than the box holds. */
enum { HUD_LANES_MAX = 6, HUD_LANE_POLYS = 30, HUD_LANE_NONE = 1000,
       HUD_LANE_CELL = 46, HUD_LANE_CELL_BOX = 196, HUD_LANE_CELL_MIN = 30 };
static int hud_lane_cell(int w, int m) {
    if (m < 1 || w < 1) return 0;
    int cell = w * HUD_LANE_CELL / HUD_LANE_CELL_BOX;      /* w is 1000 at most (hud_lane_box_from) */
    if (cell < HUD_LANE_CELL_MIN) cell = HUD_LANE_CELL_MIN;
    return w / m < cell ? w / m : cell;
}
struct HudLanePicture { int n; unsigned char now; HudPoly p[HUD_LANE_POLYS]; unsigned char c[HUD_LANE_POLYS]; };   /* now: the colour of what is added next */
static HudPoly* hud_lane_add(HudLanePicture* d) {
    if (d->n >= HUD_LANE_POLYS) return 0;
    d->c[d->n] = d->now;
    HudPoly* p = &d->p[d->n++]; p->n = 0; return p;
}
static void hud_lane_bar(HudLanePicture* d, int cx, int cy, int deg, int from, int to, int half) {
    HudPoly* p = hud_lane_add(d);
    if (!p) return;
    hud_pt(p, cx, cy, deg, from, -half); hud_pt(p, cx, cy, deg, to, -half);
    hud_pt(p, cx, cy, deg, to, half); hud_pt(p, cx, cy, deg, from, half);
}
static void hud_lane_head(HudLanePicture* d, int cx, int cy, int deg, int from, int to, int half) {
    HudPoly* p = hud_lane_add(d);
    if (!p) return;
    hud_pt(p, cx, cy, deg, from, -half); hud_pt(p, cx, cy, deg, to, 0); hud_pt(p, cx, cy, deg, from, half);
}
static void hud_lane_rect(HudLanePicture* d, int colour, int x0, int y0, int x1, int y1) {
    d->now = (unsigned char)colour;
    HudPoly* p = hud_lane_add(d);
    if (!p) return;
    p->xy[0] = (short)x0; p->xy[1] = (short)y0; p->xy[2] = (short)x1; p->xy[3] = (short)y0;
    p->xy[4] = (short)x1; p->xy[5] = (short)y1; p->xy[6] = (short)x0; p->xy[7] = (short)y1;
    p->n = 4;
}
/* A direction as it is drawn: a step of 15 degrees, and not back down the stem. */
static int hud_lane_deg(int a) {
    if (a > 150) a = 150;
    if (a < -150) a = -150;
    return a >= 0 ? (a + 7) / 15 * 15 : -((-a + 7) / 15 * 15);
}
/* The first of the lanes that are drawn, where there are more than fit: the preferred ones in the window if they fit. */
static int hud_lanes_from(const HudLane* l, int n) {
    if (n <= HUD_LANES_MAX) return 0;
    int first = -1, last = -1;
    for (int i = 0; i < n; ++i) if (l[i].status == HUD_LANE_PREFERRED) { if (first < 0) first = i; last = i; }
    if (first < 0) return (n - HUD_LANES_MAX) / 2;
    int from = (first + last + 1 - HUD_LANES_MAX) / 2;
    if (from > first) from = first;
    if (from < 0) from = 0;
    if (from > n - HUD_LANES_MAX) from = n - HUD_LANES_MAX;
    return from;
}
/* The test's colour blocks, i = 0 .. 5 for the colours 2 .. 7: in the strip a 6WA cluster shows of the lane area (the
 * edges' lines were seen from about 129 down only, the upper edge not at all, 26 Dec 2026; the blocks, then at 8 .. 112,
 * were not seen), three left of the lanes and three right of them. */
enum { HUD_TEST_BLOCKS = 6, HUD_TEST_POLYS = 4 + HUD_TEST_BLOCKS,
       HUD_TEST_BLOCK_W = 9, HUD_TEST_BLOCK_STEP = 11, HUD_TEST_BLOCK_Y0 = 134, HUD_TEST_BLOCK_Y1 = 154 };
static void hud_test_block(HudLanePicture* d, int i) {
    int x = i < 3 ? 6 + HUD_TEST_BLOCK_STEP * i : HUD_LANE_W - 37 + HUD_TEST_BLOCK_STEP * (i - 3);
    hud_lane_rect(d, 2 + i, x, HUD_TEST_BLOCK_Y0, x + HUD_TEST_BLOCK_W, HUD_TEST_BLOCK_Y1);
}
/* The picture of n lanes, from the left, in the box. test: the area's edges and the colour blocks too, whatever the
 * box. The colours come in an order that changes them seldom, the surface before what is on it. Returns how many
 * lanes are in it. */
static int hud_lanes_draw(HudLanePicture* d, const HudLane* l, int n, const HudLaneBox* b, int test) {
    const int W = HUD_LANE_W, H = HUD_LANE_H;
    int lanes = n > 0 && b->w >= HUD_LANE_BOX_MIN_W && b->h >= HUD_LANE_BOX_MIN_H;
    int from = lanes ? hud_lanes_from(l, n) : 0, m = !lanes ? 0 : n < HUD_LANES_MAX ? n : HUD_LANES_MAX;
    int cell = hud_lane_cell(b->w, m);
    int x0 = b->x + (b->w - cell * m) / 2, foot = b->y + b->h - 2, high = b->h - 4;
    int stem = high * 45 / 100, arm = high * 30 / 100;
    d->n = 0; d->now = HUD_LANE_MARK;
    if (test) {
        hud_lane_rect(d, 4, 0, 0, W - 1, 2); hud_lane_rect(d, 4, 0, 0, 2, H - 1);
        hud_test_block(d, 2); hud_test_block(d, 0); hud_test_block(d, 1);
    }
    if (m) {                                               /* the road's surface: wider below, as BMW's */
        d->now = HUD_LANE_SURFACE;
        HudPoly* p = hud_lane_add(d);
        if (p) {
            int left = x0 - 3 > b->x ? x0 - 3 : b->x, right = x0 + cell * m + 3 < b->x + b->w ? x0 + cell * m + 3 : b->x + b->w;
            int in = b->h / 4 < (right - left) / 4 ? b->h / 4 : (right - left) / 4;
            p->xy[0] = (short)(left + in); p->xy[1] = b->y; p->xy[2] = (short)(right - in); p->xy[3] = b->y;
            p->xy[4] = (short)right; p->xy[5] = (short)(b->y + b->h); p->xy[6] = (short)left; p->xy[7] = (short)(b->y + b->h);
            p->n = 4;
        }
    }
    if (test) {
        hud_test_block(d, 3); hud_test_block(d, 4); hud_test_block(d, 5);
        hud_lane_rect(d, 7, 0, H - 3, W - 1, H - 1); hud_lane_rect(d, 7, W - 3, 0, W - 1, H - 1);
    }
    d->now = HUD_LANE_MARK;
    for (int i = 0; i < m; ++i) {
        const HudLane& s = l[from + i];
        int cx = x0 + cell * i + cell / 2, t = s.status == HUD_LANE_PREFERRED ? 3 : s.status == HUD_LANE_GOOD ? 2 : 1;
        hud_lane_bar(d, cx, foot, 0, 0, stem, t);
        if (s.angle == HUD_LANE_NONE) continue;
        for (int k = -1; k < (s.more < 2 ? s.more : 2); ++k) {
            int deg = hud_lane_deg(k < 0 ? s.angle : s.other[k]), w = k < 0 ? t : 1, head = w + 4;
            int reach = deg > 45 || deg < -45 ? cell / 2 - head - 1 : arm;      /* sideways: inside its own cell */
            if (reach > arm) reach = arm;
            if (reach < 2) reach = 2;
            hud_lane_bar(d, cx, foot - stem, deg, -w, reach, w);
            hud_lane_head(d, cx, foot - stem, deg, reach, reach + head, w + 3);
        }
    }
    return m;
}
/* A number for what decides the picture: another one for another picture, never 0. */
static unsigned hud_lanes_sig(const HudLane* l, int n, const HudLaneBox* b, int ruler) {
    unsigned h = FNV1A_BASIS;
#define HUD_SIG(v) h = ((h ^ (unsigned)(v)) * FNV1A_PRIME) & 0xffffffffu
    HUD_SIG(n); HUD_SIG(ruler); HUD_SIG(b->x); HUD_SIG(b->y); HUD_SIG(b->w); HUD_SIG(b->h);
    for (int i = 0; i < n; ++i) {
        HUD_SIG(l[i].status + 2); HUD_SIG(l[i].angle + 2000); HUD_SIG(l[i].more);
        for (int k = 0; k < l[i].more && k < 2; ++k) HUD_SIG(l[i].other[k] + 2000);
    }
#undef HUD_SIG
    return h ? h : 1;
}
/* The lanes into the lane area that does not hold them, then the switch from the other area to it, then the other one
 * emptied (b 0: there is only one, drawn in place). Both areas come on show with the first lanes and stay so, as BMW
 * has them. Returns the area that holds the lanes. A point left or above the area is put on its edge.
 * The switch is what BMW ends every lane picture with, read in CicHighEceUsaSecond: actDrawLG (0x089c5320) clears the
 * area, draws into it and last calls 0x089c4978, which sends SwitchVisibility (0x20e) from the other lane area to the
 * drawn one (0x089d5774 -> 0x089e6e2c); the first picture goes into 9, from 10. The two areas being on show (0x204) is
 * apart from that (setDistance 0x089cbc14). Without the switch a 6WA cluster showed nothing of 28 shapes sent into an
 * area that was on show; with it the lanes are there (seen in the car, 26 Dec 2026). BMW also sends a line width and a line colour before each clear (0x219,
 * 0x218) and an empty request on 0x20e after the switch; neither is sent here, as the arrows show without them. */
static unsigned hud_lanes_send(HudQueue* q, unsigned holds, unsigned a, unsigned b, const HudLanePicture* d) {
    unsigned next = b && holds == a ? b : a;
    int colour = -1;
    if (!holds) { hud_show(q, a, 1); hud_show(q, b, 1); }
    hud_clear(q, next);
    for (int i = 0; i < d->n; ++i) {
        if (d->c[i] != colour) { colour = d->c[i]; hud_u8(hud_cmd(q, HUD_FKT_COLOUR, next), colour); }
        HudCmd* c = hud_cmd(q, HUD_FKT_POLYGON, next);
        hud_u16(c, i + 1); hud_u8(c, 3); hud_u8(c, d->p[i].n);
        for (int k = 0; k < 2 * d->p[i].n; ++k) hud_u16(c, d->p[i].xy[k] > 0 ? d->p[i].xy[k] : 0);
    }
    if (b) hud_switch(q, next == a ? b : a, next);
    if (holds && holds != next) hud_clear(q, holds);
    return next;
}
/* No lanes any more: both areas emptied and off show. */
static void hud_lanes_off(HudQueue* q, unsigned holds, unsigned a, unsigned b) {
    if (!holds) return;
    hud_clear(q, a);
    if (b) hud_clear(q, b);
    hud_show(q, a, 0); hud_show(q, b, 0);
}
/* "x y width height" out of a text. 1: a box that can hold lanes. */
static int hud_lane_box_from(const char* s, HudLaneBox* to) {
    int v[4];
    for (int i = 0; i < 4; ++i) {
        while (*s == ' ' || *s == '\t' || *s == ',' || *s == '\r' || *s == '\n') ++s;
        if (*s < '0' || *s > '9') return 0;
        for (v[i] = 0; *s >= '0' && *s <= '9'; ++s) { v[i] = v[i] * 10 + (*s - '0'); if (v[i] > 1000) return 0; }
    }
    if (v[2] < HUD_LANE_BOX_MIN_W || v[3] < HUD_LANE_BOX_MIN_H) return 0;
    to->x = (short)v[0]; to->y = (short)v[1]; to->w = (short)v[2]; to->h = (short)v[3];
    return 1;
}

/* The phone's distance text for the 4 places there are: "1,2" and "1.2" as 1.2. A separator before exactly three digits
 * groups thousands ("1,000" is 1000), and so does any separator in a unit that has no decimals (whole: m, yd, ft). */
static void hud_distance(char* to, const char* from, int whole) {
    int n = 0;
    for (int i = 0; from[i] && n < 4; ++i) {
        char ch = from[i] == ',' ? '.' : from[i];
        if (ch == '.') {
            int d = 0;
            while (from[i + 1 + d] >= '0' && from[i + 1 + d] <= '9') ++d;
            if (whole || d == 3) continue;
        }
        if ((ch >= '0' && ch <= '9') || ch == '.') to[n++] = ch;
    }
    while (n && to[n - 1] == '.') --n;
    to[n] = 0;
}
/* Miles as BMW's navigation writes them in the cluster: "mls" ("44 mls", seen in a 6WA cluster). */
enum { HUD_UNIT_FIRST_WHOLE = 2 };   /* hud_unit's m, yd, ft: no decimals */
static const char* hud_unit(int u) { static const char* const t[5] = {"km", "mls", "m", "yd", "ft"}; return u >= 0 && u < 5 ? t[u] : ""; }
#endif
