/* Paths, switches and the plugin <-> libcicplay input codes, shared by
 * CPPlugin (src/plugin) and libcicplay (src/cic). Laid out like AAPlugin's
 * aap_paths.h, with its own directory so both plugins can be installed side
 * by side. Written under CPL_DIR at runtime: logs (only while CPL_LOGS_ON
 * exists), the AirPlay pairing state (CPL_STATE_DIR), the mode file of the
 * plugin's Auto-open setting (autostart.off) and the auto-open marker
 * (autostart.run, only around an automatic start). */
#ifndef CPL_PATHS_H
#define CPL_PATHS_H
/* The release (the build date, YYYY.M.D): logged at start (libcicplay,
 * CPPlugin), sent to the phone as the accessory's firmware version, written to
 * the stick's VERSION by cpl/tools/build.py (the installer's first line). Set
 * it for every stick. */
#define CPL_VERSION "2026.12.28"
#define CPL_DIR                                                                \
  "/mnt/hbdebug/cpl" /* HDD: binaries + MFi identity (installer) */
#define CPL_LOGS_ON CPL_DIR "/logs.on" /* exists = logging enabled */
#define CPL_LOGDIR CPL_DIR "/logs" /* log files (only when enabled) */
#define CPL_LIB CPL_DIR "/libcicplay.so"
#define CPL_XML CPL_DIR "/CPPlugin.xml" /* HMI menu description (HDD, loaded on deferred plugin start) */
#define CPL_MFI_DIR CPL_DIR "/mfi" /* certificate.p7b + identity.pk8 */
/* iAP2 PowerSourceUpdate: current (mA) offered to the iPhone over USB (standard
 * USB 2.0 data-port maximum). */
#define CPL_CHARGE_MA 500
#define CPL_ICONS_DIR                                                          \
  CPL_DIR "/icons" /* OEM exit icon PNGs + optional label.txt (installer) */
#define CPL_OEM_LABEL "BMW" /* default oemIconLabel without icons/label.txt */
#define CPL_STATE_DIR                                                          \
  CPL_DIR "/state"               /* AirPlay identity and paired phones         \
                                  */
#define CPL_FW_DIR CPL_DIR "/fw" /* RTL8821CU Wi-Fi + BT firmware blobs */
#define CPL_SEED                                                               \
  "/dev/shmem/cpl.seed" /* RAM: entropy chaining (the CIC has no /dev/random)  \
                         */
/* auxsrc (src/auxsrc): points 0x80 (AUX IN of the head unit) at DEC2, the
 * DRA300's decoder 3, which libcicplay feeds; its state is RAM, for this boot.
 */
#define CPL_AUXSRC CPL_DIR "/auxsrc"
#define CPL_AUXSRC_STATE "/dev/shmem/cpl.auxsrc"
#define CPL_NOSVS_ON CPL_DIR "/nosvs.on"
/* Experimental opt-in switch (off by default): patch apnnav in RAM for the
 * current boot so CarPlay navigation prompts on 0x58 are accepted on Asian
 * CICs. */
#define CPL_APNNAV_ON CPL_DIR "/apnnav.on"
/* The echo canceller's filter length in its frames of 8 ms (libsse
 * sse_AECFiltLen, 2..64). libsse's own default is 6 (~48 ms of echo), which is
 * too short for the cabin echo tail on B1107-501-1121A; 16 covers 128 ms. If
 * libsse refuses it, its own length is used. */
#define CPL_AEC_FILT 16
/* Written by libcicplay: the CIC's libsse.so with its costly functions replaced (src/cic/aec_sse_fast.h). */
#define CPL_AEC_LIB CPL_DIR "/libsse_fast.so"
/* Written by libcicplay, not the stick: where the echo was (ms after the
 * reference) early in the last call that found it, so the first call after a
 * restart starts there (voice_qnx.c echo_load). Kept with the AirPlay state,
 * which the installer never touches. */
#define CPL_ECHO_MS_TXT CPL_STATE_DIR "/echo_ms.txt"
/* Display lead passed to cicaalive ("vlead=N"): how long after its ring arrival
 * a picture is due. 150 ms covers slow P pictures (typical decode 43-49 ms,
 * peaks up to ~150 ms); later pictures are shown as soon as decoded. */
#define CPL_VLEAD_MS 150
/* DSP debug level passed to cicaalive ("dbglvl=N") after its clock phase. With
 * the DSP clock block cicaalive takes the clock from the block and
 * keeps this level while the block drives the clock; without the block it
 * raises it to at least 80 (the ref lines then keep the clock). With logs.on,
 * CPPlugin also passes dbgburst=60/2 for periodic 2 s level-80 checks. */
#define CPL_DBGLVL 10
/* cicaalive's CarPlay pacing, passed to it at each start.
 *  - CPL_VFLOW_KB: KB of video sent to the DSP and not yet decoded (or shown,
 *    if that comes first); above it pictures wait in the host ring so the DSP's
 *    1 MiB video ring never fills;
 *  - CPL_VPICS: pictures sent to the DSP and not yet decoded (the RGB block's
 *    decoded count; or shown, if that comes first); above it they wait in the
 *    host ring, and when they have waited 400 ms a key frame is asked for and
 *    everything before it dropped;
 *  - CPL_RTPRIO: priority of cicaalive's main loop and of libdspipc's threads
 *    (above HmiMain's threads at 9..12). */
