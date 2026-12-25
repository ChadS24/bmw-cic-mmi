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
 * hides and clears them when it draws a turn symbol (setManeuver 0x089d0cd0). BMW draws its lanes as vector graphics (CPLrHUDRenderer, 0x089c5320 actDrawLG: a background
 * and paths of points with a stroke and a fill, "drawing LR with %d points to instance %d"), which is not read yet. */
enum { HUDR_BARGRAPH = 3012, HUDR_LANE1 = 3016, HUDR_LANE2 = 3020, HUDR_SHRINK1 = 3024, HUDR_SHRINK2 = 3028 };
/* BMW's third frame, "TopFrame3", with two "JunctionView" areas, a distance, a unit and a bar of its own. It is for a
 * head-up display, not for the cluster's own display. Read in CicHighEceUsaSecond:
 *  - It is made only if +2964 is 1: the coding NCoding::gHMI::fJUNCTION_VIEW_HUD ("JUNCTION_VIEW_HUD active",
 *    0x089c69ec; mbHUDJunctionViewsCodedActive in the log of setRouteGuideState 0x089ca224).
 *  - The cluster tells which of its displays is in use (onKombi_DisplaySelectionUpdate 0x089cc790, a byte kept at
 *    +2976): 2 is "Kombi" in BMW's log, any other "HUD". Only with 3, which the code calls FCHUD, is a junction view
 *    shown (0x089cfbc8: "not showing MapviewerJV - FCHUD not selected"; its activation 0x089caa34: "transferred JV to
 *    deactivated FCHUD"), and one on show is taken away when the selection becomes another ("FCHUD de-selected").
 *  - The view is a bitmap: BMW's map viewer makes it for the maneuver, it is compressed and sent to the view's area
 *    in packets ("sent JV packet %d of %d", 0x089cf4a0). The frame then takes the place of the one on show
 *    (setVisibilityTopFrame3 0x089c7640, JunctionView1 / 2 0x089c718c / 0x089c70fc, Bargraph3 0x089c6fe8).
 * So in a cluster's own display BMW never shows this frame, coded or not, and the phone's guidance has no such
 * picture: nothing is drawn into it here. It is read and logged, with the display in use. With a head-up display in
 * use (1 or 3) BMW also draws its turn symbols after another style ("HUDL7_rgs" for "rgs", if +2968 is 1); the sizes
 * in this file are those of the cluster's own display, and how the other differs was not read. */
