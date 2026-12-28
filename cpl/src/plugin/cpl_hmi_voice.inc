/* cpl_hmi_voice.inc: voice (audio connection 0x31) and prompts (audio connection 0x58).
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= voice: audio connection 0x31 ======================= */
/* HALLAZGOS.md section 7 (AA contributors, E9x LCI C16A, car-tested with their own
 * module): the call that requests the media connection (0x08b9d308 on cm+0x6c8, release
 * 0x08b9d460 on cm+0x760) with id 0x31 connects the car's microphone to FACBMIC and
 * makes FABSDS audible. It displaces the media (music mutes; with their C4, requested
 * right after it at the picture start it made C4 fail, and C4 did not come back by
 * itself after the release). 0x80 is an entertainment source: it stays listed under
 * 0x31 and comes back by itself (voice_tick asks again only when it is gone). libcicplay does the audio (cicplay_voice_wanted: the phone has the
 * mic open or voice audio is playing; cicplay_voice_connection: 0x31 granted / gone).
 * Here, HMI thread only (auto_tick through the executor):
 *  - 0x31 is requested when libcicplay wants voice, or for CPL_VOICE_PTT_MS from a
 *    voice-key press sent as Siri (before the phone opens the mic), and the player is idle (picture
 *    hidden or never shown: calls and Siri go on in the background) or playing,
 *    never while it is starting or stopping, never while a media request is in
 *    flight; kept CPL_VOICE_HOLD_MS after the last "wanted"; refused -> retried
 *    CPL_VOICE_TRIES times, CPL_VOICE_RETRY_MS apart, per voice episode.
 *  - released when not wanted any more or when the session ended. A display start while
 *    it is held leaves 0x31 intact so active voice audio is not cut off: the picture comes
 *    at once and 0x80 is requested after 0x31 is released (audio_later). Prompts never need
 *    0x31: they play on FABNavi under 0x58 (prompt_tick).
 *  - after the release, if the picture is playing, 0x80 was ours when 0x31 came and
 *    is gone from the connection table with no other source listed, 0x80 is requested
 *    again (CPL_MEDIA_TRIES times).
 *  - the display stopping (MENU, PDC...) during voice keeps 0x31: the stop releases
 *    0x80 as usual, a refusal of that release is taken as released (iba_release_err).
 * A request without an answer by CPL_VOICE_ACK_MS is granted only if 0x31 is in the connection table (or the table
 * cannot be read), else taken back and tried again like a refused one (voice_unanswered); a release without one is
 * taken as released. */