#define CPL_VFLOW_KB 600
#define CPL_VPICS 4
#define CPL_RTPRIO 13

/* Auto-open (start CarPlay when an iPhone is plugged in). On unless
 * CPL_AUTO_OFF exists. CPL_AUTO_MARK exists only while an automatic start is
 * in progress (created and fsync'ed before it, removed once the picture has
 * been on for CPL_AUTO_OK_MS or the session has ended). If the plugin finds it
 * at the next CIC start, the automatic start was cut short: by a crash, or by
 * the CIC being switched off. The first one is tried again (CPL_AUTO_RETRY takes
 * the marker's place until an automatic start finishes). A second in a row, or a
 * new CPL_HMI_CORE since the marker, counts as a crash: the marker stays, and
 * auto-open stays off until Auto-open is set to On. */
#define CPL_AUTO_OFF CPL_DIR "/autostart.off"
#define CPL_TANK_TXT CPL_DIR "/tank.txt" /* the tank's size in litres, from the stick, for the status page (net/cp_carstatus.c); none or 0: learned */
#define CPL_TANK_SEEN_TXT CPL_DIR "/tank_seen.txt" /* what it has learned: the fullest the tank has been */
#define CPL_DARK_TXT CPL_DIR "/dark.txt" /* the choice made on the "Dark mode" page (dark_mode.h); none: never */
#define CPL_AUTO_MARK CPL_DIR "/autostart.run"
#define CPL_AUTO_RETRY CPL_DIR "/autostart.retry"
#define CPL_HMI_CORE "/mnt/hbdebug/core/HmiMain.core" /* its newest crash dump */
#define CPL_AUTO_DELAY_S                                                       \
  20 /* watcher armed at the earliest this long after plugin create */
#define CPL_IO_USB                                                             \
  "/dev/io-usb/io-usb" /* io-usb's name (libusbdi opens it); there = io-usb is \
                          up. At a CIC start ~42 s */
/* Early io-usb: while Auto-open is on, at plugin create the auto-open thread
 * asks the CIC's process starter to run its package CPL_STARTER_PKG, which
 * holds io-usb, at once, instead of when the CIC's own start manager asks for it
 * (once the navigation map is ready, ~33 s into a CIC start). Only a run
 * request, never a stop. When that request was sent, the thread waits
 * CPL_AUTO_EARLY_DELAY_S instead of CPL_AUTO_DELAY_S before it loads libcicplay
 * and looks for io-usb. */
#define CPL_STARTER_START                                                      \
  "/dev/starter/start" /* the process starter's request device */
#define CPL_STARTER_PKG "FOURTH_PHASE" /* the package found by this name */
#define CPL_AUTO_EARLY_DELAY_S                                                 \
  12 /* with the early request sent: about 22 s into a CIC start, after       \
        HmiMain has reported its HMI ready (17.4..18.6 s on B1009-500-1019C,  \
        20.0..21.4 s on B1107-501-1121A). libcicplay is then loaded (~2 s)    \
        while io-usb comes up (~24 s) */
#define CPL_AUTO_SETTLE_MS                                                     \
  2000 /* after io-usb came up: it reports the devices already attached (a    \
          cabled iPhone within ~1.3 s). Not waited for when the watch lists   \
          an iPhone as it arms */
#define CPL_AUTO_ARMED_MS                                                      \
  300 /* and this long after arming: the watch's own reports (within 12 ms) */
#define CPL_AUTO_USB_TRIES                                                     \
  3 /* failed USB watches while io-usb is up -> "noUSB" until the button */
#define CPL_AUTO_USB_RETRY_MS 10000
#define CPL_AUTO_OK_MS 10000
/* The automatic Connect's job has not run on the HMI thread: given up after
 * CPL_AUTO_JOB_MS, but after CPL_AUTO_JOB_MAX_MS while the session started ahead of
 * it is alive (seen: 30.3 s in the queue, with the phone connected after 12). */
#define CPL_AUTO_JOB_MS 20000
#define CPL_AUTO_JOB_MAX_MS 120000
#define CPL_AUTO_COOLDOWN_MS                                                   \
  5000 /* after a session end before the next automatic start */
#define CPL_AUTO_MAX_FAILS                                                     \
  2 /* automatic starts in a row without a picture -> paused */
#define CPL_USB_AGAIN_MAX                                                      \
  3 /* automatic Connects after a USB hang, per CIC start */
#define CPL_USB_AGAIN_GIVE_UP_MS 30000
/* Clamp R on after the session it ended: the automatic Connect is given up this long after (the old session's close
 * and the cooldown come first). */
#define CPL_CLAMP_AGAIN_GIVE_UP_MS 60000

/* The media engine's owner's manual sync, paused while CarPlay starts (auto-open
 * thread, only while Auto-open is on; once per CIC start). Both libraries are
 * in the CIC's boot image and loaded at run time. */