enum { HUDR_JV_CODED = 2964, HUDR_DISPLAY = 2976, HUDR_FRAME3 = 3052, HUDR_JV1 = 3064, HUDR_JV2 = 3068, HUDR_BARGRAPH3 = 3072 };
static unsigned hud_word(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
static int hud_is_renderer(const unsigned char* o) {
    return hud_word(o) == HUDR_VPTR && hud_word(o + 24) == HUDR_VPTR24 && hud_word(o + 76) == HUDR_VPTR76;
}
/* How that navigation reaches the terminal: renderer +2824 its device, there +1932 the SetVisibility function (number at +24),
 * there +172 the connection: +16 the block, +84 its instance, +18 the device's address (0x7fff: none yet). */
enum { HUDR_DEVICE = 2824, HUDT_VISIBLE = 1932, HUDT_BYTES = 176, HUDC_BYTES = 88 };
struct HudAddress { int known; unsigned block, instance, device; };
static unsigned long hud_connection_of(const unsigned char* fn) {
    return (fn[24] | fn[25] << 8) == 0x204 ? hud_word(fn + 172) : 0;
}
static int hud_address_from(const unsigned char* c, HudAddress* to) {
    to->block = c[16]; to->instance = c[84]; to->device = c[18] | (unsigned)c[19] << 8;
    return to->known = to->block == 0x82 && to->device && to->device != 0x7fff;
}
/* BMW's drawer (CPHUDRGSDrawer, a static object): the middle its arrows are drawn around, from the display's size (226 x 160
 * at the start: 59, 42). A point of BMW's arrow is the middle plus half its shape's coordinates. */
enum { HUDD_MIDDLE = 0x09feb9a8 + 556, HUDD_SIZE = 0x09feb9a8 + 616 };
static int hud_middle_from(const unsigned char* m, HudAreas* to) {
    unsigned x = hud_word(m), y = hud_word(m + 4);
    if (x < 16 || x > 400 || y < 16 || y > 400) return 0;
    to->cx = (short)x; to->cy = (short)y;
    unsigned half = (x < y ? x : y) - 2;
    to->half = (unsigned char)(half < 38 ? half : 38);
    return 1;
}
/* That "middle" is where BMW's shapes begin: they go from 0 to the display's size, so on a head-up display (kind 2, 126 x 126,
 * 31, 31) they fill the square from 31 to 94 (as its circles, around 60, 65). The distance and its unit are outside of it:
 * ours around 31, 31 was drawn over them (17 Dec 2026). */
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
static int hud_frame_of(const unsigned char* o) { return o[HUDR_KIND] == 2 && o[HUDR_TIMING] != 2 ? 2 : 1; }
/* 1: *to has the cluster's own numbers for that frame; 0: BMW's navigation has none (then *to is untouched). */
static int hud_areas_from(const unsigned char* o, int frame, HudAreas* to) {
    static const short at[2][5] = {{HUDR_FRAME, HUDR_DIST, HUDR_UNIT, HUDR_ICON1, HUDR_ICON2},
                                   {HUDR_FRAME2, HUDR_DIST2, HUDR_UNIT2, HUDR_ICON2_1, HUDR_ICON2_2}};
    unsigned v[5], other = hud_word(o + at[frame != 2][0]);
    for (int i = 0; i < 5; ++i) v[i] = hud_word(o + at[frame == 2][i]);
    if (!v[0] || v[0] > 255 || !v[3] || v[3] > 255 || !v[4] || v[4] > 255 || v[3] == v[4] || v[3] == v[0] || v[4] == v[0]) return 0;
    to->area = (unsigned char)v[0]; to->a = (unsigned char)v[3]; to->b = (unsigned char)v[4];
    to->dist = (unsigned char)(v[1] < 256 ? v[1] : 0); to->unit = (unsigned char)(v[2] < 256 ? v[2] : 0);
    to->other = (unsigned char)(o[HUDR_KIND] == 2 && other < 256 && other != v[0] ? other : 0);
    to->colour = o[HUDR_KIND] == 2 ? 4 : 2;        /* with a head-up display BMW draws in 4, else in 2 */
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
    return block == 0x82 && op == 6 && (fkt == 0x204 || fkt == 0x20e || fkt == 0x210 || fkt == 0x21b || fkt == 0x21d || fkt == 0x220 ||
                                        fkt == 0x227);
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
    unsigned h = 2166136261u;
    for (unsigned i = 0; i < n; ++i) h = ((h ^ p[i]) * 16777619u) & 0xffffffffu;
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
static void hud_draw(HudPicture* d, int kind, int deg) {
    const int cx = 86, s = deg < 0 ? -1 : 1;
    d->n = 0;
    for (int i = 0; i < HUD_MAX_POLY; ++i) d->c[i] = 0;
    if (kind == HUD_TURN && !deg) { hud_bar(d, cx, 107, 0, 0, 48, 6); hud_head(d, cx, 107, 0, 46, 70, 16); }
    else if (kind == HUD_TURN) {
        int sharp = deg > 90 || deg < -90, cy = sharp ? 56 : 70;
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
static void hud_show(HudQueue* q, unsigned area, int on) { if (area) hud_u8(hud_cmd(q, 0x204, area), on ? 1 : 0); }
static void hud_clear(HudQueue* q, unsigned area) { hud_cmd(q, 0x220, area); }
static void hud_text(HudQueue* q, unsigned area, const char* s) {
    if (!area) return;
    HudCmd* c = hud_cmd(q, 0x210, area);
    hud_u8(c, 0);
    for (int i = 0; s[i] && i < 8; ++i) hud_u16(c, (unsigned char)s[i]);
    hud_u16(c, 0);
}
/* Text of UTF-16 characters (the road's name). */
static void hud_text16(HudQueue* q, unsigned area, const unsigned short* u, int n) {
    if (!area) return;
    HudCmd* c = hud_cmd(q, 0x210, area);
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
static void hud_switch(HudQueue* q, unsigned from, unsigned to) { hud_u16(hud_cmd(q, 0x20e, from), (int)to); }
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
 * before a maneuver): the maneuver itself as a small picture to the right of the distance, above the square (its
 * "Vorhinweis": symbols 0x22 .. 0x2c, drawn into the same area as the arrow and moved right by 2 to 7 units,
 * drawRGS 0x089d2be4, "PreAdvice ID %d moved right by %d units"), and in the square a large hollow arrow that points
 * to where the maneuver is. That arrow is not drawn here: the phone tells how far the maneuver is and what it is, not
 * where (0x5201 and 0x5202 have no position and no bearing), and an arrow that always pointed ahead would say
 * something that is not known. So far from the maneuver the square stays empty and the maneuver is the small picture.
 * Its place and size are measured in the photos, not read: with the arrow's square taken as 31 .. 94 of 126, the
 * small picture is about 27 wide around 91, 15: 0.9 of the square's half to the right of the middle, 1.5 above it,
 * 0.43 of its size. BMW shows its own only as its coding says (showVorhinweis); here it is there all the time the
 * small frame is. */
enum { HUD_SMALL_X = 90, HUD_SMALL_Y = -150, HUD_SMALL_SIZE = 43 };       /* hundredths of the square's half */
struct HudSpot { int cx, cy, half; };
static HudSpot hud_spot(int small) {
    HudSpot s = {g_hud_at.cx, g_hud_at.cy, g_hud_at.half};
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
        if (want != colour) { colour = want; hud_u8(hud_cmd(q, 0x21b, next), colour); }
        HudCmd* c = hud_cmd(q, 0x21d, next);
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
 * there, which is larger than the square of its turn symbols (hud_square_from: 31 .. 94 of 126). Read in
 * CicHighEceUsaSecond and in the map:
 *  - Near a maneuver BMW's navigation draws the junction and the way through it in place of the symbol (its "IZ":
 *    CPHUDIZRenderer, drawIZ 0x089e2f60, "switching to IZ-mode" 0x089e5a00). Each point is moved by -65, -50 and made
 *    0.95 as large (0x089e2e14 ..), then halved and put at the drawer's middle (0x089d52a8), which is a quarter of
 *    the display (0x089d5538): 31, 31 of 126. Its roundabout's circle is at 61, 65 as sent (0x089e1094).
 *  - The points come from the map: its style record "izview_kombi" (Road Map North America Premium 2023,
 *    MapBMWL6usArchive) has the junction at 130, 121 and keeps the way and its arrow inside 2, 2 .. 256, 238.
 *    Through the above that is the junction at 62, 65 and a box of 1 .. 122, 8 .. 120. Another map's record may
 *    differ; the plugin cannot read it.
 *  - Photos of a 6WA cluster, measured against this file's own test arrow, show BMW's crossroads 121 wide and 114
 *    high, which is that box, but 6 lower (14 .. 128). The numbers of the code are used here; why the photos' measure
 *    is lower by that much is not known. (BMW's roads are in the symbols' areas, as the picture here is.)
 * The picture here is put in the square in that box's middle and made as large as it (grow). */
enum { HUD_IZ_X0 = 2, HUD_IZ_Y0 = 2, HUD_IZ_X1 = 256, HUD_IZ_Y1 = 238,        /* the map's box for the way and its arrow */
       HUD_IZ_MOVE_X = -65, HUD_IZ_MOVE_Y = -50, HUD_IZ_SCALE = 19, HUD_IZ_SCALE_OF = 40 };      /* 0.95, halved */
static int hud_iz(int v, int move, int middle) {
    int n = (v + move) * HUD_IZ_SCALE, r = HUD_IZ_SCALE_OF / 2;
    return middle + (n >= 0 ? (n + r) / HUD_IZ_SCALE_OF : -((-n + r) / HUD_IZ_SCALE_OF));
}
static void hud_full_frame(HudAreas* f, int display_w, int display_h) {
    int x0 = hud_iz(HUD_IZ_X0, HUD_IZ_MOVE_X, display_w >> 2), x1 = hud_iz(HUD_IZ_X1, HUD_IZ_MOVE_X, display_w >> 2);
    int y0 = hud_iz(HUD_IZ_Y0, HUD_IZ_MOVE_Y, display_h >> 2), y1 = hud_iz(HUD_IZ_Y1, HUD_IZ_MOVE_Y, display_h >> 2);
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
    const int cx = 86, cy = !deg ? 76 : deg > 90 || deg < -90 ? 56 : 70;
    const int colour = g_hud_at.colour == 4 ? HUD_ROAD_COLOUR : 0;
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
    unsigned h = 2166136261u;
    for (int i = 0; i < n; ++i) h = ((h ^ (unsigned)(hud_road_deg(road[i]) + 512)) * 16777619u) & 0xffffffffu;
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
static void hud_bargraph(HudQueue* q, unsigned area, int value) {
    HudCmd* c = hud_cmd(q, 0x227, area);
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
 *    quarter of that display (0x089d5538, kind 2: 56, 40) and x', y' the map's lane graphic moved by 40 and -43.
 *    So the lanes count from the corner of an area of 226 x 160 and are low in it.
 * Where in it BMW's lanes are is measured, the map's graphics not being at hand: in a photo of a 6WA cluster they
 * are a strip about 196 wide, in the middle, from about 130 down to the lower edge: HUD_LANE_BOX.
 * CPLSET/lanes.txt sets another box ("x y width height").
 * BMW's own lane pictures come from its map and are not copied: here a strip for the road's surface, as BMW's, and on
 * it an arrow for each lane, from the lane's foot up and then the way the lane goes, thick for a preferred lane,
 * thinner for a good one, thin for the others; a lane with no direction told is a short stem. The other directions of
 * a lane are thin arms.
 * The test (arrowtest.on) draws, beside three lanes, what tells the area's place and its colours at one look: the
 * area's edges (the upper and the left one in the arrows' colour 4, the lower and the right one in 7) and six blocks
 * down its right side in the colours 2, 3, 4, 5, 6, 7 from the top. */
#define HUD_LANE_BOX {15, 130, 196, 30}
enum { HUD_LANE_W = 226, HUD_LANE_H = 160, HUD_LANE_SURFACE = 3, HUD_LANE_MARK = 7 };
struct HudLane { signed char status; unsigned char more; short angle, other[2]; };
struct HudLaneBox { short x, y, w, h; };
enum { HUD_LANES_MAX = 6, HUD_LANE_POLYS = 30, HUD_LANE_NONE = 1000, HUD_LANE_CELL = 30 };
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
    for (int i = 0; i < n; ++i) if (l[i].status == 2) { if (first < 0) first = i; last = i; }
    if (first < 0) return (n - HUD_LANES_MAX) / 2;
    int from = (first + last + 1 - HUD_LANES_MAX) / 2;
    if (from > first) from = first;
    if (from < 0) from = 0;
    if (from > n - HUD_LANES_MAX) from = n - HUD_LANES_MAX;
    return from;
}
enum { HUD_TEST_BLOCKS = 6, HUD_TEST_POLYS = 4 + HUD_TEST_BLOCKS };
/* The picture of n lanes, from the left, in the box. test: the area's edges and the colour blocks too, whatever the
 * box. The colours come in an order that changes them seldom, the surface before what is on it. Returns how many
 * lanes are in it. */
static int hud_lanes_draw(HudLanePicture* d, const HudLane* l, int n, const HudLaneBox* b, int test) {
    const int W = HUD_LANE_W, H = HUD_LANE_H;
    int lanes = n > 0 && b->w >= 12 && b->h >= 16;
    int from = lanes ? hud_lanes_from(l, n) : 0, m = !lanes ? 0 : n < HUD_LANES_MAX ? n : HUD_LANES_MAX;
    int cell = !m ? 0 : b->w / m < HUD_LANE_CELL ? b->w / m : HUD_LANE_CELL;
    int x0 = b->x + (b->w - cell * m) / 2, foot = b->y + b->h - 2, high = b->h - 4;
    int stem = high * 45 / 100, arm = high * 30 / 100;
    d->n = 0; d->now = HUD_LANE_MARK;
    if (test) {
        hud_lane_rect(d, 4, 0, 0, W - 1, 2); hud_lane_rect(d, 4, 0, 0, 2, H - 1);
        hud_lane_rect(d, 4, W - 42, 8 + 18 * 2, W - 12, 22 + 18 * 2);
        hud_lane_rect(d, 2, W - 42, 8, W - 12, 22);
        hud_lane_rect(d, 3, W - 42, 8 + 18, W - 12, 22 + 18);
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
        hud_lane_rect(d, 5, W - 42, 8 + 18 * 3, W - 12, 22 + 18 * 3);
        hud_lane_rect(d, 6, W - 42, 8 + 18 * 4, W - 12, 22 + 18 * 4);
        hud_lane_rect(d, 7, W - 42, 8 + 18 * 5, W - 12, 22 + 18 * 5);
        hud_lane_rect(d, 7, 0, H - 3, W - 1, H - 1); hud_lane_rect(d, 7, W - 3, 0, W - 1, H - 1);
    }
    d->now = HUD_LANE_MARK;
    for (int i = 0; i < m; ++i) {
        const HudLane& s = l[from + i];
        int cx = x0 + cell * i + cell / 2, t = s.status == 2 ? 3 : s.status == 1 ? 2 : 1;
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
    unsigned h = 2166136261u;
#define HUD_SIG(v) h = ((h ^ (unsigned)(v)) * 16777619u) & 0xffffffffu
    HUD_SIG(n); HUD_SIG(ruler); HUD_SIG(b->x); HUD_SIG(b->y); HUD_SIG(b->w); HUD_SIG(b->h);
    for (int i = 0; i < n; ++i) {
        HUD_SIG(l[i].status + 2); HUD_SIG(l[i].angle + 2000); HUD_SIG(l[i].more);
        for (int k = 0; k < l[i].more && k < 2; ++k) HUD_SIG(l[i].other[k] + 2000);
    }
#undef HUD_SIG
    return h ? h : 1;
}
/* The lanes into the lane area that does not hold them, then the other one emptied (b 0: there is only one, drawn in
 * place). Both areas come on show with the first lanes and stay so, as BMW has them. Returns the area that holds the
 * lanes. A point left or above the area is put on its edge. */
static unsigned hud_lanes_send(HudQueue* q, unsigned holds, unsigned a, unsigned b, const HudLanePicture* d) {
    unsigned next = b && holds == a ? b : a;
    int colour = -1;
    if (!holds) { hud_show(q, a, 1); hud_show(q, b, 1); }
    hud_clear(q, next);
    for (int i = 0; i < d->n; ++i) {
        if (d->c[i] != colour) { colour = d->c[i]; hud_u8(hud_cmd(q, 0x21b, next), colour); }
        HudCmd* c = hud_cmd(q, 0x21d, next);
        hud_u16(c, i + 1); hud_u8(c, 3); hud_u8(c, d->p[i].n);
        for (int k = 0; k < 2 * d->p[i].n; ++k) hud_u16(c, d->p[i].xy[k] > 0 ? d->p[i].xy[k] : 0);
    }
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
    if (v[2] < 12 || v[3] < 16) return 0;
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
static const char* hud_unit(int u) { static const char* const t[5] = {"km", "mls", "m", "yd", "ft"}; return u >= 0 && u < 5 ? t[u] : ""; }
#endif
