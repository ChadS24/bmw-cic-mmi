/* cpl_hmi_settings.inc: the Settings page, the Dark mode page, the Phones pages, Add a phone and pairing.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ---------------- Settings button and its page (CPPlugin.xml 520..526, 550..561, 566, 600..606) ---------------- */
/* Main page: Settings (action 520) opens page 600 with its actionEvent (triggerEvent, as page 410 is): Logging (521)
 * Auto-open (522) and CIC messages (526, popups.on), one press on or off, Dark mode (525, "Dark mode: <choice>"), which opens the "Dark mode" page,
 * and a note that is only there when a change could not be saved. The rows switched by a press are
 * BMW's checkboxes: model is a raBoolModel, the tick, textModel the text. HmiMain does not move the tick on a press, it
 * only shows the model, so the tick is what this code last sent: how the setting really is. The page's title is its
 * hmiState's textModel; its text= is the English one. Runs on the HMI thread (CPPlugin.so's onSetting). */
enum {
    SET_ACTIONS = 5,                                                           /* 520..522, then 525, 526 (CPPlugin.so's 3, 4) */
    SET_M_TITLE = 550, SET_M_LOGS = 551, SET_M_AUTO = 552, SET_M_NOTE = 553, SET_M_DARK = 554,   /* texts */
    SET_M_POPUPS = 555,
    SET_T_LOGS = 560, SET_T_AUTO = 561, SET_T_POPUPS = 566,                    /* ticks */
    SET_I_PAGE = 0, SET_I_LOGS = 1, SET_I_AUTO = 2, SET_I_DARK = 3, SET_I_POPUPS = 4,   /* cicplay_hmi_settings' i */
    SET_EV_PAGE = 524                                                          /* actionEvent 524 -> hmiAction 523 -> page 600 */
};
static volatile int g_set_auto = 0;      /* auto-open's tick */
static volatile int g_set_failed = 0;    /* the last change could not be saved */
static volatile int g_set_shown = 0;     /* the page has been filled in once */

/* A row's tick; b: the start of its text, a '*' if HmiMain cannot be told the tick. */
static unsigned set_tick(void* app, unsigned model, int on, char* b, unsigned cap) {
    return host_tick(app, model, on) || !on ? 0 : put_cap(b, 0, cap, "* ");
}
/* Why auto-open does not run though it is on, or is off without being set to: after its name. */
static unsigned set_auto_why(char* b, unsigned n, unsigned cap) {
    int s = g_ao_state;
    int w = s == AO_CRASH ? CPL_S_CRASH : s == AO_NOHMI ? CPL_S_NO_HMI : s == AO_NOLIB ? CPL_S_NO_USB : s == AO_PAUSED ? CPL_S_PAUSE : -1;
    if (w < 0) return n;
    n = put_cap(b, n, cap, " (");
    n = cpl_set_put(b, n, cap, w, g_lang);
    return put_cap(b, n, cap, ")");
}
static void set_send(void* app) {
    char b[200];
    b[cpl_word_put(b, 0, sizeof b, CPL_W_BTN_SETTINGS, g_lang)] = 0;
    ui(app, SET_M_TITLE, b);
    unsigned n = set_tick(app, SET_T_LOGS, g_logs, b, sizeof b);
    b[cpl_set_put(b, n, sizeof b, CPL_S_LOGS, g_lang)] = 0;
    ui(app, SET_M_LOGS, b);
    n = set_tick(app, SET_T_AUTO, g_set_auto, b, sizeof b);
    n = cpl_set_put(b, n, sizeof b, CPL_S_AUTO, g_lang);
    b[set_auto_why(b, n, sizeof b)] = 0;
    ui(app, SET_M_AUTO, b);
    n = set_tick(app, SET_T_POPUPS, file_exists(CPL_POPUPS_ON), b, sizeof b);
    b[cpl_set_put(b, n, sizeof b, CPL_S_POPUPS, g_lang)] = 0;
    ui(app, SET_M_POPUPS, b);
    n = tr_append(b, 0, sizeof b, CPL_MSG_DARK_ROW);
    b[tr_append(b, n, sizeof b, kDarkText[g_dark_mode])] = 0;
    ui(app, SET_M_DARK, b);
    b[g_set_failed ? cpl_set_put(b, 0, sizeof b, CPL_S_NOT_SAVED, g_lang) : put_cap(b, 0, sizeof b, " ")] = 0;
    ui(app, SET_M_NOTE, b);
}
/* Called after every change, by the HMI thread and the auto-open thread: the one that sees another's change come in
 * meanwhile sends again, so the page never keeps an older state. */