enum { V_IDLE = 0, V_REQ, V_ON, V_REL, V_MEDIA };
enum { CONN_VOICE = 0x31, CONN_MIC = 0x2e };
static const unsigned short kPhoneConns[] = {0x40, 0x45, 0x90, 0x93};
static struct {
    int st; unsigned handle; long since;   /* request in flight (V_REQ, V_REL, V_MEDIA) */
    long last_want; int tries; long retry_at;
    int media_displaced, media_tries; long media_retry_at;
    int begin_wait, logged_want;
    int hsct_mic, hsct_mic_st, hsct_bt;    /* last reported 0x2e / phone_bt snapshot while V_ON */
} g_v;                                     /* .bss: zero = V_IDLE */
static volatile long g_v_ptt_at = 0;       /* mono_ms of the last voice-key press sent as Siri down; 0 none. Written by ptt_hook only */
static const char* volatile g_voice_note = "";
static int voice_lib() { return g_cp_voice_wanted && g_cp_voice_conn; }
static int voice_session() { return g_cp_polling && g_cp_busy && g_cp_busy(); }
static int voice_in_flight() { return g_v.st == V_REQ || g_v.st == V_REL || g_v.st == V_MEDIA; }
/* 0x80 is ours per the player's state (requested, granted, not released). */
static int media_held() { return g_iba.ready && g_iba.result[CPL_OP_AUDIO] == 1 && !g_iba.sent[CPL_OP_RELEASE]; }
static int voice_media_displaced() { return g_v.media_displaced; }
/* The player's own 0x80 release went through: nothing of it is left to bring back. */
static void voice_media_released() { g_v.media_displaced = 0; g_v.media_tries = 0; g_voice_note = ""; }
static void voice_hsct_report(const char* why, int force) {
    static const unsigned short kMic[] = {CONN_MIC};
    unsigned st = 0;
    int mic = hsct_has(kMic, 1, 0, &st);
    int mic_st = mic == 1 ? (int)st : -1;
    int bt = hsct_has(kPhoneConns, sizeof kPhoneConns / sizeof kPhoneConns[0], 0);
    if (!force && mic == g_v.hsct_mic && mic_st == g_v.hsct_mic_st && bt == g_v.hsct_bt)
        return;
    g_v.hsct_mic = mic; g_v.hsct_mic_st = mic_st; g_v.hsct_bt = bt;
    if (g_cp_voice_hsct) g_cp_voice_hsct(mic, mic_st, bt);
    if (g_logs) {
        char b[160]; unsigned n = put_str(b, 0, "voice: HSCT (");
        n = put_str(b, n, why); n = put_str(b, n, ") 0x2e="); n = put_int(b, n, mic);
        n = put_str(b, n, " state="); n = put_int(b, n, mic_st);
        n = put_str(b, n, " phone_bt="); n = put_int(b, n, bt); b[n] = 0;
        clog(b);
    }
}
static void voice_hsct_seen() {
    if (g_v.st == V_ON) voice_hsct_report("changed", 0);
}
static void voice_granted() {
    g_v.st = V_ON; g_v.tries = 0; g_v.media_tries = 0; g_v.media_retry_at = 0; g_voice_note = "";
    if (media_held()) g_v.media_displaced = 1;
    voice_hsct_report("0x31 granted", 1);
    g_cp_voice_conn(1);
    clog_val("voice: 0x31 granted, media 0x80 displaced", g_v.media_displaced);
}
static void voice_refused(long now) {
    g_v.st = V_IDLE; ++g_v.tries; g_v.retry_at = now + CPL_VOICE_RETRY_MS;
    clog_val("voice: 0x31 refused, attempt", g_v.tries);
    if (g_v.tries >= CPL_VOICE_TRIES) { g_voice_note = CPL_MSG_NOTE_MIC_REFUSED; clog("voice: 0x31 given up for this voice episode"); }
}
static void voice_media_failed(long now) {
    g_v.st = V_IDLE; ++g_v.media_tries; g_v.media_retry_at = now + CPL_MEDIA_RETRY_MS;
    clog_val("voice: media 0x80 not back, attempt", g_v.media_tries);
    if (g_v.media_tries >= CPL_MEDIA_TRIES) g_voice_note = CPL_MSG_NOTE_SOUND_LOST;
}
/* No answer to the 0x31 request by CPL_VOICE_ACK_MS. Not in the connection table: there is no microphone and no voice
 * output, so it is not granted. Taken back (Remove, its answer is nobody's, so a late Build does not stay up) and asked
 * for again after CPL_VOICE_RETRY_MS while the phone still wants it. */
static void voice_unanswered(long now) {
    static const unsigned short kVoice[] = {CONN_VOICE};
    unsigned state = 0;
    int in = hsct_has(kVoice, 1, 0, &state);
    if (in == 1) { clog_val("voice: no answer to 0x31, listed in the connection table, state", (int)state); voice_granted(); return; }
    if (in < 0) { clog("voice: no answer to 0x31, connection table not readable: taken as granted"); voice_granted(); return; }
    clog("voice: no answer to 0x31 and not listed: not granted");
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    unsigned h = iba_handle();
    if (iba_before("take back 0x31"))
        clog_val("voice: 0x31 taken back, rc", ((Connection)iba_a(0x08b9d460UL))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_VOICE));
    voice_refused(now);
}
/* Sends one request through the audio connection proxy; 1 if the call accepted it. */
static int voice_issue(int st, int conn, long now) {
    const char* tag = st == V_REL ? "release audio 0x31" : conn == CONN_VOICE ? "request audio 0x31" : "request audio 0x80 again";
    if (!iba_before(tag)) return 0;
    unsigned h = iba_handle();
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    int rc = st == V_REL ? ((Connection)iba_a(0x08b9d460UL))(iba_cm(CM_REMOVE), (unsigned short)h, (unsigned short)conn)
                         : ((Connection)iba_a(0x08b9d308UL))(iba_cm(CM_BUILD), (unsigned short)h, (unsigned short)conn);
    clog_val(tag, rc);
    if (!rc) return 0;
    g_v.st = st; g_v.handle = h; g_v.since = now;
    return 1;
}
/* From the audio connection listeners (see iba_audio_ack): 1 if the answer was ours. */
static int voice_result(int release, unsigned h, int ok) {
    if (!voice_in_flight() || h != g_v.handle || release != (g_v.st == V_REL)) return 0;
    if (pthread_self() != g_iba_tid) { g_iba_suspended = 1; return 1; }
    long now = mono_ms();
    if (g_v.st == V_REQ) { if (ok) voice_granted(); else voice_refused(now); }
    else if (g_v.st == V_REL) { g_v.st = V_IDLE; clog_val("voice: 0x31 released, ok", ok); }
    else if (ok) {
        g_v.st = V_IDLE; g_v.media_displaced = 0; g_voice_note = ""; clog_media("back after voice", 1);
        g_ent_seen = 0; g_ent_gone_ms = 0; g_ent_other = 0;   /* listed again by the next table update */
    }
    else voice_media_failed(now);
    return 1;
}
static int prompt_in_flight();
/* A display start waits for an answer on its way; 0x31 itself does not hold it (audio_later), nor does 0x58. */
static int voice_blocks_begin() { return voice_in_flight() || prompt_in_flight(); }
/* HMI thread. A voice-key press sent to the phone as Siri: request 0x31 immediately from the press for
 * CPL_VOICE_PTT_MS rather than waiting for the phone to open the mic, overlapping the CIC's 0x31 grant latency with
 * Siri activation so FACBMIC is live before the user speaks. */
