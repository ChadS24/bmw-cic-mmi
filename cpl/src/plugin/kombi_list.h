/* The instrument cluster's lists: the playing track, the songs of what plays, a call, the phone's call list.
 *
 * The cluster draws the lists the head unit sends it. HmiMain serves them as MOST function block 0xCA
 * ("KombiMiscFkts", its stub CStbKombiMiscFkts) and sends a list as three Status messages. Read in HmiMain
 * B1107-501-1123S: the stub's constructor (0x089ee748) makes KIListInfo (function 0xC01) at +920, KIListContent
 * (0xC02) at +1016 and KIListPosition (0xC03) at +1092, and CPeerICWindow::updateKombiMiscFkts (0x089ed4ac) sends
 * content, position, info, in that order, each beginning with the same byte: a counter HmiMain steps with every
 * change (0x091e4ed4; ours are 0x80..0xfe).
 *  - content (0x089efd00, a row: 0x089ef4a4): 0 (two bytes), 0; then for each row its number in the whole list from
 *    1 (two bytes), the counter, the content type, text format 1, text format 2, the text (25 characters at most),
 *    the symbol; then an end row: 0xffff, the counter, 255, 255, 255, an empty text, 255.
 *  - position (0x089f00b0): the counter, how many rows the whole list has, the marked row, the row in focus (two
 *    bytes each; rows count from 1, 0 is none). HmiMain sends 30 rows of a longer list at most, numbered by their
 *    place in it, and the position speaks of the whole list (0x089ebe50).
 *  - info (0x089eed28): the counter; which list it is; whether the telephone's gauge shows and its level (two
 *    bytes); a headline and a second text; what is shown; the layout; the colour.
 * A text goes in the coding the stub is set to; coding 0 is a 0, the characters as two bytes each, and two 0 bytes.
 * Without a list HmiMain sends no row and an info of zeros: kl_closed().
 *
 * WHAT THE NUMBERS ARE is not in HmiMain's code: its cluster screens are widgets of its GUI model, which it reads
 * from /usr/Hmi/data/ro/ResDB.model, and each widget brings its numbers from there (CPeerICContainer 0x089ea5e0:
 * ListIdentifier, ListFormat, ListColour; CPeerICLabel and the buttons 0x089eb538: ListContentType, TextFormat1,
 * TextFormat2, ListSymbol; CPeerICList 0x089ec474: ListContentType, TextFormat2). That file was unpacked (UCL NRV2D,
 * as CHmiUnZip::uncompressBuffer 0x08d54398 does it) and its resource 2014, the cluster's screens, read: 65
 * containers. What they hold, with a screen's place in that resource:
 *  - which list ("ListIdentifier", info +0x3c): 1 the radio's, 2 the radio's manual tuning, 3 CD / DVD, external
 *    devices, Bluetooth audio, an "Audio app" and a "PlugIn", 4 and 5 CD / DVD and TV, 6 music collection, USB and
 *    AUX, 7 Top 50, 8 the telephone's list, 9 a call, 10 the speech dialog.
 *  - what is shown (info +0x50, set by the code, 0x089ed4ac): 3 a list, 1 a list that is still loading, 4 lines
 *    without a list, 2 a headline alone, 0 nothing.
 *  - the layout ("ListFormat", info +0x54): 1 for every list and for lines of text; 4 for the skip screen (an
 *    arrow, a text, an arrow); on a call's screen by its lines: text alone 1 ("name / Call ended", 0x048c), a text
 *    and buttons 2 ("name / Accept / Reject", 0x0380), two texts and a button 3 ("name / Dialing number... / End
 *    call", 0x01a9), text, button, text 4 (0x0663).
 *  - the colour ("ListColour", info +0x58): 3 on every entertainment screen, 2 on the telephone's, 4 speech.
 *  - a list's rows: content type 1, the telephone's list 2; text format 1 is 0 for a row that can be chosen, else
 *    1 (code, 0x089ebe50); text format 2 is 1; no symbol.
 *  - a line: content type 2, text format 1 = 1 (a button, which can be chosen: 0), text format 2 = 1, no symbol.
 *    The skip screen's arrows are buttons of content type 3 with symbol 1 (first line) and 2 (third line), and its
 *    text is a line with text format 1 = 0. So BMW's own "PlugIn" screen (0x378c): list 3, layout 4, colour 3, and
 *    the rows 3/0/1 symbol 1, 2/0/1, 3/0/1 symbol 2. That is kl_track().
 *  - the gauge (info +0x40, +0x44): 1 while the telephone's signal gauge shows, and its level 0..5 (0x089eca98).
 *    Not used here.
 * What a number makes the cluster draw is the cluster's own; none of this has been seen in a car from this plugin. */