static volatile unsigned g_set_gen = 0;
static void set_show(void* app) {
    if (!app) return;
    unsigned gen;
    ++g_set_gen;
    do { gen = g_set_gen; set_send(app); } while (gen != g_set_gen);
}
/* Auto-open thread: its state changed, perhaps on its own (paused after failed starts). */
static void set_auto_changed() {
    if (!g_set_shown) return;
    g_set_auto = !ao_is_off();
    set_show(g_app);
}
/* The page opens: what the files say now, should something else have changed them (CPPlugin.so does it for logging). */
static void set_read() {
    g_logs = file_exists(CPL_LOGS_ON);
    int off = file_exists(CPL_AUTO_OFF);
    if (off == g_ao_off) return;
    g_ao_off = off;
    if (g_ao_state != AO_CRASH && g_ao_state != AO_PAUSED) g_ao_state = off ? AO_OFF : AO_WAIT;
}
/* ---- "Dark mode" page, opened by Settings' Dark mode row: BMW's radio buttons, one raBoolModel each, set here after
 * every press as the Settings ticks are (HmiMain only shows the model), so the chosen one is the one saved. A '*' before
 * the chosen one's text where HmiMain cannot be told. Then the line of what the car says. HMI thread. ---- */
static void dark_page(void* app) {
    char b[64];
    for (int m = 0; m < DARK_MODES; ++m) {
        unsigned n = set_tick(app, DARK_T_FIRST + m, m == g_dark_mode, b, sizeof b);
        b[tr_append(b, n, sizeof b, kDarkText[m])] = 0;
        ui(app, DARK_M_TEXT + m, b);
    }
    dark_line();
}
/* CPPlugin.so: the page is shown (CPL_DARK_SHOW), or a radio button was pressed (DARK_*). */
static void hmi_on_dark(void* app, int what) {
    if (what >= 0 && what < DARK_MODES) {
        int ok = dark_save(what);
        clog_val("dark mode chosen (0 never, 1 with the lights, 2 at night, 3 always)", what);
        if (!ok) clog("dark mode: could not be saved");
    }
    dark_set(dark_file());   /* what is saved: the choice, or the one before if it could not be */
    dark_page(app);
    if (g_set_shown) set_show(app);   /* Settings' Dark mode row */
}
/* ---- the Settings rows pressed (set_action): CIC messages, logging; the main page opened ---- */
/* CIC messages: popups.on made or removed. It is read each time CarPlay's picture is shown, which it is not while the
 * Settings page is, so a session that is running follows when CarPlay is back on screen. 1 ok, 0 it stays as it is. */
static int popups_set(int on) {
    if (on) touch(CPL_POPUPS_ON, 1); else unlink(CPL_POPUPS_ON);
    if (file_exists(CPL_POPUPS_ON) != on) return 0;
    clog(on ? "CIC messages over CarPlay on" : "CIC messages over CarPlay off");
    return 1;
}
/* CPPlugin.so's onSetting: i 0..2 = action - 520, 3 = action 525, 4 = 526. Returns 1 when CPPlugin.so is to switch logging (its
 * file and flag). */
static int set_action(void* app, int i) {
    if (i == SET_I_PAGE) {
        set_read();
        dark_set(dark_file());
        g_set_auto = !ao_is_off(); g_set_failed = 0; g_set_shown = 1;
        set_show(app);
        host_trigger(app, SET_EV_PAGE);
        return 0;
    }
    if (!g_set_shown) return 0;   /* a row of a page CPPlugin's 520 never filled in */
    if (i == SET_I_LOGS) return 1;         /* then hmi_on_logs */
    if (i == SET_I_DARK) {                 /* Dark mode: its page */
        hmi_on_dark(app, CPL_DARK_SHOW);
        host_trigger(app, DARK_EV_PAGE);
        return 0;
    }
    if (i == SET_I_POPUPS) {                 /* CIC messages */
        g_set_failed = !popups_set(!file_exists(CPL_POPUPS_ON));
        if (g_set_failed) clog("settings: popups.on NOT written");
        set_show(app);
        return 0;
    }
    g_set_failed = !ao_set(!g_set_auto);
    if (g_set_failed) clog("settings: auto-open NOT written");
    g_set_auto = !ao_is_off();
    set_show(app);
    return 0;
}
/* CPPlugin.so tried to switch logging (set_action returned 1); on: how it is now. */
static void hmi_on_logs(void* app, int on) {
    g_set_failed = on == g_logs;
    g_logs = on;
    set_show(app);
}
static void hmi_on_page_open(void* app) {
    status_resend(app);
}
/* ---- "Phones" pages: "Add a phone" and the list of the phones in the order they are called (bt_stack.c), the page of
 * one (Main phone, Connect, Remove) and the page that asks before one is removed. HMI thread only. ---- */