static int voice_ptt_wanted(long now) {
    long at = g_v_ptt_at;
    return at && (unsigned long)(now - at) < (unsigned long)CPL_VOICE_PTT_MS;
}
/* The executor worker has to keep ticking for the voice code. */
static int voice_needs_tick() {
    if (!voice_lib()) return 0;
    if (g_v.st != V_IDLE || g_v.begin_wait) return 1;
    if (voice_session() && (g_cp_voice_wanted() || voice_ptt_wanted(mono_ms()))) return 1;
    return g_v.media_displaced && g_auto_player.phase == AUTO_PLAYING && g_v.media_tries < CPL_MEDIA_TRIES;
}
static void voice_tick(void* app, long now) {
    if (!voice_lib()) return;
    int session = voice_session();
    int phone = session && g_cp_voice_wanted();
    int wanted = phone || (session && voice_ptt_wanted(now));
    if (wanted) g_v.last_want = now;
    int say = phone ? 1 : wanted ? 2 : 0;
    if (say != g_v.logged_want) { g_v.logged_want = say; clog_val("voice wanted (1 phone, 2 voice key only)", say); }
    if (voice_in_flight()) {
        if ((unsigned long)(now - g_v.since) <= (unsigned long)CPL_VOICE_ACK_MS) return;
        if (g_v.st == V_REQ) voice_unanswered(now);
        else if (g_v.st == V_REL) { clog("voice: no answer to the 0x31 release, taken as released"); g_v.st = V_IDLE; }
        else { clog("voice: no answer to audio 0x80 again"); voice_media_failed(now); }
        return;
    }
    /* Voice before the picture was ever shown: the check registers the listeners. */
    if (wanted && !g_iba_checked) iba_check(app);
    /* One request at a time through the proxy: the player's, the prompts' (0x58) and ours. */
    if (!g_iba.ready || g_iba_suspended || g_iba.pending() || prompt_in_flight()) return;
    int phase = g_auto_player.phase;
    if (g_v.st == V_ON) {
        int hold = session && (unsigned long)(now - g_v.last_want) < (unsigned long)CPL_VOICE_HOLD_MS;
        if (hold) return;
        clog(!session ? "voice: session ended -> release 0x31" : "voice: done -> release 0x31");
        g_cp_voice_conn(0);
        if (!voice_issue(V_REL, CONN_VOICE, now)) { clog("voice: 0x31 release not sent"); g_v.st = V_IDLE; }
        return;
    }
    if (g_iba.audio_later && session && !wanted && !g_iba.stopping) { g_iba.audio_later = 0; clog("voice: 0x31 is free -> audio 0x80 for the running display"); }
    if (!wanted) { g_v.tries = 0; g_v.retry_at = 0; if (g_v.media_tries < CPL_MEDIA_TRIES) g_voice_note = ""; }
    if (wanted && !g_v.begin_wait && (phase == AUTO_IDLE || phase == AUTO_PLAYING) &&
        g_v.tries < CPL_VOICE_TRIES && (long)(now - g_v.retry_at) >= 0) {
        if (!voice_issue(V_REQ, CONN_VOICE, now)) voice_refused(now);
        return;
    }
    if (!wanted && g_v.media_displaced && phase == AUTO_PLAYING && !g_iba.stopping && media_held() &&
        g_v.media_tries < CPL_MEDIA_TRIES && (long)(now - g_v.media_retry_at) >= 0) {
        /* An entertainment source stays listed under 0x31 (as 0xbe did) and comes back by itself; one that is gone
           while another is listed was replaced by the driver: not taken back (bg_tick ends the display). */
        int in = ent_listed();
        if (in == 1) { g_v.media_displaced = 0; clog("voice: 0x80 still listed after 0x31, not asked for again"); return; }
        if (in < 0) return;   /* not readable now: next tick */
        if (ent_other_listed() == 1) { g_v.media_displaced = 0; clog("voice: another source was picked meanwhile"); return; }
        clog_media("asked for again after voice, attempt", g_v.media_tries + 1);
        if (!voice_issue(V_MEDIA, CONN_ENT, now)) voice_media_failed(now);
    }
}
/* ======================= prompts: audio connection 0x58 ======================= */
/* CarPlay's prompts (stream 101: turn-by-turn, alerts) play on FABNavi, BMW's navigation voice output, under connection
 * 0x58. Second's connection table (0x09884724): 0x58 = eSRC_NAV_AUTO, source 52.00.1, sink 22.01.4, interrupt. Root plays
 * it on DSP sink 4 (NAV1), apart from the music on sink 2 and speech (0x31, SDSO) on sink 5, with the cross action
 * NAVI_AUTO over AUX_IN = 1 (both stay active): the DSP sums them, and calcEntVolume turns the music down to the NAV
 * volume minus its delta while it plays. Second's gate (canConnIDBeBuiltUp) counts a source without a device plugin as
 * ready, as for 0x31. Hardware mixing on FABNavi keeps the music queue in the DSP deep so transient SH4 stalls do not
 * cause audio gaps.
 * HMI thread only (auto_tick), as voice_tick:
 *  - 0x58 is requested while libcicplay has a prompt queued or playing (cicplay_prompt_wanted), in any phase of the
 *    player, never while another request (the player's, 0x31's) is in flight; kept CPL_PROMPT_HOLD_MS after the last
 *    "wanted"; refused -> retried CPL_PROMPT_TRIES times, CPL_PROMPT_RETRY_MS apart, per prompt.
 *  - released when not wanted any more or when the session ended.
 *  - 0x80 stays ours under it (cross action 1, read): nothing is asked for again after it.
 * A request without an answer by CPL_VOICE_ACK_MS is granted only if 0x58 is in the connection table, else taken back
 * and given up for the prompt (prompt_unanswered); a release without one is taken as released. */