#define CPL_MME_LIB "libmme.so.1"
#define CPL_QDB_LIB "libqdb.so.1"
#define CPL_MME_CTRL                                                           \
  "/dev/mme/zone1" /* the control context the CIC's own player asks its syncs  \
                      on; MME makes zone1..zone3 some seconds after its        \
                      database is there */
#define CPL_MME_QDB "/dev/qdb/mme"      /* MME's database (mediastores) */
#define CPL_MME_IBA_PATH "/mnt/hbdata/IBA" /* the owner's manual store */
#define CPL_MME_API_TIMEOUT_MS                                                 \
  2000 /* every MME call returns within this (send and reply) */
#define CPL_MME_WINDOW_MS                                                      \
  180000 /* store lookup and pause only this long after the auto-open loop    \
            has armed its USB watch first (~41 s into a CIC start, ~25 s with \
            the early io-usb request) */
#define CPL_MME_NO_START_MS                                                    \
  30000 /* paused and no CarPlay start since: resumed */
#define CPL_MME_MAX_MS 90000 /* resumed at the latest this long after the pause */
#define CPL_MME_RESUME_TRIES                                                   \
  3 /* failed resumes (one per second) before giving up; a CIC restart       \
       clears a pause */

/* RAM: exists while CarPlay holds the CIC's video route (from the media audio
 * connection request (0x80) until it is released). AAPlugin does not read it.
 */
#define CPL_ROUTE_LOCK "/dev/shmem/cpl.route"

/* Voice audio connection 0x31 (CPPlugin, HMI thread). */
/* CarPlay's sound: the DRA300's decoder 3, the only path. CPPlugin probes
 * decoder 3 at Connect, sets AuxIn's input to DEC2 (auxsrc dec2) and builds
 * connection 0x80 (AUX IN); libcicplay feeds the media to decoder 3
 * (audio_dra300.c); cicaalive sends the DM642 no audio track. If decoder 3
 * fails there is no other path: the page says so and the picture goes on.
 * Decoder 3 runs in pull mode. CPL_DRA300_MS is the jitter buffer target,
 * CPL_DRA300_PACKS the packs per pull buffer (7 is what mmipc_writer sends, 16
 * fills the 32 KB buffer, audio_dra300.h pull_packs). With 16 packs and a 300 ms
 * target the DSP holds 168..336 ms, so a ~0.3 s stall of the SH4 (e.g. flash
 * reclaim) does not run it dry while keeping burst headroom. The Wi-Fi hold's
 * lead stays latencyMs - CPL_HOLD_OUT_MS so the hold covers Wi-Fi jitter. */
#define CPL_DRA300_MS 300
#define CPL_DRA300_PACKS 16
#define CPL_HOLD_OUT_MS                                                        \
  200 /* airplay_config.buffered_lead_ms: what the playout hold leaves of      \
         audioLatencyMs to the output (lead = latencyMs - this) */
/* cicplay_audio_state(): what libcicplay knows of decoder 3 (set by the probe
 * and by each open; a route start keeps it) */
#define CPL_AUDIO_OFF 0 /* nothing tried yet in this process */
#define CPL_AUDIO_DRA300                                                       \
  1 /* the probe or the last open worked (or the decoder is closed while idle) \
     */
#define CPL_AUDIO_DRA300_RETRY                                                 \
  2 /* an open failed or the session broke: being tried again */
#define CPL_AUDIO_DRA300_FAILED                                                \
  (-1) /* the probe failed, or 3 opens in a row: no CarPlay sound (no other    \
          path; libcicplay tries again with the next packet, at most every 30  \
          s) */
#define CPL_VOICE_HOLD_MS                                                      \
  1000 /* 0x31 kept this long after cicplay_voice_wanted() went 0 */
#define CPL_VOICE_PTT_MS                                                       \
  3000 /* 0x31 wanted this long from a voice-key press sent as Siri, before    \
          the phone opens the mic (typically 0.3..0.8 s after the press) */
#define CPL_VOICE_ACK_MS                                                       \
  5000 /* no answer to a 0x31 / 0x58 request by then: granted only if the      \
          connection table lists it; a release: taken as released */
#define CPL_VOICE_TRIES                                                        \
  3 /* 0x31 refused this many times in one voice episode: given up */
#define CPL_VOICE_RETRY_MS 3000
#define CPL_MEDIA_TRIES                                                        \
  3 /* the media connection 0x80 requested again after voice, at most */
#define CPL_MEDIA_RETRY_MS 2000
#define CPL_PROMPT_HOLD_MS                                                     \
  300 /* 0x58 (prompts on FABNavi) kept this long after                        \
         cicplay_prompt_wanted() went 0. The car holds the music down to its   \
         navigation volume for as long as 0x58 is up, so every ms here is      \
         heard as quiet music after the voice. cicplay_prompt_wanted() already \
         stays 1 until FABNavi has played out and for 500 ms after the last    \
         sound of an open stream; this only bridges a phone's next stream that \
         starts right after (0.3 s apart on B1009-500-1019C) */