#ifndef CPL_KOMBI_LIST_H
#define CPL_KOMBI_LIST_H
#include "cpl_paths.h"   /* CPL_PV_CALL_* */

/* No C library here: the plugin's car build has none of its headers. */
enum { KL_END_ROW = 0xffff, KL_END_BYTE = 255 };   /* the end row's number and its bytes (above) */
enum { KL_ROWS_MOST = 12, KL_TEXT_MOST = 25,
       KL_FBLOCK = 0xCA, KL_FKT_INFO = 0xC01, KL_FKT_CONTENT = 0xC02, KL_FKT_POSITION = 0xC03, KL_OP_STATUS = 0x0C,
       KL_AT_INFO = 920, KL_AT_CONTENT = 1016, KL_AT_POSITION = 1092 };
enum { KL_TYPE_STATION = 1, KL_TYPE_TEXT = 2, KL_TYPE_SYMBOL = 3 };
enum { KL_LIST_AUDIO = 3, KL_LIST_PHONE = 8, KL_LIST_CALL = 9 };           /* which list (ListIdentifier) */
enum { KL_KIND_LIST = 3, KL_KIND_LINES = 4 };                              /* what is shown */
enum { KL_LAYOUT_PLAIN = 1, KL_LAYOUT_SKIP = 4 };                          /* the layout (ListFormat) */
enum { KL_COLOUR_PHONE = 2, KL_COLOUR_ENT = 3 };                           /* the colour (ListColour) */
enum { KL_CALL_ENDED = 1, KL_CALL_INCOMING = 2, KL_CALL_DIALLING = 3 };    /* our call screens (which words) */
enum { KL_ID_FIRST = 0x80, KL_ID_LAST = 0xfe };        /* our list numbers; HmiMain counts its own up from where it is */

struct KlRow { unsigned char type, fmt1, fmt2, symbol; unsigned short text[KL_TEXT_MOST + 1]; };
struct KlList {
    unsigned char list, gauge;                         /* which list; the telephone's gauge shows */
    unsigned short level;                              /* the gauge's level */
    unsigned char kind, layout, colour;                /* what is shown, the layout, the colour */
    unsigned char rows;                                /* rows sent */
    unsigned short first;                              /* the place in the whole list before the first row sent */
    unsigned short total;                              /* rows of the whole list; 0: the rows sent are all */
    unsigned short marked, focus;                      /* a row of the whole list from 1, 0 none */
    KlRow row[KL_ROWS_MOST];
};
/* What goes into a message, in order: a byte, two bytes, or a text (0-ended, for HmiMain's own writer). */
enum { KL_BYTE = 1, KL_WORD = 2, KL_TEXT = 3 };
struct KlItem { unsigned char kind; unsigned short v; const unsigned short* text; };
enum { KL_ITEMS_MOST = 2 + (KL_ROWS_MOST + 1) * 7 };

/* UTF-8 into at most 25 characters, 0-ended. What the cluster cannot be given (beyond the basic plane, half pairs,
 * broken bytes) is a '?', a control character a space. The count. */
static unsigned kl_text(unsigned short* out, const char* utf8) {
    unsigned n = 0;
    const unsigned char* s = (const unsigned char*)utf8;
    while (s && *s && n < KL_TEXT_MOST) {
        unsigned c = *s++, more = 0, cp = c, low = 0;
        if (c < 0x80) {}
        else if ((c & 0xe0) == 0xc0) { more = 1; cp = c & 0x1f; low = 0x80; }
        else if ((c & 0xf0) == 0xe0) { more = 2; cp = c & 0x0f; low = 0x800; }
        else if ((c & 0xf8) == 0xf0) { more = 3; cp = c & 0x07; low = 0x10000; }
        else cp = 0xffffffffu;                         /* a byte that starts nothing */
        for (; more && cp != 0xffffffffu; --more) {
            if ((*s & 0xc0) != 0x80) { cp = 0xffffffffu; break; }
            cp = cp << 6 | (*s++ & 0x3f);
        }
        if (cp == 0xffffffffu || cp < low || cp > 0xffff || (cp >= 0xd800 && cp <= 0xdfff)) cp = '?';
        if (cp < 0x20 || cp == 0x7f) cp = ' ';
        out[n++] = (unsigned short)cp;
    }
    out[n] = 0;
    return n;
}
/* A list is always made from all zeros (kl_closed), so two that would send the same bytes are the same bytes. */
static void kl_closed(KlList* l) { unsigned char* p = (unsigned char*)l; for (unsigned i = 0; i < sizeof *l; ++i) p[i] = 0; }
static void kl_copy(KlList* to, const KlList* from) {
    unsigned char* p = (unsigned char*)to; const unsigned char* q = (const unsigned char*)from;
    for (unsigned i = 0; i < sizeof *to; ++i) p[i] = q[i];
}
static int kl_same(const KlList* a, const KlList* b) {
    const unsigned char* p = (const unsigned char*)a; const unsigned char* q = (const unsigned char*)b;
    for (unsigned i = 0; i < sizeof *a; ++i) if (p[i] != q[i]) return 0;
    return 1;
}
static unsigned char kl_next_id(unsigned id) { return (unsigned char)(id >= KL_ID_FIRST && id < KL_ID_LAST ? id + 1 : KL_ID_FIRST); }