enum { P_IDLE = 0, P_REQ, P_ON, P_REL };
enum { CONN_PROMPT = 0x58 };
static struct {
    int st; unsigned handle; long since;   /* request in flight (P_REQ, P_REL) */
    long last_want; int tries; long retry_at; int logged_want;
} g_p;                                     /* .bss: zero = P_IDLE */
static int prompt_lib() { return g_cp_prompt_wanted && g_cp_prompt_conn; }
static int prompt_in_flight() { return g_p.st == P_REQ || g_p.st == P_REL; }
static int prompt_issue(int st, long now) {
    const char* tag = st == P_REL ? "release audio 0x58" : "request audio 0x58";
    if (!iba_before(tag)) return 0;
    unsigned h = iba_handle();
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    int rc = st == P_REL ? ((Connection)iba_a(0x08b9d460UL))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_PROMPT)
                         : ((Connection)iba_a(0x08b9d308UL))(iba_cm(CM_BUILD), (unsigned short)h, CONN_PROMPT);
    clog_val(tag, rc);
    if (!rc) return 0;
    g_p.st = st; g_p.handle = h; g_p.since = now;
    return 1;
}
static void prompt_granted() {
    g_p.st = P_ON; g_p.tries = 0;
    g_cp_prompt_conn(1);
    clog("prompts: 0x58 granted (FABNavi, the CIC mixes it over the music)");
}
static void prompt_refused(long now) {
    g_p.st = P_IDLE; ++g_p.tries; g_p.retry_at = now + CPL_PROMPT_RETRY_MS;
    clog_val("prompts: 0x58 refused, attempt", g_p.tries);
    if (g_p.tries >= CPL_PROMPT_TRIES) clog("prompts: 0x58 given up for this prompt (it expires unheard)");
}
/* No answer to the request by CPL_VOICE_ACK_MS. Listed in the connection table (any state): granted. Otherwise it is not
 * granted: taken back (Remove, its answer is nobody's, so a late Build does not stay up with the music held down) and
 * given up for this prompt, which expires unheard. No retry: a navigation unit that does not answer 0x58 (the Asian
 * programs' navigation refuses it unless its own guidance asked) would hold every other request another 5 s per try. */