#define CPL_PROMPT_TRIES                                                       \
  3 /* 0x58 refused this many times for one prompt: given up (it expires       \
       unheard) */
#define CPL_PROMPT_RETRY_MS 1000

/* CarPlay's DSP pieces, installed into CPL_DIR so CarPlay and Android Auto
 * remain separate plugins with their own copies (CarPlay never touches
 * /mnt/hbdebug/aap): cicaalive (DSP writer; for CarPlay it reads only the
 * CPL_LIVE_RING video ring) and dspload with the patched DM642 image (wide H.264
 * + c64avc decoder, CPL_DIR/h264blob.bin). The ring and the stop file have
 * names of their own, not Android Auto's (/cicaa_live, /dev/shmem/aap.stop):
 * AAPlugin takes a /cicaa_live with a stream config in it for its own phone's
 * picture and starts its display, and its stop file would stop our cicaalive.
 * The names are fixed in cicaalive too (src/dsp/include: aa_ring.h RING_NAME,
 * aap_paths.h AAP_STOP) and in dsp_ring.h: change them together.
 * CPL_AA_LIVE_RING is only looked at (read-only, never created): a cicaalive
 * attached there is Android Auto's, driving the DSP. */
#define CPL_LIVE CPL_DIR "/cicaalive"
#define CPL_DSPLOAD CPL_DIR "/dspload"
#define CPL_DSP_IMG CPL_DIR "/dvd_dm642_cpl.bin"
#define CPL_LIVE_STOP "/dev/shmem/cpl.live.stop"
/* cicaalive's exit status when the DSP is stuck (a stream buffer never given back, or stream 0x20 still held by an
 * earlier session): only a DSP reboot frees it, so the next session reboots the DSP (dsp_patch_ensure). The same
 * value as cicaalive's aap_paths.h AAP_EXIT_DSP_STUCK: change them together. */
#define CPL_LIVE_EXIT_DSP_STUCK 3
#define CPL_LIVE_RING "/cpl_live"
#define CPL_AA_LIVE_RING "/cicaa_live"
#define CPL_LIVE_MAGIC                                                         \
  0x4c495631u /* ring_hdr.magic, 'LIV1' (both rings) */
/* Android Auto's patched DSP image (only looked at, never opened or written): when it is there, AAPlugin is
 * installed, and a CarPlay session gives the DSP link back when it ends (dspload release), since AAPlugin's dspload
 * links only over the stock image. */
#define CPL_AA_DSP_IMG "/mnt/hbdebug/aap/dvd_dm642_aa.bin"
/* HmiMain's own voice-key handler (CPTTButton1, vtable entry 8) as last seen by a CarPlay session: its address and
 * the vtable's, so a later session can still find it when another plugin's hook holds the entry (keys_install). */
#define CPL_PTT_STOCK CPL_DIR "/ptt_stock.bin"

/* Accessory identity sent in iAP2 IdentificationInformation. */
#define CPL_NAME "BMW CIC" /* without CPL_NAME_TXT */
#define CPL_NAME_TXT                                                           \
  CPL_DIR "/name.txt" /* first line = the name the phone shows, e.g. "My BMW"  \
                         (1..31 ASCII characters) */
#define CPL_MODEL "CIC HIGH"
#define CPL_MANUFACTURER "bmw-cic-carplay"

/* Screen offered to the phone (read at each Connect, cicplay.c): always
 * 1280x480 with one 1280x480 view area (CPL_WIDE_WIDTH), the native L1 route.
 * CPL_WIDTH / CPL_UI_WIDTH are only the video ring header's nominal size
 * (video_dsp.c) and the offer's starting values, which cicplay.c replaces.
 * Physical size: the 8.8" 8:3 panel, 209 x 78 mm (computed from the diagonal:
 * 209.3 x 78.5; larger values cause iOS to draw small controls beside a huge
 * map). */
#define CPL_WIDTH 800
#define CPL_HEIGHT 480
#define CPL_UI_WIDTH 720
#define CPL_WIDE_WIDTH 1280
#define CPL_WIDE_MM_W 209
#define CPL_WIDE_MM_H 78
/* maxFPS offered to the phone. 10 leaves headroom for the DM642 decoder so the
 * DSP does not saturate on complex frames. CPL_FPS_TXT (a number 5..60)
 * replaces it. */
#define CPL_FPS 10
#define CPL_FPS_TXT CPL_DIR "/maxfps.txt"
/* outputLatencyMicros declared in /info for the media streams (100 "media",
 * 102). 0 as DiPlay and Apple's receiver SDK stub declare, although the DRA300
 * path adds its 200 ms FIFO, up to 147 ms with the DSP (pull) and the DSP's own
 * buffer (not measured). What iOS does with a non-zero value is not known. */
#define CPL_MEDIA_LATENCY_US 0

/* Switch: with popups.on (CIC messages on the Settings page, or CPLSET on the stick) the HMI menu layer (cid 256) stays, while CarPlay is shown, in the
 * show list, above L1, instead of alpha 0 and the list {CPL_L1_CID_NONE}, so HmiMain's popups show over CarPlay; page
 * 410 is put in TUI full screen meanwhile (plugin/cpl_hmi_fullscreen.inc, fs_request). Read when CarPlay is shown. */