static KlRow* kl_row(KlList* l, int type, int cannot_choose, int fmt2, int symbol) {
    if (l->rows >= KL_ROWS_MOST) return 0;
    KlRow* r = &l->row[l->rows++];
    r->type = (unsigned char)type; r->fmt1 = (unsigned char)(cannot_choose ? 1 : 0);
    r->fmt2 = (unsigned char)fmt2; r->symbol = (unsigned char)symbol;
    return r;
}
static void kl_head(KlList* l, int list, int kind, int layout, int colour) {
    kl_closed(l);
    l->list = (unsigned char)list; l->kind = (unsigned char)kind; l->layout = (unsigned char)layout; l->colour = (unsigned char)colour;
}
/* The playing track as BMW's skip screen of an audio app (ResDB.model 0x378c): the title (without one, the artist)
 * between the two arrows, in focus; "|| " before it while paused. 0: nothing to show. */
static int kl_track(KlList* l, const char* title, const char* artist, int paused) {
    const char* t = title && *title ? title : artist && *artist ? artist : 0;
    kl_head(l, KL_LIST_AUDIO, KL_KIND_LINES, KL_LAYOUT_SKIP, KL_COLOUR_ENT);
    if (!t) { kl_closed(l); return 0; }
    kl_row(l, KL_TYPE_SYMBOL, 0, 1, 1);
    KlRow* r = kl_row(l, KL_TYPE_TEXT, 0, 1, 0);
    if (paused) {
        static const unsigned short mark[3] = {'|', '|', ' '};
        unsigned short rest[KL_TEXT_MOST + 1];
        unsigned n = kl_text(rest, t), keep = n > KL_TEXT_MOST - 3 ? KL_TEXT_MOST - 3 : n;
        for (unsigned i = 0; i < 3; ++i) r->text[i] = mark[i];
        for (unsigned i = 0; i < keep; ++i) r->text[3 + i] = rest[i];
        r->text[3 + keep] = 0;
    } else kl_text(r->text, t);
    kl_row(l, KL_TYPE_SYMBOL, 0, 1, 2);
    l->focus = 2;
    return 1;
}
/* A call: who, and what is happening, as lines that cannot be chosen: BMW's "name / Call ended" screen
 * (ResDB.model 0x048c), whose layout is the one for text alone whatever the call does (BMW's ringing and dialling
 * screens have buttons, and other layouts for them). kind: KL_CALL_*, for the caller. 0: nothing to show. */
static int kl_call(KlList* l, int kind, const char* who, const char* what) {
    (void)kind;
    kl_head(l, KL_LIST_CALL, KL_KIND_LINES, KL_LAYOUT_PLAIN, KL_COLOUR_PHONE);
    if (who && *who) kl_text(kl_row(l, KL_TYPE_TEXT, 1, 1, 0)->text, who);
    if (what && *what) kl_text(kl_row(l, KL_TYPE_TEXT, 1, 1, 0)->text, what);
    if (!l->rows) { kl_closed(l); return 0; }
    return 1;
}
/* The phone's call list: a row for each entry, one of them in focus (from 0; kept inside the list). An entry
 * without a text keeps its row, as "-", so that a row's number stays the entry's. 0: no entry. */
static int kl_phone_list(KlList* l, const char* const* who, int n, int focus) {
    kl_head(l, KL_LIST_PHONE, KL_KIND_LIST, KL_LAYOUT_PLAIN, KL_COLOUR_PHONE);      /* BMW's own: ResDB.model 0x00ea */
    if (n <= 0) { kl_closed(l); return 0; }
    if (n > KL_ROWS_MOST) n = KL_ROWS_MOST;
    for (int i = 0; i < n; ++i) kl_text(kl_row(l, KL_TYPE_TEXT, 0, 1, 0)->text, who[i] && *who[i] ? who[i] : "-");
    l->focus = (unsigned short)((focus < 0 ? 0 : focus >= n ? n - 1 : focus) + 1);
    return 1;
}