static void prompt_unanswered(long now) {
    static const unsigned short kPrompt[] = {CONN_PROMPT};
    unsigned state = 0;
    int in = hsct_has(kPrompt, 1, 0, &state);
    if (in == 1) { clog_val("prompts: no answer to 0x58, listed in the connection table, state", (int)state); prompt_granted(); return; }
    clog_val("prompts: no answer to 0x58 and not listed (0 not listed, -1 table not readable): not granted", in);
    g_p.st = P_IDLE; g_p.tries = CPL_PROMPT_TRIES; g_p.retry_at = now;
    typedef int (*Connection)(void*, unsigned short, unsigned short);
    unsigned h = iba_handle();
    if (iba_before("take back 0x58"))
        clog_val("prompts: 0x58 taken back, rc", ((Connection)iba_a(0x08b9d460UL))(iba_cm(CM_REMOVE), (unsigned short)h, CONN_PROMPT));
    clog("prompts: 0x58 given up for this prompt (it expires unheard)");
}
/* From the audio connection listeners (see iba_audio_ack): 1 if the answer was ours. */
static int prompt_result(int release, unsigned h, int ok) {
    if (!prompt_in_flight() || h != g_p.handle || release != (g_p.st == P_REL)) return 0;
    if (pthread_self() != g_iba_tid) { g_iba_suspended = 1; return 1; }
    if (g_p.st == P_REQ) { if (ok) prompt_granted(); else prompt_refused(mono_ms()); }
    else { g_p.st = P_IDLE; clog_val("prompts: 0x58 released, ok", ok); }
    return 1;
}
/* The executor worker has to keep ticking for the prompts. */
static int prompt_needs_tick() {
    if (!prompt_lib()) return 0;
    if (g_p.st != P_IDLE) return 1;
    return voice_session() && g_cp_prompt_wanted();
}
static void prompt_tick(void* app, long now) {
    if (!prompt_lib()) return;
    int session = voice_session();
    int wanted = session && g_cp_prompt_wanted();
    if (wanted) g_p.last_want = now;
    if (wanted != g_p.logged_want) { g_p.logged_want = wanted; clog_val("prompt wanted", wanted); }
    if (prompt_in_flight()) {
        if ((unsigned long)(now - g_p.since) <= (unsigned long)CPL_VOICE_ACK_MS) return;
        if (g_p.st == P_REQ) prompt_unanswered(now);
        else { clog("prompts: no answer to the 0x58 release, taken as released"); g_p.st = P_IDLE; }
        return;
    }
    /* A prompt before the picture was ever shown: the check registers the listeners. */
    if (wanted && !g_iba_checked) iba_check(app);
    if (!g_iba.ready || g_iba_suspended || g_iba.pending() || voice_in_flight()) return;
    if (g_p.st == P_ON) {
        if (session && (unsigned long)(now - g_p.last_want) < (unsigned long)CPL_PROMPT_HOLD_MS) return;
        clog(!session ? "prompts: session ended -> release 0x58" : "prompts: done -> release 0x58");
        g_cp_prompt_conn(0);
        if (!prompt_issue(P_REL, now)) { clog("prompts: 0x58 release not sent"); g_p.st = P_IDLE; }
        return;
    }
    if (!wanted) { g_p.tries = 0; g_p.retry_at = 0; return; }
    if (g_p.tries < CPL_PROMPT_TRIES && (long)(now - g_p.retry_at) >= 0 && !prompt_issue(P_REQ, now)) prompt_refused(now);
}