#define CPL_POPUPS_ON CPL_DIR "/popups.on"

/* Native 1280x480 route, the only CarPlay video route: the phone is offered
 * 1280x480 (one 1280x480 view area, CPL_WIDE_MM_W x CPL_WIDE_MM_H), and the DSP writes YCbCr 4:2:2 into surfaces of our own on
 * hardware layer L1 (gf 6), which converts to RGB itself. A Connect is refused
 * when the mailbox or BAR2 is missing; when L1 or the DSP fails the display
 * stops with a status, the capture bound back. While the picture is shown the
 * plugin's show list is {CPL_L1_CID_NONE} (a display-1 cid, which the client
 * drops: nothing of the HMI on display 0) with the menu at alpha 0, followed by
 * cicplay_l1_assert. */
/* cicplay_rgb_poll() results (CPPlugin, HMI thread). */
#define CPL_RGBST_FAILED                                                       \
  (-1) /* no DSP picture in time or an L1 error (capture bound back):          \
          cicplay_rgb_stop() */
#define CPL_RGBST_IDLE 0 /* nothing of ours set up */
#define CPL_RGBST_WAIT                                                         \
  1 /* L1 surfaces set up, no DSP picture flipped yet: do not show it */
#define CPL_RGBST_SHOWING                                                      \
  2 /* a DSP picture is on the front surface: show {CPL_L1_CID_NONE}, take L1  \
     */
#define CPL_RGBST_STOPPING                                                     \
  3 /* L1 handed back, enable 0 written, waiting for the DSP before the        \
       surfaces go */
#define CPL_L1_CID_NONE 29
/* In a show list: the HMI menu's logical layer (cid 256) and the camera / DVD / TV / AUX video one (cid 28). */
#define CPL_L1_CID_MENU 256
#define CPL_L1_CID_CAMERA 28
/* cicplay_l1_state() results. */
#define CPL_L1ST_OFF 0 /* the route is not running (or failed) */
#define CPL_L1ST_READY                                                         \
  1 /* running, not taken: the capture is bound as always */
#define CPL_L1ST_TAKEN 2 /* L1 on screen, the capture unbound */
#define CPL_L1ST_BLOCKED                                                       \
  3 /* HmiMain showed cid 28 (camera, video): handed back; taken again by      \
       cicplay_l1_take only */
#define CPL_L1ST_PAUSED                                                        \
  4 /* a DSP stall: handed back, taken again at the next picture */
#define CPL_L1ST_GIVEN                                                         \
  5 /* libcicplay gave the screen back itself, as fn (cicplay_l1_arm) said no: \
       HmiMain's own list and alpha are still to be put back by the plugin */
/* cicplay_l1_arm(fn): what libcicplay asks or tells the plugin when it shows the
 * first picture itself, and all the time while our picture has the screen
 * (l1_layer.h l1_arm). On the flip thread. */
#define CPL_L1AUTO_MAY 0   /* may our picture be on screen now? 1 yes */
#define CPL_L1AUTO_SHOWN 1 /* it is (the return value is not used) */
/* cicplay_l1_auto_end() (l1_layer.h l1_auto_end): 0 the flip thread has put no list up since the arm; 1 it has, and
 * HmiMain's own has to go back (or ours up again); 2 it has and ours is still the one shown. */
#define CPL_L1END_NONE 0
#define CPL_L1END_BACK 1
#define CPL_L1END_OURS 2

/* cicplay_input(kind, a, b) kinds (plugin -> libcicplay). Queued: the call
 * returns at once, a libcicplay thread sends it to the phone. */
#define CICPLAY_IN_KNOB 1 /* a = wheel detents (signed), b = 0 */
/* Held tilt: a = x (-1 west, 1 east), b = y (-1 north, 1 south), sent as full
 * deflection; 0, 0 = let go. It stays until the next IN_TILT (the wheel and
 * buttons carry it). 0, 0 is taken even when the queue is full. */
#define CICPLAY_IN_TILT 2
/* Which side the driver sits on, told to the phone in /info's rightHandDrive at
 * session start (iOS puts CarPlay's dock on the driver's side). One digit: 0
 * LHD, 1 RHD; missing or anything else = 0. Set from the stick
 * (CPLSET/drive.txt), read by libcicplay at each Connect. */
#define CPL_DRIVE_TXT CPL_DIR "/drive.txt"
/* Seconds between the car switched off (Clamp R off) and CarPlay's disconnect, 0 to 30 in steps of 5; the phone is paused
 * meanwhile and plays again if the car comes back on. No file: 5. Set by the install menu's Config (Disconnect delay)
 * and from the stick (CPLSET/offdelay.txt), read at each Connect. */
#define CPL_OFF_DELAY_TXT CPL_DIR "/offdelay.txt"
#define CPL_OFF_DELAY_DEFAULT_S 5
#define CPL_OFF_DELAY_MAX_S 30
/* Configurable button-hook mappings (key=action per line, cpl_buttons.h). Set
 * from the stick (CPLSET/buttons.txt), read by cpl_hmi at each Connect. */
