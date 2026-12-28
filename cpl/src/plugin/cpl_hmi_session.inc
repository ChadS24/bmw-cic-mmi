/* cpl_hmi_session.inc: the CarPlay session: auto-open's shared state, the patched DSP image, auxsrc and apnnav.on,
 * decoder 3, the steps run ahead of Connect, the status line, the poll thread and Connect (do_connect); the location
 * caches and hmi_on_location.
 * Part of cpl_hmi.cpp (included there, in its anonymous namespace): not built on its own. */
/* ======================= CarPlay session ======================= */
/* ---- auto-open's state, and how an automatic start ends (ao_cancel, ao_done) ---- */
/* Auto-open state (see the auto-open section below). */
enum { AO_WAIT, AO_ON, AO_OFF, AO_CRASH, AO_NOHMI, AO_NOLIB, AO_PAUSED };
static volatile int g_ao_state = AO_WAIT;
static volatile int g_ao_running = 0;     /* an automatic start is in progress (marker on the HDD) */
static volatile int g_ao_fails = 0;       /* automatic starts in a row without a picture */
static volatile long g_ao_last_end = 0;   /* mono_ms() of the last session end */
static volatile long g_ao_trigger_ms = 0; /* mono_ms() of the last automatic start */
static volatile int g_ao_marked = 0;      /* this automatic start's marker is still on the HDD */
static volatile int g_ao_ahead = 0;       /* ao_trigger started libcicplay's session itself, do_connect has not taken it over (under g_auto_mtx) */
static volatile int g_prep_stop = 0;      /* the steps run ahead of Connect (prep_thread): the next one is left out */
static volatile int g_ao_need_unplug = 0; /* a session ran: wait until the phone is seen unplugged */
/* USB hung in a session that had shown its picture: ao_thread connects again once, whatever Auto-open says (libcicplay
 * restarts io-usb in that Connect). Connect or Disconnect ends the wish. */
static volatile int g_usb_again = 0;
static volatile int g_usb_agains = 0;     /* such reconnects since the CIC started */
static volatile long g_usb_again_ms = 0;
/* The Wi-Fi dongle was unplugged in a session (not Disconnect): once it is back within CPL_DONGLE_AGAIN_MS and has
 * stayed CPL_DONGLE_SETTLE_MS (it re-enumerates while it starts), ao_thread connects again, whatever Auto-open says.
 * Connect or Disconnect ends the wish. */
enum { CPL_DONGLE_AGAIN_MS = 600000, CPL_DONGLE_SETTLE_MS = 6000 };
static volatile int g_dongle_again = 0;
static volatile long g_dongle_again_ms = 0;
/* A wireless session ended by a failure (libcicplay's cicplay_last_end: the dongle's USB failed while plugged in, the
 * open or start failed, the 30 s end without AirPlay, other): the always-plugged dongle never gives the unplug that
 * g_ao_need_unplug waits for, so ao_thread connects once more after the cooldown, only while Auto-open is on. That start
 * counts in g_ao_fails like any automatic one, so a failure that comes back each time pauses Auto-open after
 * CPL_AUTO_MAX_FAILS. Disconnect and Clamp R are no failure: after them the next Clamp R on connects (CPL_CLAMP_DRIVE /
 * CPL_CLAMP_AGAIN). Connect or Disconnect ends the wish; given up after CPL_WL_AGAIN_GIVE_UP_MS. */
enum { CPL_WL_AGAIN_GIVE_UP_MS = 60000 };
static volatile int g_wl_again = 0;
static volatile long g_wl_again_ms = 0;
/* How the last automatic start ended, for the owner's manual sync pause (mme_pass): MME_AO_* */
enum { MME_AO_NONE, MME_AO_SHOWN, MME_AO_NO_PICTURE, MME_AO_NOT_MADE };
static volatile int g_mme_ao_end = MME_AO_NONE;
/* HmiMain outlived the automatic start: its marker goes, though the session runs on. What counts is the time since the
 * first picture, on screen or not: a page of the CIC's own may cover CarPlay at once (say, while the CIC starts), and
 * a marker kept for the rest of the drive would read as a crash at the next CIC start. Without a picture (the phone does
 * not answer) CPL_AUTO_ALIVE_MS after the start. Each pass of cp_poll_thread; pic_ms: its first pass with a picture. */
#define CPL_AUTO_ALIVE_MS 60000
static void ao_alive(long* pic_ms) {
    long now = mono_ms();
    if (g_session_shown && !*pic_ms) *pic_ms = now ? now : 1;
    if (!g_ao_running || !g_ao_marked) return;
    if (*pic_ms ? (unsigned long)(now - *pic_ms) <= (unsigned long)CPL_AUTO_OK_MS
                : (unsigned long)(now - g_ao_trigger_ms) <= (unsigned long)CPL_AUTO_ALIVE_MS) return;
    g_ao_marked = 0;
    unlink(CPL_AUTO_MARK); unlink(CPL_AUTO_RETRY);
    clog(*pic_ms ? "auto-open: marker removed, the picture came" : "auto-open: marker removed, no picture yet");
}
/* The session ao_trigger started: whoever gets the 1 has it, do_connect to go on with it or ao_cancel to end it. */
static int ao_ahead_claim() {
    pthread_mutex_lock(g_auto_mtx); int v = g_ao_ahead; g_ao_ahead = 0; pthread_mutex_unlock(g_auto_mtx);
    return v;
}
/* The automatic Connect waits for the HMI thread and the session started ahead of it runs: worth waiting for. libcicplay's
 * g_cp_busy only reads a flag. */
static int ao_waits() { return g_ao_running && !g_cp_polling && g_ao_ahead && !g_bye && g_cp_busy && g_cp_busy(); }
/* The automatic start did not happen (refused before a session began): not a failure. A session started ahead of it is
 * ended; the phone it let go comes back as a new one, so as after any session the next start waits for an unplug. */
static void ao_cancel(const char* why) {
    if (!g_ao_running) return;
    unlink(CPL_AUTO_MARK);
    if (ao_ahead_claim()) {
        if (g_cp_input) g_cp_input(CICPLAY_IN_BYEBYE, 0, 0);
        g_prep_stop = 1;
        g_ao_last_end = mono_ms(); g_ao_need_unplug = 1;
        clog("auto-open: the session started ahead of Connect is ended");
    }
    g_ao_running = 0;
    g_mme_ao_end = MME_AO_NOT_MADE;
    clog(why);
}
/* cut: the session was ended on purpose before a picture (Disconnect, or Clamp R off): not a failure of the start, the
 * count stays as it was. */
