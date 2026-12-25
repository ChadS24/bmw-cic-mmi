/* What the phone tells of itself and of its route over iAP2, for the status page: cicplay.c feeds the bodies in,
 * cp_carstatus.c shows what comes out. Pure: nothing is logged here, and nothing of it is logged anywhere but that
 * it came (a destination is as private as a street's name).
 *
 * The parameter numbers are those iap2_build_subscription asks for (power 4 5 6, communications 0 4 5) and those of
 * the route guidance the cluster's arrows already use (10 to 13), with the names and kinds as
 * luka-dev/mib2q-carplay-rgi has them from iOS's own accessoryd (its vendored iap2-csm, and
 * docs/cluster-and-rgi/IAP2_ROUTE_GUIDANCE_TLVS.md and IAP2_COMMUNICATIONS.md):
 *   0xAE01 PowerUpdate            5 BatteryChargingState (u8), 6 BatteryChargeLevel (u16)
 *   0x4158 CommunicationsUpdate   0 SignalStrength (u8, 0..5), 4 CarrierName (text)
 *   0x5201 RouteGuidanceUpdate    4 DestinationName (text), 6 TimeRemainingToDestination (u64, seconds),
 *                                 7 DistanceRemaining (u32, metres), 8 the same as the phone writes it, 9 its unit
 * Not read in a capture of our own yet. The charging state's values (1 charging, 2 charged) and the charge as a
 * percentage are Apple's specification as remembered. So a value that is not of its kind, or out of any sensible
 * range, counts as not told and is never shown.
 * An update has only what changed: what it leaves out stays as it was. */
#ifndef CIC_PHONE_STATUS_H
#define CIC_PHONE_STATUS_H

#include <stddef.h>
#include <stdint.h>

#define CPL_CARRIER_BYTES 32
#define CPL_DEST_BYTES 64
#define CPL_LEFT_BYTES 12
#define CPL_LEFT_S_MOST (14L * 24 * 3600)      /* two weeks: more is no time to a destination */
#define CPL_LEFT_M_MOST 30000000L              /* 30 000 km */

struct cpl_phone {
    int battery;                      /* percent, -1 not told */
    int charging;                     /* 0 no, 1 charging, 2 charged, -1 not told */
    int signal;                       /* bars, 0..5, -1 not told */
    char carrier[CPL_CARRIER_BYTES];  /* "" not told */
};

struct cpl_route {
    long left_s;                      /* seconds to the destination, -1 not told */
    long left_m;                      /* metres to it, -1 not told */
    int unit;                         /* of left: 0 km, 1 mi, 2 m, 3 yd, 4 ft (as cpl_guidance's), -1 not told */
    char left[CPL_LEFT_BYTES];        /* the distance as the phone writes it, "" not told */
    char destination[CPL_DEST_BYTES]; /* "" not told */
};

/* The phone's calls, for the call commands that go as iAP2 messages (hold and mute are told as a state, not as a
 * press). 0x4155 CallStateUpdate: 4 CallUUID (text), 2 Status (u8: 0 disconnected, 1 sending, 2 ringing,
 * 3 connecting, 4 active, 5 held, 6 disconnecting); 0x4158 CommunicationsUpdate: 9 MuteStatus (bool). As
 * mib2q-carplay-rgi's IAP2_COMMUNICATIONS.md has them from iOS. Who a call is with (1 DisplayName, without one
 * 0 RemoteID, the number) is taken only with keep_who, for the cluster's call screen (CPLSET/calllist.on): it stays
 * in memory, and is never logged or written anywhere. 3 Direction: 1 incoming, 2 outgoing. */
#define CPL_CALLS 4
#define CPL_CALL_UUID_BYTES 40
#define CPL_WHO_BYTES 64
#define CPL_NUMBER_BYTES 40
enum { CPL_CALL_ST_RINGING = 2, CPL_CALL_ST_ACTIVE = 4, CPL_CALL_ST_HELD = 5 };
struct cpl_calls {
    struct {
        char uuid[CPL_CALL_UUID_BYTES];
        int status;                   /* 0: the place is free */
        int direction;                /* 1 incoming, 2 outgoing, 0 not told */
        char who[CPL_WHO_BYTES];      /* "" not told, or not kept */
    } call[CPL_CALLS];
    int muted;                        /* 1 / 0 as the phone tells it, -1 not told */
    int keep_who;                     /* set by the caller after cpl_calls_clear, which takes it back */
    unsigned ended;                   /* counts the calls that ended */
    char ended_who[CPL_WHO_BYTES];    /* who the last of them was with */
};

void cpl_calls_clear(struct cpl_calls *c);
/* The call in front: the ringing one, else the one being set up, else the active one, else a held one. Its place,
 * or -1 without a call. */
int cpl_calls_front(const struct cpl_calls *c);