#define CPL_BUTTONS_TXT CPL_DIR "/buttons.txt"
#define CICPLAY_IN_BUTTON 3 /* a = enum airplay_button, b = 1 down / 0 up */
/* Beyond enum airplay_button: call commands there is no key for. They go as iAP2 messages, with callcontrol.on
 * and a phone that took it; else nothing happens. */
#define CICPLAY_BTN_HOLD 100 /* the active call on hold, or the held one back */
#define CICPLAY_BTN_DTMF 110 /* + 0..9 the digit, 10 the star, 11 the hash */
#define CICPLAY_IN_BYEBYE 7 /* Disconnect button: end the CarPlay session */
#define CICPLAY_IN_LOCATION                                                    \
  9 /* a = latitude, b = longitude, CIC units (2^32 = 360 deg) */
#define CICPLAY_IN_REQUEST_UI 10 /* a = CPL_UI_* target, b = 0 */
/* Wireless: calling the phone back over Bluetooth after it left CarPlay (the session waits for it). Taken at once, not
 * queued; -1 without a session or for another a. b = 0. */
#define CICPLAY_IN_RECALL 11
/* Call a row of the phone's list of recent calls: a = the row in cicplay_phone_view()'s list, b = that view's
 * recents_gen (a list that has changed since is not called from). Queued. */
#define CICPLAY_IN_DIAL 12
/* The play queue (cicplay_queue_view): play the entry at place a of the queue, b = that view's gen (an entry of a
 * list that has changed since, or one that is not in the list, is not played); and put the list's window at place a
 * (a < 0: the phone keeps it round the playing entry), b = 0. Queued. */
#define CICPLAY_IN_QUEUE_JUMP 13
#define CICPLAY_IN_QUEUE_WINDOW 14
#define CPL_RECALL_HOLD 0  /* the car is being switched off (Clamp R): no call until CPL_RECALL_ALLOW */
#define CPL_RECALL_ALLOW 1 /* calls allowed again (the state each session starts in) */
#define CPL_RECALL_NOW 2   /* Connect pressed while waiting: call now, also a phone disconnected by hand */

/* cicplay_last_end(): how the last session ended. Bit CICPLAY_END_WIRELESS: it was a wireless session; the low byte
 * one of CICPLAY_END_*. Set as the session ends, back to CICPLAY_END_NONE when the next one starts. */
#define CICPLAY_END_WIRELESS 0x100
#define CICPLAY_END_WHY_MASK 0xff /* the CICPLAY_END_* below, without CICPLAY_END_WIRELESS */
#define CICPLAY_END_NONE 0             /* no session has ended yet */
#define CICPLAY_END_STOPPED 1          /* asked to stop (CICPLAY_IN_BYEBYE) */
#define CICPLAY_END_DONGLE_UNPLUGGED 2 /* the Wi-Fi dongle was unplugged */
#define CICPLAY_END_DONGLE_FAILED 3    /* the Wi-Fi dongle stopped answering, still plugged in */
#define CICPLAY_END_OPEN_FAILED 4      /* the dongle, its Bluetooth, the wireless start or AirPlay did not start */
#define CICPLAY_END_NO_AIRPLAY 5       /* the phone did not come to AirPlay within the time */
#define CICPLAY_END_LINK 6             /* wired: the iPhone was not opened, or its iAP2 did not start or ended */
#define CICPLAY_END_OTHER 7            /* anything else */

#define CPL_UI_MAPS 0 /* requestUI url="maps:" (CarPlay Maps / navigation) */
#define CPL_UI_NOW_PLAYING                                                     \
  1 /* requestUI url="nowplaying:" (CarPlay Now Playing media) */
#define CPL_UI_PHONE 2 /* requestUI url="mobilephone:" (CarPlay Phone) */
#define CPL_UI_MUSIC 3 /* requestUI url="music:" (CarPlay Music) */

/* CarPlay phone-call state returned by cicplay_call_state() (optional export).
 */
#define CPL_CALL_IDLE 0 /* no call ringing or active */
#define CPL_CALL_RINGING                                                       \
  1 /* incoming call ringing (modesChanged phoneCall=true or alert audio) */
#define CPL_CALL_ACTIVE 2 /* active call (stream 100 "telephony" open) */

/* The phone's calls and its list of recent calls, for the cluster (CPLSET/calllist.on): cicplay_phone_view().
 * call: 0 none, else the iAP2 status of the call in front (1 sending, 2 ringing, 3 connecting, 4 active, 5 held,
 * 6 disconnecting); direction: 1 incoming, 2 outgoing, 0 not told. who: the name the phone shows for it, else its
 * number. ended counts the calls that ended, ended_who is who the last of them was with. recents: how many rows
 * of the phone's list can be shown and called (cicplay_input CICPLAY_IN_DIAL), newest first (0: none, or none yet;
 * -1: the phone gives no list); recents_gen is another number for every state of the list, and goes with a row to
 * CICPLAY_IN_DIAL so that a row of a list that has changed since is not called. Names and numbers are for the
 * cluster's screen only: never log them. */