static void ao_done(int shown, int cut) {
    if (!g_ao_running) return;
    unlink(CPL_AUTO_MARK); unlink(CPL_AUTO_RETRY); g_ao_running = 0;   /* not cut short: the count starts anew */
    g_mme_ao_end = shown ? MME_AO_SHOWN : MME_AO_NO_PICTURE;
    if (!shown && cut) { clog_val("[cpl.auto.cut] auto start ended by Disconnect or Clamp R before a picture: not counted; in a row", g_ao_fails); return; }
    g_ao_fails = shown ? 0 : g_ao_fails + 1;
    clog_val(shown ? "auto start ok" : "auto start without picture, in a row", g_ao_fails);
}

/* ---- the patched DSP image (dspload): linked, released ---- */
/* Patched DSP image linked once per boot (RAM link; a CIC reboot restores stock).
 * CarPlay's own dspload and image in /mnt/hbdebug/cpl: "linked" only checks, "on" links and reboots
 * the DSP, so "on" is never run while a cicaalive that is not ours drives the DSP. */
/* A wait status has the exit code above its low 8 bits; dspload "on" exits 2 or 3 when the DSP's reboot fails. */
enum { WAIT_EXIT_SHIFT = 8, DSPLOAD_REBOOT_FAIL_A = 2, DSPLOAD_REBOOT_FAIL_B = 3 };
static int g_dsp_stale = 0;        /* the link is there but the DSP needs a reboot: the reboot failed (it runs BMW's image,
                                    * whatever "linked" says), or cicaalive left it stuck (live_exit_seen) */
static void live_exit_seen(int st) {
    if (st != (CPL_LIVE_EXIT_DSP_STUCK << WAIT_EXIT_SHIFT)) return;   /* exited with it (a wait status, as dspload's below) */
    g_dsp_stale = 1;
    clog("cpl.dsp.stuck: cicaalive left the DSP stuck (cicaalive.log has why): the next session reboots it");
}
static int g_dspload_pid = 0;      /* a dspload that had not ended in 20 s: waited for, never a second one beside it */
/* dspload on / off, up to 20 s: its wait status, -1 not started or not ended. */
enum { DSPLOAD_WAIT_MS = 20000, DSPLOAD_POLL_NS = 250000000 };
static int dspload_wait() {
    int st = -1;
    for (int i = 0; i < DSPLOAD_WAIT_MS / (DSPLOAD_POLL_NS / 1000000); ++i) {
        int r = waitpid(g_dspload_pid, &st, WNOHANG);
        if (r == g_dspload_pid || r < 0) { g_dspload_pid = 0; return r < 0 ? -1 : st; }
        struct timespec t = {0, DSPLOAD_POLL_NS}; nanosleep(&t, 0);
    }
    return -1;
}
static int dspload_run(const char* mode) {
    int pid = spawnl(P_NOWAIT, CPL_DSPLOAD, CPL_DSPLOAD, mode, CPL_DSP_IMG, (char*)0);
    if (pid <= 0) { clog("DSP patch: spawn failed"); return -1; }
    g_dspload_pid = pid;
    return dspload_wait();
}
/* dspload linked / release, which end at once: up to 40 x 50 ms (2 s). Its wait status, -1 not started or not ended
 * (a waitpid that fails is polled again until the 40 are done). Not kept in g_dspload_pid: one that has not ended
 * is not waited for again. */
enum { DSPLOAD_QUICK_POLLS = 40, DSPLOAD_QUICK_POLL_NS = 50000000 };
static int dspload_quick(const char* mode) {
    int pid = spawnl(P_NOWAIT, CPL_DSPLOAD, CPL_DSPLOAD, mode, CPL_DSP_IMG, (char*)0);
    int st = -1;
    if (pid > 0) { for (int i = 0; i < DSPLOAD_QUICK_POLLS && waitpid(pid, &st, WNOHANG) != pid; ++i) { struct timespec t = {0, DSPLOAD_QUICK_POLL_NS}; nanosleep(&t, 0); } }
    return st;
}
static int dsp_patch_ensure() {
    if (!file_exists(CPL_DSPLOAD)) { clog("dspload missing (run the installer)"); return 0; }
    if (g_dspload_pid) {
        clog("DSP patch: the dspload started before is waited for");
        int st = dspload_wait();
        if (g_dspload_pid) { clog("DSP patch: it still runs, none is started beside it"); return 0; }
        g_dsp_stale = st != 0;
    }
    int st = dspload_quick("linked");
    if (st == 0 && !g_dsp_stale) { clog("DSP patch already linked"); return 1; }
    if (!file_exists(CPL_DSP_IMG)) { clog("DSP image missing (run the installer)"); return 0; }
    int other = foreign_live();
    if (other) { clog_val("DSP patch not linked: a cicaalive that is not ours runs, pid", other); return 0; }
    if (g_dsp_stale) {   /* "on" does nothing while the link is there: taken away first, so that it links and reboots again */
        st = dspload_run("off"); clog_val("DSP patch: linked but the DSP was not rebooted, link taken away; status", st);
        if (g_dspload_pid) return 0;
    }
    st = dspload_run("on");
    /* dspload links, then reboots the DSP: 2 and 3 are the reboot's failures */
    g_dsp_stale = st == (DSPLOAD_REBOOT_FAIL_A << WAIT_EXIT_SHIFT) || st == (DSPLOAD_REBOOT_FAIL_B << WAIT_EXIT_SHIFT);
    clog_val("DSP patch status", st);
    return st == 0;
}
/* At the end of a session, only when Android Auto is installed too (CPL_AA_DSP_IMG): our link over the DSP image is
 * removed ("release", no DSP reboot). AAPlugin's dspload "on" links only over the stock image: with ours in the way
 * it fails and Android Auto's picture would need a CIC reboot. The DSP keeps running our image until its next
 * reboot; the next CarPlay session links it again and reboots the DSP (dsp_patch_ensure), as the first one of a boot
 * does. A link to another image is left alone (dspload checks that it is ours). */