/* The songs of the playing album or playlist, as BMW's list of an external source's tracks (ResDB.model: "CD/DVD",
 * "External devices", "Bluetooth phone", list 3): n entries from place start of a queue of count entries (less
 * than start + n, or -1: as far as the rows go), each numbered by its place in the queue as HmiMain numbers the
 * rows of a list it sends a part of; the focus on the entry at place focus (kept on a row that is sent), the entry
 * at place playing marked (outside the queue: none). Places two bytes cannot say: the rows alone. 0: no entry. */
static int kl_song_list(KlList* l, const char* const* title, int n, long start, long focus, long playing, long count) {
    kl_head(l, KL_LIST_AUDIO, KL_KIND_LIST, KL_LAYOUT_PLAIN, KL_COLOUR_ENT);
    if (n <= 0 || start < 0) { kl_closed(l); return 0; }
    if (n > KL_ROWS_MOST) n = KL_ROWS_MOST;
    for (int i = 0; i < n; ++i) kl_text(kl_row(l, KL_TYPE_STATION, 0, 1, 0)->text, title[i] && *title[i] ? title[i] : "-");
    if (count < start + n) count = start + n;
    if (focus < start) focus = start;
    if (focus > start + n - 1) focus = start + n - 1;
    if (count > 0xffff) {                              /* no such queue: what is sent is the list */
        focus -= start; playing -= start; count = n; start = 0;
    }
    l->first = (unsigned short)start; l->total = (unsigned short)count;
    l->focus = (unsigned short)(focus + 1);
    l->marked = (unsigned short)(playing >= 0 && playing < count ? playing + 1 : 0);
    return 1;
}

static KlItem* kl_put(KlItem* it, int kind, unsigned v, const unsigned short* text) {
    it->kind = (unsigned char)kind; it->v = (unsigned short)v; it->text = text;
    return it + 1;
}
/* The three messages' contents for a list and its number. The count of items (KL_ITEMS_MOST at most). */
static unsigned kl_content(const KlList* l, unsigned id, KlItem* out) {
    static const unsigned short none[1] = {0};
    KlItem* it = out;
    it = kl_put(it, KL_WORD, 0, 0); it = kl_put(it, KL_BYTE, 0, 0);
    for (unsigned i = 0; i < l->rows && i < KL_ROWS_MOST; ++i) {
        const KlRow* r = &l->row[i];
        it = kl_put(it, KL_WORD, l->first + i + 1, 0); it = kl_put(it, KL_BYTE, id, 0);
        it = kl_put(it, KL_BYTE, r->type, 0); it = kl_put(it, KL_BYTE, r->fmt1, 0); it = kl_put(it, KL_BYTE, r->fmt2, 0);
        it = kl_put(it, KL_TEXT, 0, r->text); it = kl_put(it, KL_BYTE, r->symbol, 0);
    }
    it = kl_put(it, KL_WORD, KL_END_ROW, 0); it = kl_put(it, KL_BYTE, id, 0);
    it = kl_put(it, KL_BYTE, KL_END_BYTE, 0); it = kl_put(it, KL_BYTE, KL_END_BYTE, 0); it = kl_put(it, KL_BYTE, KL_END_BYTE, 0);
    it = kl_put(it, KL_TEXT, 0, none); it = kl_put(it, KL_BYTE, KL_END_BYTE, 0);
    return (unsigned)(it - out);
}
static unsigned kl_position(const KlList* l, unsigned id, KlItem* out) {
    KlItem* it = out;
    it = kl_put(it, KL_BYTE, id, 0); it = kl_put(it, KL_WORD, l->total ? l->total : l->rows, 0);
    it = kl_put(it, KL_WORD, l->marked, 0); it = kl_put(it, KL_WORD, l->focus, 0);
    return (unsigned)(it - out);
}
static unsigned kl_info(const KlList* l, unsigned id, KlItem* out) {
    static const unsigned short none[1] = {0};
    KlItem* it = out;
    it = kl_put(it, KL_BYTE, id, 0); it = kl_put(it, KL_BYTE, l->list, 0);
    it = kl_put(it, KL_BYTE, l->gauge, 0); it = kl_put(it, KL_WORD, l->level, 0);
    it = kl_put(it, KL_TEXT, 0, none); it = kl_put(it, KL_TEXT, 0, none);
    it = kl_put(it, KL_BYTE, l->kind, 0); it = kl_put(it, KL_BYTE, l->layout, 0); it = kl_put(it, KL_BYTE, l->colour, 0);
    return (unsigned)(it - out);
}
/* The items as the bytes they make with text coding 0 (for the tests and for comparing with a trace). 0: no room. */
static unsigned kl_bytes(const KlItem* it, unsigned n, unsigned char* out, unsigned cap) {
    unsigned at = 0;
    for (unsigned i = 0; i < n; ++i) {
        unsigned need = it[i].kind == KL_BYTE ? 1 : 2;
        if (it[i].kind == KL_TEXT) { need = 3; for (const unsigned short* s = it[i].text; *s; ++s) need += 2; }
        if (at + need > cap) return 0;
        if (it[i].kind == KL_BYTE) out[at++] = (unsigned char)it[i].v;
        else if (it[i].kind == KL_WORD) { out[at++] = (unsigned char)(it[i].v >> 8); out[at++] = (unsigned char)it[i].v; }
        else {
            out[at++] = 0;
            for (const unsigned short* s = it[i].text; *s; ++s) { out[at++] = (unsigned char)(*s >> 8); out[at++] = (unsigned char)*s; }
            out[at++] = 0; out[at++] = 0;
        }
    }
    return at;
}