#define CPL_PV_CALL_SENDING 1
#define CPL_PV_CALL_RINGING 2
#define CPL_PV_CALL_CONNECTING 3
#define CPL_PV_CALL_ACTIVE 4
#define CPL_PV_CALL_HELD 5
#define CPL_PV_CALL_DISCONNECTING 6
#define CPL_PV_DIR_INCOMING 1
#define CPL_VIEW_WHO_BYTES 64
#define CPL_VIEW_RECENTS 12
struct cpl_phone_view {
  int call, direction;
  char who[CPL_VIEW_WHO_BYTES];
  unsigned ended;
  char ended_who[CPL_VIEW_WHO_BYTES];
  int recents;
  unsigned recents_gen;
  char recent[CPL_VIEW_RECENTS][CPL_VIEW_WHO_BYTES];
};

/* The phone's play queue, for the cluster's song list (CPLSET/songlist.on): cicplay_queue_view(). available: 1 the
 * phone has a list of it, 0 none, -1 not told (or no songlist.on). index, count: the playing entry's place in the
 * queue and the queue's length, -1 not told. The list is a window of the queue: n entries from place start, each
 * with its title (without one, its artist; "" neither). gen is another number for every list. */
#define CPL_VIEW_SONGS 12
#define CPL_VIEW_SONG_BYTES 64
struct cpl_queue_view {
  int available;
  long index, count;
  unsigned start;
  int n;
  unsigned gen;
  char title[CPL_VIEW_SONGS][CPL_VIEW_SONG_BYTES];
};

/* Extended GPS fix passed from CPPlugin to libcicplay via cicplay_location().
 * lat / lon are in CIC units (signed 32-bit, 2^32 = 360 deg), from RHMI
 * vehicle.location or CPxyNavigation::CPos_Position (dead-reckoned). Optional
 * fields come from the passive CPos_Position (dead-reckoned heading/speed) and
 * CGPS_RawData (altitude, HDOP, UTC, raw fallback) hooks and are valid only
 * when their flag is set. */
#define CPL_LOC_HAS_ALT (1u << 0) /* alt_m: meters above MSL (3D fix only) */
#define CPL_LOC_HAS_SPEED                                                      \
  (1u << 1) /* speed_cm_s: ground speed in cm/s (0.01 m/s) */
#define CPL_LOC_HAS_COURSE                                                     \
  (1u << 2) /* course_cdeg: true heading in 0.01 deg (0..35999) */
#define CPL_LOC_HAS_HDOP (1u << 3) /* hdop_x10: HDOP * 10 (e.g. 12 -> 1.2) */
#define CPL_LOC_HAS_UTC                                                        \
  (1u << 4) /* year/month/day/hour/minute/second (GPS UTC) */
#define CPL_LOC_REPEAT                                                         \
  (1u << 5) /* sent only when it changes: libcicplay repeats it while stopped */
#define CPL_LOC_ALIGN                                                          \
  (1u << 6) /* the Asian navigation's: libcicplay aligns it to the GPS         \
               receiver's before use (nav_align.h) */

struct cpl_location {
  int lat;
  int lon;
  unsigned int flags;
  int alt_m;
  int speed_cm_s;
  int course_cdeg;
  int hdop_x10;
  unsigned short year;
  unsigned char month;
  unsigned char day;
  unsigned char hour;
  unsigned char minute;
  unsigned char second;
};
#define CPL_ARROWS_ON CPL_DIR "/arrows.on" /* exists = the phone's turn arrows in the instrument cluster */
/* exists = every value of HmiMain's CarData service on the status page's /cardata (plugin/cpl_hmi_cardata.inc, cds_tick) */
#define CPL_CARDATA_ON CPL_DIR "/cardata.on"
/* The phone is told the car's range and, where it is read, the fuel's reserve as its range warning (iAP2 vehicle
 * status). Its first word may name the engine: gasoline, diesel, electric or cng. */
#define CPL_VEHICLESTATUS_ON CPL_DIR "/vehiclestatus.on"
/* Answer, end and mute go to the phone as iAP2 messages instead of telephony keys, and hold and DTMF tones can be
 * sent (buttons.txt: hold, dtmf_0 ...). */
#define CPL_CALLCONTROL_ON CPL_DIR "/callcontrol.on"
/* The phone is asked for its lane guidance, and the cluster shows the lanes in BMW's lane areas (with arrows.on). */
#define CPL_LANES_ON CPL_DIR "/lanes.on"
/* exists = BMW's distance bar beside the turn's picture, filled from the phone's distance */
#define CPL_BAR_ON CPL_DIR "/bar.on"
/* exists = the cluster's turn picture also has the junction's other roads, where the phone tells them */
#define CPL_JUNCTION_ON CPL_DIR "/junction.on"
/* exists = the phone's arrival time and distance go to the cluster's on-board computer (kombi_obc.h; with arrows.on) */
#define CPL_ARRIVAL_ON CPL_DIR "/arrival.on"
/* exists = the cluster shows the playing track as BMW's skip list when a steering-wheel key skips or pauses (kombi_list.h) */
#define CPL_TRACKLIST_ON CPL_DIR "/tracklist.on"
/* exists = the cluster shows the phone's calls and its call list (kombi_list.h); the phone is asked for its list */
#define CPL_CALLLIST_ON CPL_DIR "/calllist.on"
/* exists = the scroll wheel opens the songs of the playing album or playlist in the cluster and a push plays one
 * (kombi_list.h); the phone is asked for its play queue's list */
