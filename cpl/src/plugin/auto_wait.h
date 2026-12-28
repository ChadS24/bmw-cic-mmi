/* The worker's decision about a job of ours that HmiMain's executor has not run yet: give up after 15 s, or wait on.
 * Plain logic, no locks, no HmiMain: the caller reads its state under its own lock and passes it in. */
#ifndef CIC_AUTO_WAIT_H
#define CIC_AUTO_WAIT_H

enum { AUTO_GIVE_UP_MS = 15000 };   /* the give-up above */
enum { AUTO_HOLD_NONE = 0,     /* the 15 s give-up applies */
       AUTO_HOLD_PREP = 1,     /* only the display preparation waits: nobody waits on it */
       AUTO_HOLD_CONNECT = 2,  /* the automatic Connect waits and its session, started ahead, is alive */
       AUTO_HOLD_START = 3 };  /* a display start waits, nothing of a display is held yet and its session is alive */

/* The display commands of auto_request() (cpl_hmi_background.inc): 1 start display, 4 stop display, 5 the user left (hide
 * the picture and keep the audio, else stop), 6 the user is back (show the hidden picture), 0 none. */
enum { AUTO_CMD_NONE = 0, AUTO_CMD_START = 1, AUTO_CMD_STOP = 4, AUTO_CMD_LEAVE = 5, AUTO_CMD_BACK = 6 };

/* command: the pending command (1 = start display, 0 = none). player_idle: the player's phase at the last tick was idle.
 * aborted: the worker has given up already. only_prep: the posted jobs are exactly the display preparation.
 * has_connect: the automatic Connect is posted. ao_waits: that Connect's session, started ahead, is alive.
 * session_on: the display's session is not over. */
static inline int auto_wait_hold(int command, int player_idle, int aborted, int only_prep, int has_connect, int ao_waits, int session_on) {
    if (aborted || !player_idle) return AUTO_HOLD_NONE;
    if (command == AUTO_CMD_START) return session_on ? AUTO_HOLD_START : AUTO_HOLD_NONE;
    if (command) return AUTO_HOLD_NONE;
    if (has_connect && ao_waits) return AUTO_HOLD_CONNECT;
    return only_prep ? AUTO_HOLD_PREP : AUTO_HOLD_NONE;
}
/* Whether the 15 s start anew between one pass (held) and the next (hold): when a hold ends, and when a display start's
 * hold begins after another or ends. Not when the display preparation's hold becomes the automatic Connect's or the
 * reverse: the two have always been one wait. */
static inline int auto_wait_anew(int held, int hold) {
    if (!held || hold == held) return 0;
    return !hold || hold == AUTO_HOLD_START || held == AUTO_HOLD_START;
}
#endif