static void dsp_release() {
    if (!file_exists(CPL_AA_DSP_IMG) || !file_exists(CPL_DSPLOAD)) return;
    int st = dspload_quick("release");
    clog_val("Android Auto installed: DSP link given back, status", st);
}
/* ---- AuxIn's input (auxsrc dec2), apnnav.on, decoder 3 ---- */
/* Once per session: AuxIn's input is named DEC2 (decoder 3) by the helper auxsrc in its own process, and the DRA300's
 * decoder 3 is probed (libcicplay opens it once and closes it again). Not undone at the end of a session: nothing else is
 * thought to use 0x80, and each change is one more write into a running BMW process. A CIC restart undoes it (or
 * "auxsrc aux1" by hand). There is no other media sound path: a failed probe or a decoder 3 that fails later puts a
 * note on the page and logs a stable code while the picture goes on; a failed auxsrc refuses the display start
 * (preflight), since AuxIn would play the analog socket.
 * auxsrc is started at Connect (aux_start, the poll thread's first step; an automatic start's already by ao_trigger) and
 * not waited for: it runs alongside the
 * phone's handshake while the poll thread checks each second (aux_poll), and only the display start (which requests
 * 0x80) waits for its result. One at a time across sessions: a session that ends before it finishes leaves it to the
 * next. Its priority is its own (9r, auxsrc.c). */
static int g_aux_pid = 0;                        /* auxsrc dec2 running; 0 none */
enum { AUXSRC_LATE_MS = 60000 };
static long g_aux_ms = 0;                        /* mono_ms() when it was started */
static int g_aux_late = 0;                       /* it ran over 60 s: said once, this session failed */
static int g_aux_ahead = 0;                      /* started by ao_trigger, ahead of the session: a failure is tried again once */
static void aux_start();
static void aux_failed(const char* why) {
    g_aux = AUX_FAILED;
    clog(why);
    clog("[cpl.audio.auxsrc_failed] auxsrc dec2 failed (auxsrc.log): no display start in this session");
}
static void aux_poll() {
    if (!g_aux_pid) return;
    int st = -1;
    long ms = mono_ms() - g_aux_ms;
    int r = waitpid(g_aux_pid, &st, WNOHANG);
    if (r == g_aux_pid) {
        g_aux_pid = 0;
        clog_val("auxsrc dec2: status", st);
        clog_val("auxsrc dec2: ms since its start", (int)ms);
        if (st != 0 && g_aux_ahead) {   /* it looked seconds earlier than a session does: AuxIn's name may not have been there yet */
            g_aux_ahead = 0; clog("auxsrc dec2: the one started ahead of Connect failed, run again"); aux_start(); return;
        }
        g_aux_ahead = 0;
        if (st == 0) g_aux = AUX_DEC2; else aux_failed("auxsrc dec2: exit code in auxsrc.log's result line");
    } else if (r < 0) {
        g_aux_pid = 0; aux_failed("auxsrc dec2: waitpid failed");
    } else if (ms > AUXSRC_LATE_MS && !g_aux_late) {
        g_aux_late = 1; aux_failed("auxsrc: did not end in 60 s (still waited for, never started twice)");
    }
}
static void aux_start() {
    clog("0x80: AuxIn's input AUX1 -> DEC2 (the DRA300's decoder 3): auxsrc starts, the display start waits for it");
    if (g_aux_pid) {
        clog_val("auxsrc dec2: the one started before still runs, pid", g_aux_pid);
        if (g_aux_late) aux_failed("auxsrc: the one started before did not end in 60 s");
        return;
    }
    if (!file_exists(CPL_AUXSRC)) { aux_failed("auxsrc: not on the CIC"); return; }
    int pid = spawnl(P_NOWAIT, CPL_AUXSRC, CPL_AUXSRC, "dec2", (char*)0);
    if (pid <= 0) { aux_failed("auxsrc: spawn failed"); return; }
    g_aux_pid = pid; g_aux_ms = mono_ms(); g_aux_late = 0;
}
/* Experimental opt-in switch (apnnav.on): patch Alpine navigation (apnnav) in RAM for this boot so CarPlay
 * navigation prompts on 0x58 are accepted on Asian CICs. Started alongside aux_start() on the poll thread (never
 * ahead of Connect) and polled asynchronously: a failure, delay or timeout never blocks 0x80, display start, g_aux
 * or voice. Once it succeeds in this boot (g_apnnav_done) it is not spawned again; on a non-zero exit a later
 * session may try once more (never in a loop within one session). */
static int g_apnnav_pid = 0;                     /* auxsrc apnnav running; 0 none */
enum { APNNAV_LATE_MS = 15000 };
static long g_apnnav_ms = 0;                     /* mono_ms() when it was started */
static int g_apnnav_late = 0;                    /* it ran over 15 s: logged once */
static int g_apnnav_done = 0;                    /* succeeded once in this boot */
static void apnnav_poll() {
    if (!g_apnnav_pid) return;
    int st = -1;
    long ms = mono_ms() - g_apnnav_ms;
    int r = waitpid(g_apnnav_pid, &st, WNOHANG);
    if (r == g_apnnav_pid) {
        g_apnnav_pid = 0;
        clog_val("apnnav.on: auxsrc apnnav status", st);
        clog_val("apnnav.on: auxsrc apnnav ms", (int)ms);
        if (st == 0) {
            g_apnnav_done = 1;
            clog("[cpl.audio.apnnav_ok] apnnav.on: apnnav patched for 0x58 prompts");
        } else {
            clog("[cpl.audio.apnnav_failed] apnnav.on: auxsrc apnnav failed (auxsrc.log): prompts stay as the CIC handles them");
        }
    } else if (r < 0) {
        g_apnnav_pid = 0;
        clog("[cpl.audio.apnnav_failed] apnnav.on: waitpid failed");
    } else if (ms > APNNAV_LATE_MS && !g_apnnav_late) {
        g_apnnav_late = 1;
        clog("[cpl.audio.apnnav_failed] apnnav.on: auxsrc apnnav did not end in 15 s (still waited for, never started twice)");
    }
}
static void apnnav_start() {
    if (!file_exists(CPL_APNNAV_ON)) return;
    if (g_apnnav_done) return;
    if (g_apnnav_pid) {
        clog_val("apnnav.on: the one started before still runs, pid", g_apnnav_pid);
        return;
    }
    if (!file_exists(CPL_AUXSRC)) {
        clog("[cpl.audio.apnnav_failed] apnnav.on: auxsrc not on the CIC");
        return;
    }
    int pid = spawnl(P_NOWAIT, CPL_AUXSRC, CPL_AUXSRC, "apnnav", (char*)0);
    if (pid <= 0) {
        clog_val("[cpl.audio.apnnav_failed] apnnav.on: auxsrc apnnav spawn failed, pid", pid);
        return;
    }
    g_apnnav_pid = pid; g_apnnav_ms = mono_ms(); g_apnnav_late = 0;
    clog_val("apnnav.on: auxsrc apnnav spawned, pid", pid);
}
static int g_dra_probed = 0;                     /* this session's probe was run */
static void dra_probe() {
    g_dra_probed = 1;
    int rc = g_cp_dra_probe ? g_cp_dra_probe() : -1;
    clog_val("DRA300: decoder 3 probe (0 = opened and started)", rc);
    if (rc == 0) return;
    g_dra_fail = DRA_PROBE_FAILED; g_dra_note = CPL_MSG_NOTE_DECODER_NO_START;
    clog("[cpl.audio.dra300_probe_failed] decoder 3 did not open or start (cicplay.log has why): no CarPlay sound, no "
         "other path; the picture goes on, libcicplay tries decoder 3 again with the media");
}
/* Each second: what libcicplay says of decoder 3. Failed -> the note and one log line; working again -> the note goes. */
static void dra_watch() {
    if (!g_cp_audio_state) return;
    int st = g_cp_audio_state();
    if (st == CPL_AUDIO_DRA300_FAILED && !g_dra_fail) {
        g_dra_fail = DRA_FAILED; g_dra_note = CPL_MSG_NOTE_DECODER_FAILED;
        clog("[cpl.audio.dra300_failed] decoder 3 failed 3 times in a row (cicplay.log has why): no CarPlay sound, no other "
             "path; the picture goes on, libcicplay tries again with the next media (at most every 30 s)");
    } else if (st == CPL_AUDIO_DRA300 && g_dra_fail) {
        g_dra_fail = 0; g_dra_note = "";
        clog("[cpl.audio.dra300_back] decoder 3 works again: CarPlay sound back");
    }
}
/* ---- the DSP link and the decoder 3 probe ahead of the automatic Connect ----
 * They need nothing of HmiMain and took 3 to 8 s after Connect, which itself can come long after the phone. So the session
 * started ahead (ao_ahead) has them on a thread of their own. One at a time: the session's poll thread waits for a run that
 * is still going (prep_take) and takes over what worked; what failed, or was left out, it does once more itself, as it did
 * without this. A cancelled start (ao_cancel, Disconnect) lets the step that runs end (dspload is never killed half-way) and
 * leaves out the next; its results are not used. */