/* ---- what the cluster shows when ---- */
/* A call goes over everything: while it rings or is being set up it is shown, while it is talked on nothing is;
 * for KL_ENDED_MS after one ended that is said. Then the phone's call list, while it is open: the telephone key opens
 * it, the wheel moves the focus (down is the next row), a push or the telephone key again calls the row in focus,
 * and KL_LIST_MS after its last use it closes. Then the track, for KL_TRACK_MS after a media key. */
enum { KL_TRACK_MS = 8000, KL_ENDED_MS = 3000, KL_LIST_MS = 8000 };
enum { KL_SHOW_NONE = 0, KL_SHOW_TRACK = 1, KL_SHOW_CALL = 2, KL_SHOW_ENDED = 3, KL_SHOW_LIST = 4, KL_SHOW_SONGS = 5 };
enum { KL_EV_NOT_OURS = 0, KL_EV_TAKEN = 1, KL_EV_OPENED = 2, KL_EV_DIAL = 3 };
/* The phone's calls and list as libcicplay tells them (cpl_phone_view, cpl_paths.h). */
struct KlPhone {
    int call, direction;
    const char* who;
    unsigned ended;
    const char* ended_who;
    int recents;
    const char* const* recent;
    unsigned gen;                                      /* changes with the list: what a call's place is counted in */
};
/* The phone's play queue as libcicplay tells it (cpl_queue_view, cpl_paths.h): the playing entry's place and the
 * queue's length, and the list the phone has sent, a window of n entries from place start. */
struct KlSongs {
    int available;
    long index, count;
    unsigned start;
    int n;
    const char* const* title;
    unsigned gen;
};
struct KlState {
    long track_until, ended_until, list_until, songs_until;    /* a time in ms; meant only with its flag below */
    unsigned char track, ended, list, ended_known, songs, moved, want, asked;
    unsigned ended_seen, asked_gen;                    /* asked_gen: the list a window was asked for from */
    int focus, dial;
    long song_focus, want_start;                       /* places in the queue */
};
static void kl_state_clear(KlState* st) { unsigned char* p = (unsigned char*)st; for (unsigned i = 0; i < sizeof *st; ++i) p[i] = 0; }
/* A time that has come ends its flag wherever it is looked at, not only in kl_decide: nothing may be the list's
 * after its time because nobody happened to look. */
static int kl_list_open(const KlState* st, long now) { return st->list && now - st->list_until < 0; }
static void kl_list_close(KlState* st) { st->list = 0; }
/* Something of ours has a time running: the cluster has to be looked after until it is over. */
static int kl_needs_tick(const KlState* st) { return st->track || st->ended || st->list || st->songs || st->moved; }
static int kl_dial_place(const KlState* st) { return st->dial; }
/* The words of a call's screen, in the languages whose letters the cluster is known to have (Latin-1); the plugin's
 * language numbers (cpl_i18n.h: 0 English, 1 German, 2 French, 3 Italian, 4 Spanish, 5 Dutch, 6 Portuguese). */