static bt_phone g_ph[CPL_PHONE_ROWS];
static int g_ph_n;              /* how many of g_ph are phones */
static char g_ph_mac[sizeof ((bt_phone*)0)->mac];       /* the phone whose page is open */

#define PHONE_TEXT_MAX (BT_PHONE_NAME + 64)   /* a name and the texts around it */
static int phone_same(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return *a == *b; }
static unsigned put_phone(char* t, unsigned n, const bt_phone& p) {
    if (p.name[0]) return put_str(t, n, p.name);
    n = put_str(t, n, CPL_MSG_PHONE_NONAME);
    t[n++] = p.mac[12]; t[n++] = p.mac[13]; t[n++] = p.mac[15]; t[n++] = p.mac[16];
    return n;
}
static void ui_rows(void* a, unsigned m, const char* const* rows, int n) { if (a && g_host.ui_rows) g_host.ui_rows(a, m, rows, n); }
static void ui_bool(void* a, unsigned m, int on) { if (a && g_host.ui_bool) g_host.ui_bool(a, m, on); }
static int phones_read() {
    int all = bt_phones_list(CPL_STATE_DIR, g_ph, CPL_PHONE_ROWS);
    g_ph_n = all < 0 ? 0 : all < CPL_PHONE_ROWS ? all : CPL_PHONE_ROWS;
    return g_ph_n;
}
static void phones_show(void* app) {
    static char t[CPL_PHONE_ROWS][PHONE_TEXT_MAX];
    const char* rows[CPL_PHONE_ROWS];
    int last = 1;
    phones_read();
    for (int i = 0; i < g_ph_n; ++i) {
        const bt_phone& p = g_ph[i];
        unsigned n = put_phone(t[i], 0, p);
        n = put_str(t[i], n, p.main ? CPL_MSG_PHONE_IS_MAIN : p.used && last ? CPL_MSG_PHONE_IS_LAST : "");
        n = put_str(t[i], n, p.here ? CPL_MSG_PHONE_HERE : "");
        t[i][n] = 0;
        if (!p.main) last = 0;
        rows[i] = t[i];
    }
    if (g_ph_n) ui_rows(app, MODEL_PHONE_LIST, rows, g_ph_n);
    else { rows[0] = CPL_MSG_PHONES_NONE; ui_rows(app, MODEL_PHONE_LIST, rows, 1); }   /* a row that does nothing */
}
static const bt_phone* phone_chosen() {
    phones_read();
    for (int i = 0; i < g_ph_n; ++i) if (phone_same(g_ph[i].mac, g_ph_mac)) return &g_ph[i];
    return 0;
}
/* What the last press on the Phone page could not do: said in that button's own text, the page has no other line. */
enum { PHONE_OK, PHONE_CONNECT_BUSY, PHONE_REMOVE_BUSY, PHONE_MAIN_NOT_SAVED };
static void phone_show(void* app, int why) {
    char t[PHONE_TEXT_MAX];
    const bt_phone* p = phone_chosen();
    if (!p) return;
    t[put_phone(t, 0, *p)] = 0;
    ui(app, MODEL_PHONE_TITLE, t);
    ui(app, MODEL_PHONE_MAIN_TEXT, why == PHONE_MAIN_NOT_SAVED ? CPL_MSG_PHONE_MAIN_NOT_SAVED : CPL_MSG_PHONE_MAIN);
    ui_bool(app, MODEL_PHONE_MAIN, p->main);
    ui(app, MODEL_PHONE_CONNECT, p->here ? CPL_MSG_PHONE_CONNECTED
                                 : why == PHONE_CONNECT_BUSY ? CPL_MSG_PHONE_CONNECT_BUSY : CPL_MSG_PHONE_CONNECT);
    ui(app, MODEL_PHONE_REMOVE, why == PHONE_REMOVE_BUSY ? CPL_MSG_PHONE_REMOVE_BUSY : CPL_MSG_PHONE_REMOVE);
}
static void phone_del_show(void* app) {
    char t[PHONE_TEXT_MAX];
    const bt_phone* p = phone_chosen();
    if (!p) return;
    t[put_str(t, put_phone(t, put_str(t, 0, CPL_MSG_PHONE_REMOVE_ASK), *p), CPL_MSG_PHONE_REMOVE_END)] = 0;
    ui(app, MODEL_PHONE_DEL_LINE, t);
    ui(app, MODEL_PHONE_DEL_YES, CPL_MSG_PHONE_REMOVE);
    ui(app, MODEL_PHONE_DEL_NO, CPL_MSG_PHONE_KEEP);
}
/* ---- "Add a phone": what to do on the iPhone, then Next turns Bluetooth on (a session, as Connect) and keeps the known
 * phones out (bt_phones_ask). The pairing page opens by itself once the iPhone asks; Yes goes to the CarPlay page, where
 * the session goes on to the picture. HMI thread only. ---- */