enum { PREP_NONE, PREP_RUN, PREP_DONE };
enum { PREP_DSP = 1, PREP_DRA = 2 };
static volatile int g_prep = PREP_NONE;
static volatile int g_prep_own = 0;              /* do_connect took over the session it was run for */
static volatile int g_prep_ok = 0;               /* PREP_DSP | PREP_DRA: what worked */
static void* prep_thread(void*) {
    int ok = 0;
    if (dsp_patch_ensure()) ok |= PREP_DSP;
    if (!g_prep_stop && !g_bye) {
        int rc = g_cp_dra_probe ? g_cp_dra_probe() : -1;
        clog_val("DRA300: decoder 3 probe ahead of Connect (0 = opened and started)", rc);
        if (rc == 0) ok |= PREP_DRA;
    }
    g_prep_ok = ok; g_prep = PREP_DONE;
    return 0;
}
static void prep_start() {
    g_prep_stop = 0;
    if (g_prep == PREP_RUN) return;              /* a cancelled start's: it serves this one */
    g_prep_ok = 0; g_prep = PREP_RUN;
    if (spawn(&prep_thread) != 0) { g_prep = PREP_NONE; clog("DSP link ahead of Connect: no thread, done at Connect"); }
}
/* Poll thread, before it does either step: PREP_DSP | PREP_DRA already done for this session. */
static int prep_take() {
    if (g_prep == PREP_RUN) {
        clog("DSP link and decoder probe: the run ahead of Connect is waited for");
        while (g_prep == PREP_RUN) { struct timespec t = {0, 100000000}; nanosleep(&t, 0); }
    }
    int ok = g_prep == PREP_DONE && g_prep_own ? g_prep_ok : 0;
    if (g_prep == PREP_DONE && g_prep_own && ok != (PREP_DSP | PREP_DRA)) clog_val("run ahead of Connect not complete (1 DSP link, 2 decoder 3), the rest is done now", ok);
    g_prep = PREP_NONE; g_prep_own = 0;
    return ok;
}
static void aux_ensure() {
    if (!g_dra_probed) dra_probe();
    aux_poll();
    apnnav_poll();
    dra_watch();
}
/* ---- the status line, the poll thread and Connect ---- */
/* The notes are appended while there is room for 64 more characters: a longer note would overrun the line. */
enum { CPL_NOTE_MAX = 64 };
typedef char cpl_notes_fit_in_64[(sizeof(CPL_MSG_NOTE_NO_CAMERA_GUARD) <= CPL_NOTE_MAX && sizeof(CPL_MSG_NOTE_MIC_REFUSED) <= CPL_NOTE_MAX &&
                                  sizeof(CPL_MSG_NOTE_SOUND_LOST) <= CPL_NOTE_MAX && sizeof(CPL_MSG_NOTE_DECODER_NO_START) <= CPL_NOTE_MAX &&
                                  sizeof(CPL_MSG_NOTE_DECODER_FAILED) <= CPL_NOTE_MAX) ? 1 : -1];
static void status_show(void* app, const char* cp) {
    char line[480], v[160];   /* cp (< 160) + " | " + v (< 160) + " | " + two notes (< 64 each) */
    pthread_mutex_lock(g_auto_mtx); copy_str(v, g_auto_text, sizeof v); pthread_mutex_unlock(g_auto_mtx);
    unsigned n = put_str(line, 0, cp ? cp : "");
    if (v[0] && !str_eq(v, CPL_MSG_PLAYER_STARTED)) { n = put_str(line, n, " | "); n = put_str(line, n, v); }
    const char* note = g_voice_note;
    if (note[0] && n + 3 + CPL_NOTE_MAX < sizeof line) { n = put_str(line, n, " | "); n = put_str(line, n, note); }
    note = g_cam_note;
    if (note[0] && n + 3 + CPL_NOTE_MAX < sizeof line) { n = put_str(line, n, " | "); n = put_str(line, n, note); }
    note = g_dra_note;
    if (note[0] && n + 3 + CPL_NOTE_MAX < sizeof line) { n = put_str(line, n, " | "); n = put_str(line, n, note); }
    line[n] = 0;
    ui(app, MODEL_STATUS, line);
}
/* HMI thread: the close ended (or gave up) after the session did. */
static void close_shown(void* app) {
    char cp[160]; if (app && g_cp_result) status_show(app, snap(g_cp_result(), cp, sizeof cp));
}
static void keys_install();
static void keys_restore();
/* The poll thread's second. While the display start waits only for the phone's video or for auxsrc, it ends as soon as both
 * are there. */