enum { KL_WORD_INCOMING, KL_WORD_DIALLING, KL_WORD_ENDED, KL_WORDS, KL_WORD_LANGS = 7 };
static const char* kl_word(int lang, int word) {
    static const char* const t[KL_WORD_LANGS][KL_WORDS] = {
        {"Incoming call", "Calling...", "Call ended"},
        {"Eingehender Anruf", "Rufaufbau...", "Anruf beendet"},
        {"Appel entrant", "Appel en cours...", "Appel termin\xc3\xa9"},
        {"Chiamata in arrivo", "Chiamata in corso...", "Chiamata terminata"},
        {"Llamada entrante", "Llamando...", "Llamada finalizada"},
        {"Inkomende oproep", "Bellen...", "Oproep be\xc3\xabindigd"},
        {"Chamada recebida", "A chamar...", "Chamada terminada"},
    };
    return t[lang >= 0 && lang < KL_WORD_LANGS ? lang : 0][word >= 0 && word < KL_WORDS ? word : 0];
}
/* A media key of ours went to the phone. */
static void kl_ev_media(KlState* st, long now) { st->track = 1; st->track_until = now + KL_TRACK_MS; }
static int kl_idle_list(const KlPhone* ph) { return ph && !ph->call && ph->recents > 0 && ph->recent; }
static int kl_focus(const KlState* st, const KlPhone* ph) {
    int n = ph->recents > KL_ROWS_MOST ? KL_ROWS_MOST : ph->recents;
    return st->focus < 0 ? 0 : st->focus >= n ? n - 1 : st->focus;
}
/* The telephone key, pressed. KL_EV_NOT_OURS: as ever (a call, or no list from the phone); KL_EV_OPENED: the list is
 * open now, and the key does what it did besides; KL_EV_DIAL: call the entry at kl_dial_place(), nothing else. */
static int kl_ev_tel(KlState* st, long now, const KlPhone* ph) {
    if (!kl_list_open(st, now)) st->list = 0;
    if (!kl_idle_list(ph)) { st->list = 0; return KL_EV_NOT_OURS; }
    if (st->list) { st->dial = kl_focus(st, ph); st->list = 0; return KL_EV_DIAL; }
    st->list = 1; st->focus = 0; st->list_until = now + KL_LIST_MS;
    st->ended = 0;                                     /* the key goes over a call's end being said */
    st->songs = 0;                                     /* and over the song list */
    return KL_EV_OPENED;
}
/* The scroll wheel: a message with its step (1 up, -1 down, 0 none), or a short push. KL_EV_NOT_OURS without an
 * open list; KL_EV_TAKEN: it was the list's; KL_EV_DIAL: call the entry at kl_dial_place(). */
static int kl_ev_wheel(KlState* st, long now, int step, int push, const KlPhone* ph) {
    if (!kl_list_open(st, now)) st->list = 0;
    if (!st->list) return KL_EV_NOT_OURS;
    if (!kl_idle_list(ph)) { st->list = 0; return KL_EV_NOT_OURS; }
    st->focus = kl_focus(st, ph);
    if (push) { st->dial = st->focus; st->list = 0; return KL_EV_DIAL; }
    if (step) { st->focus += step < 0 ? 1 : -1; st->focus = kl_focus(st, ph); }
    st->list_until = now + KL_LIST_MS;
    return KL_EV_TAKEN;
}
/* ---- the songs of the playing album or playlist ----
 * As with a CD or an iPhone at the car's own USB: a turn of the scroll wheel opens the list on the playing entry and
 * moves the focus (down: the next entry), a push plays the entry in focus, and KL_LIST_MS after its last use the list
 * closes. The phone sends a window of the queue; when the focus leaves it, another window is asked for (round the
 * focus), once, and until it comes the focus waits one step outside, the cluster's at the edge, and a push plays
 * nothing: only an entry that is on show is played. When the list closes after its window was moved, the phone is
 * told to keep the window round the playing entry again (kl_songs_release). */
/* A list whose content has only just come to the cluster has not been read yet: a push does not choose from it. */
enum { KL_SEEN_MS = 500 };
static int kl_fresh(long now, long content_at) { return now - content_at < KL_SEEN_MS; }
static int kl_songs_ready(const KlSongs* q) { return q && q->available == 1 && q->n > 0 && q->index >= 0 && q->title; }
static int kl_songs_open(const KlState* st, long now) { return st->songs && now - st->songs_until < 0; }
static void kl_songs_close(KlState* st) { st->songs = 0; }
/* The window's start that is to be asked of the phone, once; -1: none. */
static long kl_take_window(KlState* st) {
    if (!st->want) return -1;
    st->want = 0;
    return st->want_start;
}
/* 1, once: the list is closed and its window was moved by us: the phone is to place it again. */
static int kl_songs_release(KlState* st, long now) {
    if (kl_songs_open(st, now)) return 0;
    st->songs = 0;
    if (!st->moved) return 0;
    st->moved = 0; st->want = 0;
    return 1;
}
/* The scroll wheel: a message with its step (1 up, -1 down, 0 none), or a short push. KL_EV_NOT_OURS: as ever (no
 * list from the phone, the call list is open, or a push without an open list); KL_EV_OPENED, KL_EV_TAKEN: it was the
 * list's; KL_EV_DIAL: play the entry at kl_dial_place(), its place in the queue. */