/* The phone's list of recent calls, for the cluster's call list. 0x4171 ListUpdate, as the same document has it:
 * 0 recents available (bool), 2 their count (u16), 1 one entry (a group: 0 its place from 0 (u16), 1 RemoteID, the
 * number, 2 DisplayName, the contact's name or the number as the phone writes it, 6 Type (u8: 1 incoming,
 * 2 outgoing, 3 missed), 5 Service (u8: 1 a telephone call, 2 and 3 FaceTime)); 5 to 7 of the message are the
 * favourites, which are not taken. Only the first message of a list has the head; the entries follow in as many
 * messages as it takes, each at its place. An entry that comes without a number, or with one that does not fit,
 * empties its place: a place never keeps what the phone has replaced, and a number is never cut short.
 * What can be shown and called are the rows: the places, in order, that hold a number and are a telephone call's
 * (no service told counts as one). gen is another number for every state of the list, so that a row asked for can
 * be told from the same row of a list that has changed since. Nothing of it is logged. */
#define CPL_RECENTS 12                /* iOS gives a CarPlay accessory twelve at most */
struct cpl_recents {
    int available;                    /* 1 / 0 as told, -1 not told */
    int count;                        /* as told (CPL_RECENTS at most), -1 not told */
    unsigned gen;
    struct {
        char who[CPL_WHO_BYTES];
        char number[CPL_NUMBER_BYTES];    /* "": the place is empty */
        int type;
        int callable;                 /* a telephone call's */
    } e[CPL_RECENTS];
};
void cpl_recents_clear(struct cpl_recents *r);
/* A 0x4171 body into r. 1: something of r changed; 0: nothing; -1: malformed (r as it was). */
int cpl_recents_merge(struct cpl_recents *r, const uint8_t *body, size_t len);
/* How many rows there are. */
int cpl_recents_usable(const struct cpl_recents *r);
/* The place of a row (from 0), -1 if there is no such row. */
int cpl_recents_row(const struct cpl_recents *r, int row);
/* A 0x4155 or 0x4158 body into c (another id: nothing). 1: something of c changed; 0: nothing; -1: malformed. */
int cpl_calls_merge(struct cpl_calls *c, uint16_t id, const uint8_t *body, size_t len);
/* How many calls have this status. */
int cpl_calls_count(const struct cpl_calls *c, int status);

/* The phone's play queue, for the cluster's song list (CPLSET/songlist.on): the album or playlist that is playing.
 * As Apple's accessoryd sends it (macOS 27.3; iap2_messages.h has the request): 0x5001 NowPlayingUpdate, playback
 * attributes (group 1): 2 QueueIndex (u32, the playing entry's place), 3 QueueCount (u32), 14 (u8: is there a list).
 * The list itself comes as a file (iap2_filetransfer.h, type 6) of iAP2 parameters: 0 the count of its entries (u32),
 * 1 the place in the queue of its first (u32), then a group 2 for each entry with what was asked for: 1 its title,
 * 12 its artist. It is a window of the queue round the playing entry (or where 0x5003 put it), sent anew when the
 * queue changes or the window moves. An entry is shown by its title, without one by its artist. gen is another
 * number for every list, so that an entry asked for can be told from the same place of a list that has changed. */
#define CPL_QUEUE_ROWS 12
#define CPL_QUEUE_TEXT 64
struct cpl_queue {
    int available;                    /* 1 / 0 as told, -1 not told */
    long index, count;                /* -1 not told */
    unsigned start;                   /* the place in the queue of the list's first entry */
    int n;                            /* entries in the list, CPL_QUEUE_ROWS at most; 0: no list */
    unsigned gen;
    char title[CPL_QUEUE_ROWS][CPL_QUEUE_TEXT];
};
void cpl_queue_clear(struct cpl_queue *q);
/* A 0x5001 body. 1: something of q changed; 0: nothing; -1: malformed (q as it was). */
int cpl_queue_merge_playing(struct cpl_queue *q, const uint8_t *body, size_t len);
/* The file of a list (len 0: the phone sends none). 1: the list changed; 0: it is the one there was; -1: it cannot
 * be read, and there is no list now. */
int cpl_queue_merge_list(struct cpl_queue *q, const uint8_t *data, size_t len);

void cpl_phone_clear(struct cpl_phone *p);
void cpl_route_clear(struct cpl_route *r);
/* 1 if p has anything to show. */
int cpl_phone_told(const struct cpl_phone *p);
int cpl_route_told(const struct cpl_route *r);
/* A 0xAE01 or 0x4158 body into p (another id: nothing). 1: something of p changed; 0: nothing; -1: malformed, p as it
 * was. */
int cpl_phone_merge(struct cpl_phone *p, uint16_t id, const uint8_t *body, size_t len);
/* A 0x5201 body into r. As cpl_phone_merge. */
int cpl_route_merge(struct cpl_route *r, const uint8_t *body, size_t len);

#endif