enum { POLL_STEPS = 10, POLL_STEP_NS = 100000000 };   /* the poll thread's second, in steps */
static void poll_wait(int starting) {
    if (!starting) { sleep(1); return; }
    for (int i = 0; i < POLL_STEPS; ++i) {
        struct timespec t = {0, POLL_STEP_NS}; nanosleep(&t, 0);
        if (!g_cp_busy()) return;
        if (!g_cp_video()) continue;
        aux_poll();
        if (g_aux) return;
    }
}
static void* cp_poll_thread(void*) {
    void* app = g_app;
    char st[96];
    int live_req = 0, dsp_ok = 0, hidden_req = 0, aux_wait_said = 0, prep_posted = 0;
    long pic_ms = 0;
    clog("=== CarPlay session ===");
    g_aux = 0;
    aux_start();                                 /* first: it runs while the DSP link, the probe and the phone do */
    apnnav_start();
    int ahead = prep_take();
    dsp_ok = (ahead & PREP_DSP) || dsp_patch_ensure();
    if (!dsp_ok) ui(app, MODEL_STATUS, CPL_MSG_DSP_LINK_FAILED);
    g_disp_closed = 0;
    g_dra_probed = (ahead & PREP_DRA) != 0; g_dra_fail = 0; g_dra_note = "";
    aux_ensure();
    while (app && g_app) {
        /* Once a session, while the phone's handshake still runs and auxsrc has set 0x80's input: the display start's
           steps that need nothing of the phone go ahead on the HMI thread (display_prep). */
        if (g_live_user && !live_req && !prep_posted && g_aux > 0 && !g_cp_video()) {
            prep_posted = 1;
            if (!hmi_post(JOB_PREP)) clog("display prep: not posted (HMI executor not usable): the display start does it all");
        }
        poll_wait(g_live_user && !live_req && !(g_cp_video() && g_aux));
        pair_poll();
        aux_ensure();
        status_show(app, snap(g_cp_status(), st, sizeof st));
        int want = g_live_user;
        /* The player ended by itself while the user was away (another source picked,
           the sink taken, an error): nothing is requested any more. */
        if (g_disp_closed) {
            g_disp_closed = 0;
            if (live_req && (!want || hidden_req)) { live_req = 0; hidden_req = 0; clog("display closed while away -> idle"); }
        }
        /* The display start requests 0x80, whose input auxsrc sets: the one step that waits for its result. */
        if (want && !live_req && g_cp_video() && !g_aux) {
            if (!aux_wait_said) { aux_wait_said = 1; clog("CarPlay video ready: the display start waits for auxsrc"); }
        } else if (want && !live_req && g_cp_video()) {
            if (!dsp_ok) dsp_ok = dsp_patch_ensure();
            live_req = 1; hidden_req = 0; clog("CarPlay video -> start display");
            auto_request(AUTO_CMD_START);
        } else if (want && live_req && hidden_req) {
            hidden_req = 0; clog("user back -> show the hidden picture"); auto_request(AUTO_CMD_BACK);
        } else if (!want && live_req && !hidden_req) {
            /* Background audio: hide the picture and keep the sound if the CIC gave us an
               audio source (auto_tick decides again on the HMI thread and stops if not). */
            /* Left for another source (RADIO): its audio goes too, so the whole display stops. */
            if (src_away()) { live_req = 0; clog("user left CarPlay for another audio source -> stop display"); auto_request(AUTO_CMD_STOP); }
            else if (bg_audio_ok()) { hidden_req = 1; clog("user left CarPlay -> hide picture, keep audio"); auto_request(AUTO_CMD_LEAVE); }
            else { live_req = 0; clog("user left CarPlay -> stop display"); auto_request(AUTO_CMD_STOP); }
        }
        ao_alive(&pic_ms);
        if (g_ao_running && g_live_disp && g_session_shown && (unsigned long)(mono_ms() - g_live_disp_ms) > (unsigned long)CPL_AUTO_OK_MS) ao_done(1, 0);
        /* Voice with the picture hidden: the executor worker is idle then, wake it
           (it keeps ticking while voice_needs_tick()). */
        /* The same for the cluster's arrows: the phone's guidance can begin while nothing ticks. */
        /* And for what else goes to the cluster: the route's numbers, a call, a list with its time running. */
        if (((voice_lib() && g_cp_voice_wanted()) || (prompt_lib() && g_cp_prompt_wanted()) || hud_needs_tick() || obc_needs_tick() || klist_needs_tick()) && !auto_busy_control()) hmi_post(JOB_VOICE);
        if (!g_cp_busy()) break;
    }
    /* also with no request of ours open: Connect asks for the display too (do_connect) */
    if (live_req || close_left()) { clog("CarPlay ended -> stop display"); auto_request(AUTO_CMD_STOP); }
    /* 0x31 still held (voice with the picture hidden): the worker releases it once it
       sees the session gone; wake it in case it is idle. */
    if ((g_v.st != V_IDLE || g_p.st != P_IDLE) && !auto_busy_control()) hmi_post(JOB_VOICE);
    keys_restore();
    dsp_release();
    ao_done(g_session_shown, g_bye);
    char rs[160]; snap(g_cp_result(), rs, sizeof rs);
    status_show(app, rs[0] ? rs : snap(g_cp_status(), st, sizeof st));
    g_ao_last_end = mono_ms();
    g_ao_need_unplug = 1;
    if (g_cp_usb_hung && g_cp_usb_hung()) {
        clog_val("USB hung in this session; reconnects so far", g_usb_agains);
        if (g_session_shown && !g_bye && g_usb_agains < CPL_USB_AGAIN_MAX) { g_usb_again_ms = g_ao_last_end; g_usb_again = 1; }
    }
    if (g_cp_dongle_lost && g_cp_dongle_lost() && !g_bye) {
        g_dongle_again_ms = g_ao_last_end; g_dongle_again = 1;
        clog("Wi-Fi dongle unplugged: CarPlay connects again when it is back (10 min)");
    }
    int end = g_cp_last_end ? g_cp_last_end() : CICPLAY_END_NONE;
    int why = end & CICPLAY_END_WHY_MASK;
    clog_val("[cpl.session.end] how it ended (CICPLAY_END_*, +256 wireless)", end);
    if ((end & CICPLAY_END_WIRELESS) && !g_bye &&
        (why == CICPLAY_END_DONGLE_FAILED || why == CICPLAY_END_OPEN_FAILED || why == CICPLAY_END_NO_AIRPLAY ||
         why == CICPLAY_END_OTHER)) {
        g_wl_again_ms = g_ao_last_end; g_wl_again = 1;
        clog("[cpl.wl.again] wireless session failed: Auto-open connects once more after the cooldown");
    }
    g_cp_polling = 0;
    return 0;
}
/* Connect, on the HMI thread: from the button, or from auto-open through the
 * executor. Returns 1 if a session was started. */