static int kl_ev_songs(KlState* st, long now, int step, int push, const KlSongs* q) {
    if (!kl_songs_open(st, now)) st->songs = 0;
    if (!kl_songs_ready(q) || kl_list_open(st, now)) { st->songs = 0; return KL_EV_NOT_OURS; }
    int opened = 0;
    if (!st->songs) {
        if (push || !step) return KL_EV_NOT_OURS;
        st->songs = 1; st->song_focus = q->index; st->asked = 0; opened = 1;
    }
    long first = (long)q->start, last = first + q->n - 1, count = q->count > last + 1 ? q->count : last + 1;
    st->songs_until = now + KL_LIST_MS;
    if (push) {
        if (st->song_focus < first || st->song_focus > last) return KL_EV_TAKEN;     /* not on show: nothing is played */
        st->dial = (int)st->song_focus; st->songs = 0;
        return KL_EV_DIAL;
    }
    if (step) {
        st->song_focus += step < 0 ? 1 : -1;
        if (st->song_focus > last + 1) st->song_focus = last + 1;      /* one step outside the window at most */
        if (st->song_focus < first - 1) st->song_focus = first - 1;
        if (st->song_focus > count - 1) st->song_focus = count - 1;
        if (st->song_focus < 0) st->song_focus = 0;
    }
    if ((st->song_focus < first || st->song_focus > last) && !(st->asked && st->asked_gen == q->gen)) {
        long want = st->song_focus - q->n / 2;                         /* once for a list: until another one has come */
        if (want > count - q->n) want = count - q->n;
        if (want < 0) want = 0;
        st->want = 1; st->want_start = want; st->moved = 1;
        st->asked = 1; st->asked_gen = q->gen;
    }
    return opened ? KL_EV_OPENED : KL_EV_TAKEN;
}
/* The list to show now, into out, and which it is (KL_SHOW_*; KL_SHOW_NONE: none, out is the closed one). ph: 0
 * without the phone's calls (no calllist.on); q: 0 without its play queue (no songlist.on). lang: as kl_word.
 * A call, its end and the call list go over the song list, and that over the track. */
static int kl_decide_songs(KlState* st, long now, int lang, const KlPhone* ph, const KlSongs* q, const char* title, const char* artist, int paused, KlList* out) {
    if (st->track && now - st->track_until >= 0) st->track = 0;
    if (st->ended && now - st->ended_until >= 0) st->ended = 0;
    if (st->list && now - st->list_until >= 0) st->list = 0;
    if (st->songs && now - st->songs_until >= 0) st->songs = 0;
    if (ph) {
        if (!st->ended_known) { st->ended_known = 1; st->ended_seen = ph->ended; }
        if (ph->ended != st->ended_seen) {             /* more of them: one ended; fewer: a new link counts anew */
            if ((int)(ph->ended - st->ended_seen) > 0) { st->ended = 1; st->ended_until = now + KL_ENDED_MS; }
            st->ended_seen = ph->ended;
        }
        if (ph->call) {
            st->list = 0; st->ended = 0; st->songs = 0;
            /* 1: ours is being sent; 3, connecting: ours going out, or one that came in and was accepted (no screen) */
            int kind = ph->call == CPL_PV_CALL_RINGING ? KL_CALL_INCOMING
                     : ph->call == CPL_PV_CALL_SENDING || (ph->call == CPL_PV_CALL_CONNECTING && ph->direction != CPL_PV_DIR_INCOMING)
                     ? KL_CALL_DIALLING : 0;
            if (kind && kl_call(out, kind, ph->who, kl_word(lang, kind == KL_CALL_INCOMING ? KL_WORD_INCOMING : KL_WORD_DIALLING)))
                return KL_SHOW_CALL;
            kl_closed(out);
            return KL_SHOW_NONE;
        }
        if (st->ended && kl_call(out, KL_CALL_ENDED, ph->ended_who, kl_word(lang, KL_WORD_ENDED))) return KL_SHOW_ENDED;
        if (st->list) {
            if (!kl_idle_list(ph)) st->list = 0;
            else {
                st->focus = kl_focus(st, ph);
                if (kl_phone_list(out, ph->recent, ph->recents, st->focus)) return KL_SHOW_LIST;
            }
        }
    } else { st->list = 0; st->ended = 0; }
    if (st->songs) {
        if (!kl_songs_ready(q)) st->songs = 0;
        else {
            if (kl_song_list(out, q->title, q->n, (long)q->start, st->song_focus, q->index, q->count)) return KL_SHOW_SONGS;
        }
    }
    if (st->track && kl_track(out, title, artist, paused)) return KL_SHOW_TRACK;
    kl_closed(out);
    return KL_SHOW_NONE;
}
static int kl_decide(KlState* st, long now, int lang, const KlPhone* ph, const char* title, const char* artist, int paused, KlList* out) {
    return kl_decide_songs(st, now, lang, ph, 0, title, artist, paused, out);
}