enum { ADD_STEPS, ADD_WAIT, ADD_AGAIN, ADD_BUSY };
static int g_add = ADD_STEPS;
static void add_show(void* app) {
    char name[CPL_NAME_MAX], t[400];
    const char* f = g_add == ADD_WAIT ? CPL_MSG_ADD_WAIT : g_add == ADD_AGAIN ? CPL_MSG_ADD_AGAIN
                  : g_add == ADD_BUSY ? CPL_MSG_ADD_BUSY : CPL_MSG_ADD_STEPS;
    cpl_name_read(CPL_NAME_TXT, CPL_NAME, name, sizeof name);
    unsigned n = 0;   /* f with its one %s (or none) filled; the texts and a name fit t */
    for (; *f && !(f[0] == '%' && f[1] == 's'); ++f) t[n++] = *f;
    if (*f) { n = put_str(t, n, name); n = put_str(t, n, f + 2); }
    t[n] = 0;
    ui(app, MODEL_ADD_TEXT, t);
    ui(app, MODEL_ADD_NEXT, g_add == ADD_WAIT || g_add == ADD_AGAIN ? CPL_MSG_ADD_WAITING : CPL_MSG_ADD_NEXT);
}
static void add_open(void* app, int state) {
    g_add = state;
    add_show(app);
    host_trigger(app, EVENT_ADD);
}
static void add_next(void* app) {
    if (g_add == ADD_WAIT || g_add == ADD_AGAIN) { add_show(app); return; }   /* waiting already: Next shows "Waiting" */
    if (bt_phones_ask(0) != 0) { clog("phones: add, a phone is connected"); g_add = ADD_BUSY; add_show(app); return; }
    clog("phones: add, waiting for the new phone");
    g_add = ADD_WAIT;
    add_show(app);
    do_connect(app, 0);
}
/* ---- Bluetooth pairing page: the code the stack waits on (bt_phones_pairing), to compare with the iPhone's. The poll
 * thread notices a new code within a second and posts JOB_PAIR; the page opens on the HMI thread. ---- */
static volatile int g_pair_polled;        /* poll thread: the request last posted, and whether it had a name */
static volatile int g_pair_polled_named;
static int g_pair_shown;                  /* the request on the page, 0: none (HMI thread) */

static void pair_poll() {
    char code[BT_PAIR_DIGITS + 1], name[BT_PHONE_NAME];
    int r = bt_phones_pairing(code, name), named = r && name[0];
    if (r == g_pair_polled && named == g_pair_polled_named) return;
    g_pair_polled = r; g_pair_polled_named = named;
    if (!hmi_post(JOB_PAIR)) clog("pairing: the code page not opened (HMI executor not usable)");
}
/* The page for the code waiting now; open: bring it on screen if it is a new one. */
static void pair_show(void* app, int open) {
    char code[BT_PAIR_DIGITS + 1], name[BT_PHONE_NAME], t[BT_PHONE_NAME + 128];   /* the name and the texts around it */
    int r = bt_phones_pairing(code, name);
    if (!r) {
        if (g_pair_shown) {   /* gone unanswered: no answer in time, or the iPhone ended it */
            g_pair_shown = 0;
            clog("pairing: the code left the page unanswered");
            ui(app, MODEL_PAIR_TEXT, CPL_MSG_PAIR_ENDED);
            ui(app, MODEL_PAIR_CODE, "");
        }
        return;
    }
    int fresh = r != g_pair_shown;
    g_pair_shown = r;
    /* the text, an Info label: "Pairing with <name>. Does the iPhone show the code below?"; under it the code on a line
     * of its own (a plain label, so it stands apart from the text), then Yes / No */
    unsigned n = put_str(t, put_str(t, 0, CPL_MSG_PAIR_WITH), name[0] ? name : CPL_MSG_PAIR_NONAME);
    n = put_str(t, put_str(t, n, ". "), CPL_MSG_PAIR_ASK);
    t[n] = 0;
    ui(app, MODEL_PAIR_TEXT, t);
    n = put_str(t, 0, CPL_MSG_PAIR_CODE);
    for (int i = 0; i < BT_PAIR_DIGITS && code[i]; ++i) { if (i == 3) t[n++] = ' '; t[n++] = code[i]; }
    t[n] = 0;
    ui(app, MODEL_PAIR_CODE, t);
    ui(app, MODEL_PAIR_YES, CPL_MSG_PAIR_YES);
    ui(app, MODEL_PAIR_NO, CPL_MSG_PAIR_NO);
    if (fresh && open) { clog("pairing: the code page opened"); host_trigger(app, EVENT_PAIR); }
}
static void pair_job(void* app) { if (app) pair_show(app, 1); }
/* Yes, taken: the CarPlay page, its status line follows the session to the picture. No, or the code gone: the steps
 * again, to try once more from the iPhone (the known phones stay out for the rest of bt_phones_ask's two minutes). */