static int do_connect(void* app, int automatic) {
    if (!app) return 0;
    if (!g_iba_marshal_ok && pthread_self() == g_hmi_tid) iba_capture_pu();
    if (g_iba_no_profile) {
        ui(app, MODEL_STATUS, CPL_MSG_UNSUPPORTED_VERSION);
        clog("Connect refused: no HmiMain profile for this CIC build");
        if (automatic) ao_cancel("auto-open: no HmiMain profile");
        return 0;
    }
    if (automatic && !g_ao_running) return 0;   /* given up meanwhile (ao_cancel) */
    if (automatic && g_bye) { ao_cancel("auto-open: Disconnect pressed before Connect ran"); return 0; }
    location_activate(app);
    if (g_cp_polling) {             /* running in the background -> bring it back */
        if (automatic) { ao_cancel("auto-open: session already running"); return 0; }
        src_away_clear();
        g_live_user = 1; g_focus_left = 0;
        screen_visible_sync();
        /* No picture of the phone (it left, or never came: "Waiting for iPhone"): Connect calls it now, past a
           CarPlay end on the phone too. libcicplay does nothing with it unless the session is wireless and the phone
           is not in AirPlay. */
        if (g_cp_video && !g_cp_video()) recall_send(CPL_RECALL_NOW, "Connect in a session without the phone's picture");
        /* A display whose close had ended without success: only the close can be tried again. */
        if (g_auto_player.phase == AUTO_BLOCKED && close_retry(app)) return 0;
        /* As AAPlugin: also ask for the display here, in case the poll thread's request
           was dropped while the previous close was still running. */
        if (!g_live_disp && g_aux && g_cp_video && g_cp_video()) auto_request(AUTO_CMD_START);   /* not before auxsrc's result */
        /* Left less than a second ago: the poll thread has not seen it, so nothing hides the picture or shows it again. */
        else if (g_live_disp && !g_cam) { clog("back before the picture was hidden -> open the page"); cam_event(app, EVENT_OPEN_CP); }
        return 0;
    }
    if (close_retry(app)) {
        if (automatic) ao_cancel("auto-open: previous video still closing");
        return 0;
    }
    /* Connect pressed while the automatic one waits for this thread: it goes on with the session ao_trigger started, unless
       Disconnect or its own end came first. */
    int ahead = g_ao_ahead && !g_bye && g_cp_busy && g_cp_busy();
    if (auto_busy_control() && !automatic && !ahead) {
        /* (an automatic Connect runs inside the worker's own tick, so the worker is busy then) */
        ui(app, MODEL_STATUS, CPL_MSG_CLOSING_WAIT);
        return 0;
    }
    ahead = ao_ahead_claim() && ahead;
    g_usb_again = 0; g_dongle_again = 0; g_wl_again = 0; g_bye = 0;
    clamp_user();
    if (!load_lib(app)) { if (automatic) ao_cancel("auto-open: libcicplay not loaded"); return 0; }
    if (g_logs) mkdir(CPL_LOGDIR, 0755);
    clog_val("connect: native route exports found", rgb_lib());
    int rc = ahead ? 0 : g_cp_start();
    if (ahead) clog("connect: takes over the session started ahead of Connect");
    if (rc != 0) {
        ui(app, MODEL_STATUS, rc == 1 ? CPL_MSG_ALREADY_RUNNING : CPL_MSG_START_ERROR);
        if (automatic) ao_cancel("auto-open: cicplay_start refused");
        return 0;
    }
    keys_install();
    g_tilt_key = 0;   /* a new receiver: nothing is held there */
    tui_keys_release("new connect");
    src_away_clear();
    g_screen_vis = -1;
    g_live_user = 1; g_focus_left = 0; g_session_shown = 0;
    screen_visible_sync();
    g_prep_own = ahead;
    g_cp_polling = 1;
    if (spawn(&cp_poll_thread) != 0) {
        g_cp_polling = 0; ui(app, MODEL_STATUS, CPL_MSG_THREAD_ERROR);
        if (ahead && g_cp_input) g_cp_input(CICPLAY_IN_BYEBYE, 0, 0);
        if (automatic) ao_cancel("auto-open: no poll thread");
        return 0;
    }
    ui(app, MODEL_STATUS, automatic ? CPL_MSG_CONNECT_AUTO : CPL_MSG_CONNECT_USB);
    clog(automatic ? "auto-open: Connect" : "Connect pressed");
    return 1;
}
static volatile int g_ao_off = 0;          /* autostart.off exists (read at arm, kept by the settings page) */
static volatile int g_ao_crash = 0;        /* autostart.run was found at arm */
static volatile int g_ao_lib_failed = 0;   /* libcicplay or (io-usb up) its USB watch did not come up */
static volatile int g_ao_usb_tries = 0;    /* failed USB watches in a row while io-usb is up */

/* ---- location: the CGPS_RawData and CPos_Position caches, onLocation (hmi_on_location) ---- */
/* Passive CPxyNavigation::CGPS_RawData & CPos_Position caches (updated in
 * gps_hook / pos_hook, read in onLocation). CPos_Position carries the CIC's
 * dead-reckoned (gyro + wheel-speed) position, heading (0..255 CCW from North),
 * and speed (0.01 m/s); CGPS_RawData carries raw satellite fix, HDOP, altitude,
 * and GPS UTC. */