/* ---- what is on the cluster from us, and what to do about it ---- */
/* The cluster shows the last list it got, ours or HmiMain's. While ours is meant to show and HmiMain has sent one
 * since, ours goes again, KL_AGAIN_MOST times; then that showing is given up (HmiMain's list stays) until there is
 * nothing to show or another kind of list is. A call list that is not on the cluster, because it did not go or was
 * given up, is closed: the wheel and the telephone key are the list's only while it can be seen (kl_out_list_seen).
 * The same holds for the song list (kl_out_songs_seen): a push plays an entry only while the list is on the cluster.
 * Taking ours away is tried KL_CLOSE_TRIES times. */
enum { KL_AGAIN_MOST = 2, KL_CLOSE_TRIES = 5 };
enum { KL_DO_NOTHING = 0, KL_DO_SEND, KL_DO_CLOSE, KL_DO_FORGET, KL_DO_LOSE };
enum { KL_SAY_NOTHING = 0, KL_SAY_SHOWN, KL_SAY_AGAIN, KL_SAY_TAKEN_AWAY, KL_SAY_FORGOT, KL_SAY_LOST, KL_SAY_CLOSE_GAVE_UP,
       KL_SAY_LIST_NOT_SHOWN };
struct KlOut {
    unsigned char up, shown, again, close_fails, lost, again_now;
    KlList sent;
};
static void kl_out_clear(KlOut* o) { unsigned char* p = (unsigned char*)o; for (unsigned i = 0; i < sizeof *o; ++i) p[i] = 0; }
static int kl_out_list_seen(const KlOut* o) { return o->up && o->shown == KL_SHOW_LIST; }
static int kl_out_songs_seen(const KlOut* o) { return o->up && o->shown == KL_SHOW_SONGS; }
/* What to do now. show, want: kl_decide's; replaced: HmiMain has sent a list of its own since ours went. KL_DO_SEND:
 * send want; KL_DO_CLOSE: send the closed list; KL_DO_FORGET, KL_DO_LOSE: send nothing. Then kl_out_done, always. */
static int kl_out_plan(KlOut* o, int show, const KlList* want, int replaced) {
    o->again_now = 0;
    if (show == KL_SHOW_NONE) return !o->up ? KL_DO_NOTHING : replaced ? KL_DO_FORGET : KL_DO_CLOSE;
    if (o->lost && o->lost == show) return KL_DO_NOTHING;
    if (!o->up) return KL_DO_SEND;
    if (replaced) {
        if (o->again >= KL_AGAIN_MOST) return KL_DO_LOSE;
        o->again_now = 1;
        return KL_DO_SEND;
    }
    return kl_same(want, &o->sent) ? KL_DO_NOTHING : KL_DO_SEND;
}
/* What came of it (ok: the sending went). What to say about it: KL_SAY_*. */
static int kl_out_done(KlOut* o, int plan, int ok, int show, const KlList* want, KlState* st) {
    if (show == KL_SHOW_NONE) o->lost = 0;
    if (plan == KL_DO_SEND) {
        if (!ok) {
            if (show != KL_SHOW_LIST && show != KL_SHOW_SONGS) return KL_SAY_NOTHING;   /* tried again at the next look */
            if (show == KL_SHOW_LIST) kl_list_close(st); else st->songs = 0;
            return KL_SAY_LIST_NOT_SHOWN;
        }
        int say = o->again_now ? KL_SAY_AGAIN : !o->up || o->shown != show ? KL_SAY_SHOWN : KL_SAY_NOTHING;
        if (o->again_now) ++o->again;
        else if (say == KL_SAY_SHOWN) o->again = 0;
        o->up = 1; o->shown = (unsigned char)show; o->lost = 0; o->close_fails = 0;
        kl_copy(&o->sent, want);
        return say;
    }
    if (plan == KL_DO_CLOSE) {
        if (!ok && ++o->close_fails < KL_CLOSE_TRIES) return KL_SAY_NOTHING;
        o->up = 0; o->shown = KL_SHOW_NONE; o->close_fails = 0;
        return ok ? KL_SAY_TAKEN_AWAY : KL_SAY_CLOSE_GAVE_UP;
    }
    if (plan == KL_DO_FORGET) { o->up = 0; o->shown = KL_SHOW_NONE; return KL_SAY_FORGOT; }
    if (plan == KL_DO_LOSE) {
        o->up = 0; o->shown = KL_SHOW_NONE; o->lost = (unsigned char)show;
        if (show == KL_SHOW_LIST) kl_list_close(st);
        if (show == KL_SHOW_SONGS) st->songs = 0;
        return KL_SAY_LOST;
    }
    return KL_SAY_NOTHING;
}
#endif