#define CPL_SONGLIST_ON CPL_DIR "/songlist.on"
/* Where the lanes are drawn in the cluster's lane area, if not where they are by default: "x y width height". */
#define CPL_LANES_TXT CPL_DIR "/lanes.txt"
/* HmiMain's CarData properties as libcicplay keeps them for the page (cicplay_car_text): their numbers are below
 * CP_CDS_MAX (HmiMain has 1..94), a name and its JSON text are cut to these sizes. */
#define CP_CDS_MAX 96
#define CP_CDS_NAME 48
#define CP_CDS_TEXT 256
#define CPL_ARROWTEST_ON CPL_DIR "/arrowtest.on" /* for a test: two arrows without a route after each Connect */
/* exists = the CIC's own shell at telnet 192.168.50.1 from the phone, while wireless CarPlay runs (net/cp_telnet.h) */
#define CPL_TELNET_ON CPL_DIR "/telnet.on"

/* The phone's route guidance (iAP2 0x5201 / 0x5202), cicplay_guidance(). type: the maneuver's kind as the phone numbers
 * it; angle: the way out, clockwise from straight on; unit: 0 km, 1 mi, 2 m, 3 yd, 4 ft; road: the road after the
 * maneuver as the phone names it (UTF-8, "" if none). */
#define CPL_ROAD_BYTES 96
#define CPL_JUNCTION_ROADS 8
struct cpl_guidance {
    int active, type, has_angle, angle, left_hand, unit;
    char distance[12];
    char road[CPL_ROAD_BYTES];
  /* How far the maneuver is, in metres, as the phone counts it (0x5201 parameter 10); -1: not told. */
  int metres;
  /* The other roads of the maneuver's junction, as the phone tells them (0x5202 parameter 10, JunctionElementAngle,
   * one for each): degrees, taken as the way out is, clockwise from straight on. */
  int roads;
  short road_angle[CPL_JUNCTION_ROADS];
  /* The lanes before the maneuver, from the left, where the phone tells them (iAP2 0x5204, lane_guidance.h) and
   * CPLSET/lanes.on asked for them: lanes of them (0: none to show), each with its status (0 not good, 1 good,
   * 2 preferred, -1 not told), its main direction in degrees clockwise from straight on (1000: none) and up to
   * two more. */
  int lanes;
  struct {
    signed char status;
    unsigned char more;
    short angle, other[2];
  } lane[8];
  /* The route as a whole, while the phone guides, with or without a maneuver: the seconds and the metres left to the
   * destination (0x5201 parameters 6 and 7, phone_status.h); -1: not told, or no route. */
  long left_s, left_m;
};


/* The car's values for the status page, from the plugin through cicplay_car() (optional export). v < 0: not known. */
enum cp_car_value {
  CP_CAR_RANGE,   /* km */
  CP_CAR_MILEAGE, /* km */
  CP_CAR_FUEL,    /* litres */
  CP_CAR_TRUNK,   /* enum cp_car_lid */
  CP_CAR_TOP,     /* enum cp_car_lid */
  CP_CAR_HAS_TOP, /* 1 coded as a convertible, 0 not */
  /* What HmiMain's CarData properties read, from the same signals (plugin/cpl_hmi_car.inc, car_more). The numbers are the car's own:
   * what each one means has yet to be read in a car. Only the tyres' is known, from HmiMain's sensors.tirePressureWarning:
   * 0 no warning, 1 a warning. The front windows' positions are HmiMain's (the signal's byte halved). */
  CP_CAR_DOOR_DRIVER,
  CP_CAR_DOOR_PASSENGER,
  CP_CAR_WIN_DF_POS,
  CP_CAR_WIN_DF,
  CP_CAR_WIN_PF_POS,
  CP_CAR_WIN_PF,
  CP_CAR_WIN_DR,
  CP_CAR_WIN_PR,
  CP_CAR_TYRES,
  CP_CAR_BATTERY,
  CP_CAR_PARKING_BRAKE,
  CP_CAR_ENGINE,
  CP_CAR_RESERVE, /* the fuel's reserve as HmiMain's sensors.fuel tells it: 0, or 1 in the reserve */
  CP_CAR_LANG,    /* CPL_LANG_* (cpl_i18n.h) */
  CP_CAR_UNIT_FUEL,     /* as set in the car: 2 UK gallons, 3 US gallons, else litres */
  CP_CAR_UNIT_DISTANCE, /* 2 miles, else km */
  CP_CAR_VALUES
};
enum cp_car_lid { CP_CAR_CLOSED, CP_CAR_OPEN };
#endif