static unsigned long g_gps_mtx[16];
static volatile int g_gps_mtx_ready = 0;
struct GpsRaw {
    int valid;
    long at_ms;
    unsigned int fix;
    unsigned char hdop;
    short spd;
    unsigned char hdg;
    short alt10;
    unsigned short yr;
    unsigned char mo, dy, hr, mn, sc;
};
struct PosRaw {
    int valid;
    int captured;        /* rel..spd hold a valid capture (kept when valid drops) */
    int hold_logged;     /* the current dropout's "holding" line has been logged */
    long at_ms;          /* time of the last valid capture */
    unsigned short rel;
    int lon, lat;
    unsigned char hdg;   /* 0..255 CCW from North (0=N, 64=W, 128=S, 192=E) */
    short spd;           /* 0.01 m/s (cm/s); negative when reversing */
};
static GpsRaw g_gps_raw;
static PosRaw g_pos_raw;
static unsigned int g_gps_last_fix = ~0u;
static int g_pos_logged = 0;
/* Minimum raw satellite speed (1.5 m/s = 5.4 km/h) before raw GPS course is
 * trusted when CPos_Position is unavailable. */
static const short kGpsRawMinCourseSpd = 150;
/* HmiMain marks CPos_Position invalid for up to ~2 s every few minutes while
 * parked (m_bValid == 0, then valid again with the same heading). Over such a
 * dropout the last capture's heading is kept, for this long after it, when the
 * car was stopped (|speed| < kGpsRawMinCourseSpd) and the raw fix gives no
 * course: without it the phone gets an empty course for the dropout. */
static const long kPosHoldMs = 10000;
/* Last location forwarded to libcicplay (under g_gps_mtx): deduplicates
 * back-to-back CLocationProvider bursts (< 250 ms) and lets gps_hook() supply
 * a 1 Hz fix if onLocation() stalls or goes quiet while stopped (>= 1300 ms). */
struct LocSent {
    int valid;
    long at_ms;
    long onloc_ms;
    struct cpl_location loc;
};
static LocSent g_loc_sent;
/* Some CICs never give HmiMain a CGPS_RawData it takes (seen on B1003-500-0947B). HmiMain's vehicle.location is
 * triggered by that message alone, so onLocation() never runs there, while CPos_Position does arrive. With no
 * CGPS_RawData this long after the hooks went in, pos_hook() sends the position itself, at most every 900 ms, until the
 * first CGPS_RawData. It has no time: libcicplay adds the GPS receiver's (cicplay.c gps_tick), and repeats the position
 * while the car stands and no message comes (CPL_LOC_REPEAT). */
static const long kPosOnlyAfterMs = 15000;
static long g_gps_hooked_ms = 0;     /* when the CPos_Position hook went in */
static long g_pos_only_ms = 0;       /* the last position pos_hook() sent */
static int g_pos_only_pace = 0;      /* its pace: 2 driving, 1 slow, 0 stopped */
enum { POS_PACE_STOPPED = 0, POS_PACE_SLOW = 1, POS_PACE_DRIVING = 2 };
static int g_pos_only = 0;           /* pos_hook() has sent one in this session */
/* The Asian programs: the car's navigation (Alpine's apnnav) has no CGPS_RawData. It has its dead-reckoned position under
 * CPos_Position's function id (0x243), in the same message, but HmiMain asks for that one only when something in it
 * listens, and nothing does: pos_ask() asks. The position is in 1/9216000 degree there, and on the map: libcicplay
 * aligns it to the GPS receiver's (CPL_LOC_ALIGN) and falls back to the receiver's own without it. */
static int g_pos_asn = 0;            /* this CIC runs an Asian program (gps_install) */
static long g_pos_ask_ms = 0;        /* pos_ask()'s last try */
static int g_pos_ask_said = 0;       /* its outcome + 1, as logged */
/* Positions sent from the hooks (pos_hook's position alone, gps_hook's 1 Hz backstop): at most every kLocGapMs; the
 * backstop only when onLocation() has been quiet kOnLocQuietMs (see LocSent). */
static const long kLocGapMs = 900, kOnLocQuietMs = 1300;
static const long kLocDupMs = 250;   /* back-to-back CLocationProvider bursts (LocSent) */
static const long kPosAskMs = 30000; /* no CPos_Position for this long: asked (again); the answer is the current one */
/* 1/9216000 degree -> CIC units (2^32 = 360 degrees): 2^32 / (360 * 9216000) = 65536 / 50625. */
static int asn_to_cic(int v) { return (int)(unsigned)((long long)v * 65536 / 50625); }
static int g_gps_undecoded = 0;      /* a CGPS_RawData message HmiMain did not take has been logged */
/* CPos_Position +0x88 is 0..255 CCW from North -> NMEA true course CW 0..35999 cdeg. */
static int pos_hdg_to_cdeg(unsigned char hdg_ccw) {
    unsigned int cw = (256u - (unsigned int)hdg_ccw) & 0xffu;
    int cdeg = (int)((cw * 36000u + 128u) >> 8);
    return cdeg >= 36000 ? 0 : cdeg;
}
/* CGPS_RawData +0x8c is 0..255 CW from North -> NMEA true course CW 0..35999 cdeg. */
static int raw_hdg_to_cdeg(unsigned char hdg_cw) {
    int cdeg = (int)(((unsigned int)hdg_cw * 36000u + 128u) >> 8);
    return cdeg >= 36000 ? 0 : cdeg;
}
/* Under g_gps_mtx: whether CPos_Position is invalid right now but its last
 * capture may stand in (see kPosHoldMs). */
static int pos_held(long now) {
    short s = g_pos_raw.spd;
    return !g_pos_raw.valid && g_pos_raw.captured &&
           (unsigned long)(now - g_pos_raw.at_ms) <= (unsigned long)kPosHoldMs &&
           s > -kGpsRawMinCourseSpd && s < kGpsRawMinCourseSpd;
}
/* Under g_gps_mtx: pos_held(now); *log set on a dropout's first use. */
static int pos_hold_take(long now, int* log) {
    int h = pos_held(now);
    if (h && !g_pos_raw.hold_logged) { g_pos_raw.hold_logged = 1; *log = 1; }
    return h;
}
static void log_pos_hold(unsigned char hdg, long age_ms) {
    if (!g_logs) return;
    char t[112]; unsigned n = put_str(t, 0, "[cpl.gps.pos_hold] GPS pos invalid: holding hdg_ccw=");
    n = put_int(t, n, (int)hdg);
    n = put_str(t, n, " from "); n = put_int(t, n, (int)age_ms);
    n = put_str(t, n, " ms ago"); t[n] = 0; clog(t);
}
/* pos_ok: CPos_Position valid; pos_hold: invalid but pos_held(), pos_spd and
 * pos_hdg from its last capture. */