static void pair_answer(void* app, int yes) {
    int r = g_pair_shown;
    g_pair_shown = 0;
    int ok = r && bt_phones_confirm(r, yes) == 0;
    clog_val(yes ? "pairing: Yes on the page, taken" : "pairing: No on the page, taken", ok);
    if (ok && yes) host_trigger(app, EVENT_MAIN);
    else add_open(app, ADD_AGAIN);
}
/* ---- CPPlugin.so's events for the Phones, Add a phone and pairing pages (hmi_on_phones) ---- */
static void hmi_on_phones(void* app, int what) {
    if (!app) return;
    if (what == CPL_PAIR_SHOW) { pair_show(app, 0); return; }
    if (what == CPL_PAIR_YES || what == CPL_PAIR_NO) { pair_answer(app, what == CPL_PAIR_YES); return; }
    if (what == CPL_ADD_SHOW) { add_show(app); return; }
    if (what == CPL_ADD_NEXT) { add_next(app); return; }
    if (what == CPL_PHONES_ADD) { add_open(app, ADD_STEPS); return; }
    if (what >= CPL_PHONE_ROW) {
        int i = what - CPL_PHONE_ROW;
        if (i >= g_ph_n) return;      /* "No phones yet" */
        g_ph_mac[put_str(g_ph_mac, 0, g_ph[i].mac)] = 0;
        phone_show(app, PHONE_OK);
        host_trigger(app, EVENT_PHONE);
        return;
    }
    if (what == CPL_PHONES_SHOW || what == CPL_PHONES_OPEN) {
        phones_show(app);
        if (what == CPL_PHONES_OPEN) host_trigger(app, EVENT_PHONES);
        return;
    }
    if (what == CPL_PHONE_SHOW) { phone_show(app, PHONE_OK); return; }
    if (what == CPL_PHONE_DEL_SHOW) { phone_del_show(app); return; }
    const bt_phone* p = phone_chosen();
    if (!p) {   /* gone meanwhile (removed, or forgotten after a new pairing): back to the list */
        if (what == CPL_PHONE_DEL_YES || what == CPL_PHONE_DEL_NO) { phones_show(app); host_trigger(app, EVENT_PHONES); }
        return;
    }
    if (what == CPL_PHONE_MAIN) {
        int ok = bt_phones_set_main(CPL_STATE_DIR, g_ph_mac, !p->main) == 0;
        clog_val("phones: main phone changed, saved", ok);
        phone_show(app, ok ? PHONE_OK : PHONE_MAIN_NOT_SAVED);   /* the tick box as saved, also if it ticked itself */
    } else if (what == CPL_PHONE_CONNECT) {
        if (p->here) { phone_show(app, PHONE_OK); return; }   /* its button says "Connected" */
        if (bt_phones_ask(g_ph_mac) != 0) { phone_show(app, PHONE_CONNECT_BUSY); return; }
        clog("phones: connect now");
        do_connect(app, 0);
        host_trigger(app, EVENT_MAIN);
    } else if (what == CPL_PHONE_REMOVE) {
        if (p->here) { phone_show(app, PHONE_REMOVE_BUSY); return; }
        phone_del_show(app);
        host_trigger(app, EVENT_PHONE_DEL);
    } else if (what == CPL_PHONE_DEL_NO) {
        phone_show(app, PHONE_OK);
        host_trigger(app, EVENT_PHONE);
    } else if (what == CPL_PHONE_DEL_YES) {
        if (p->here) { phone_show(app, PHONE_REMOVE_BUSY); host_trigger(app, EVENT_PHONE); return; }
        int ok = bt_phones_remove(CPL_STATE_DIR, g_ph_mac) == 0;
        clog_val("phones: one removed, saved", ok);
        phones_show(app);   /* the row gone says it; a row still there, that it was not */
        host_trigger(app, EVENT_PHONES);
    }
}