static void gps_fill_loc(struct cpl_location* loc, int lat, int lon,
                         int pos_ok, int pos_hold, short pos_spd, unsigned char pos_hdg,
                         int raw_ok, unsigned int fix, unsigned char hdop, short raw_spd, unsigned char raw_hdg,
                         short alt10, unsigned short yr, unsigned char mo, unsigned char dy,
                         unsigned char hr, unsigned char mn, unsigned char sc) {
    loc->lat = lat; loc->lon = lon; loc->flags = 0;
    loc->alt_m = 0; loc->speed_cm_s = 0; loc->course_cdeg = 0; loc->hdop_x10 = 0;
    loc->year = 0; loc->month = 0; loc->day = 0; loc->hour = 0; loc->minute = 0; loc->second = 0;
    int raw_fix = raw_ok && (fix == 3 || fix == 4);
    if (pos_ok) {
        loc->speed_cm_s = pos_spd > 0 ? (int)pos_spd : 0;
        loc->flags |= CPL_LOC_HAS_SPEED;
        loc->course_cdeg = pos_hdg_to_cdeg(pos_hdg);
        loc->flags |= CPL_LOC_HAS_COURSE;
    } else if (raw_fix && raw_spd >= kGpsRawMinCourseSpd) {
        /* moving: the raw course is good */
        loc->speed_cm_s = raw_spd; loc->flags |= CPL_LOC_HAS_SPEED;
        loc->course_cdeg = raw_hdg_to_cdeg(raw_hdg);
        loc->flags |= CPL_LOC_HAS_COURSE;
    } else if (pos_hold) {
        /* stopped through a CPos_Position dropout: its last heading, not none */
        loc->speed_cm_s = pos_spd > 0 ? (int)pos_spd : 0;
        loc->flags |= CPL_LOC_HAS_SPEED;
        loc->course_cdeg = pos_hdg_to_cdeg(pos_hdg);
        loc->flags |= CPL_LOC_HAS_COURSE;
    } else if (raw_fix && raw_spd >= 0) {
        /* slow on raw GPS alone: its course wanders, so none */
        loc->speed_cm_s = raw_spd; loc->flags |= CPL_LOC_HAS_SPEED;
    }
    if (!raw_fix) return;
    if (hdop >= 1) { loc->hdop_x10 = hdop; loc->flags |= CPL_LOC_HAS_HDOP; }
    if (yr >= 2000 && yr <= 2099 && mo >= 1 && mo <= 12 && dy >= 1 && dy <= 31 &&
        hr <= 23 && mn <= 59 && sc <= 59) {
        loc->year = yr; loc->month = mo; loc->day = dy;
        loc->hour = hr; loc->minute = mn; loc->second = sc;
        loc->flags |= CPL_LOC_HAS_UTC;
    }
    if (fix == 4) { loc->alt_m = (int)alt10 * 10; loc->flags |= CPL_LOC_HAS_ALT; }
}
static int loc_same(const struct cpl_location* a, const struct cpl_location* b) {
    return a->lat == b->lat && a->lon == b->lon && a->flags == b->flags &&
           a->alt_m == b->alt_m && a->speed_cm_s == b->speed_cm_s &&
           a->course_cdeg == b->course_cdeg && a->hdop_x10 == b->hdop_x10 &&
           a->year == b->year && a->month == b->month && a->day == b->day &&
           a->hour == b->hour && a->minute == b->minute && a->second == b->second;
}
static int parse_int(const char** p, int* v) {
    const char* s = *p; int neg = 0, any = 0; unsigned u = 0;
    if (*s == '-') { neg = 1; ++s; }
    while (*s >= '0' && *s <= '9') { u = u * 10 + (unsigned)(*s++ - '0'); any = 1; }
    *v = neg ? -(int)u : (int)u; *p = s; return any;
}

static void hmi_on_location(const char* text) {
    const char* p = text; int lat, lon;
    if (!text || !parse_int(&p, &lat) || *p++ != ',' || !parse_int(&p, &lon)) return;
    if (!lat && !lon) return;           /* no position yet (right after a CIC start) */
    if (g_cp_busy && g_cp_busy()) {
        if (g_cp_location) {
            struct cpl_location loc;
            int valid = 0, pos_ok = 0, pos_hold = 0, log_hold = 0; long at_ms = 0, hold_age = 0, now = mono_ms();
            unsigned int fix = 0; unsigned char hdop = 0, hdg = 0, pos_hdg = 0;
            short spd = 0, alt10 = 0, pos_spd = 0;
            unsigned short yr = 0; unsigned char mo = 0, dy = 0, hr = 0, mn = 0, sc = 0;
            if (g_gps_mtx_ready) pthread_mutex_lock(g_gps_mtx);
            valid = g_gps_raw.valid;
            if (valid) {
                at_ms = g_gps_raw.at_ms; fix = g_gps_raw.fix; hdop = g_gps_raw.hdop;
                spd = g_gps_raw.spd; hdg = g_gps_raw.hdg; alt10 = g_gps_raw.alt10;
                yr = g_gps_raw.yr; mo = g_gps_raw.mo; dy = g_gps_raw.dy;
                hr = g_gps_raw.hr; mn = g_gps_raw.mn; sc = g_gps_raw.sc;
            }
            pos_ok = g_pos_raw.valid;
            pos_hold = !pos_ok && pos_hold_take(now, &log_hold);
            if (pos_ok || pos_hold) { pos_spd = g_pos_raw.spd; pos_hdg = g_pos_raw.hdg; }
            hold_age = now - g_pos_raw.at_ms;
            int raw_ok = valid && (unsigned long)(now - at_ms) <= 5000UL;
            gps_fill_loc(&loc, lat, lon,
                         pos_ok, pos_hold, pos_spd, pos_hdg,
                         raw_ok, fix, hdop, spd, hdg, alt10, yr, mo, dy, hr, mn, sc);
            g_loc_sent.onloc_ms = now;
            int dup = g_loc_sent.valid && (unsigned long)(now - g_loc_sent.at_ms) < (unsigned long)kLocDupMs &&
                      loc_same(&g_loc_sent.loc, &loc);
            if (!dup) {
                g_loc_sent.valid = 1;
                g_loc_sent.at_ms = now;
                g_loc_sent.loc = loc;
            }
            if (g_gps_mtx_ready) pthread_mutex_unlock(g_gps_mtx);
            if (log_hold) log_pos_hold(pos_hdg, hold_age);
            if (!dup) g_cp_location(&loc);
        } else if (g_cp_input) {
            g_cp_input(CICPLAY_IN_LOCATION, lat, lon);
        }
    }
}
