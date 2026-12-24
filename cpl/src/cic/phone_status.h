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
 * mib2q-carplay-rgi's IAP2_COMMUNICATIONS.md has them from iOS. A call's name and number are never taken. */
#define CPL_CALLS 4
#define CPL_CALL_UUID_BYTES 40
enum { CPL_CALL_ST_RINGING = 2, CPL_CALL_ST_ACTIVE = 4, CPL_CALL_ST_HELD = 5 };
struct cpl_calls {
    struct {
        char uuid[CPL_CALL_UUID_BYTES];
        int status;                   /* 0: the place is free */
    } call[CPL_CALLS];
    int muted;                        /* 1 / 0 as the phone tells it, -1 not told */
};

void cpl_calls_clear(struct cpl_calls *c);
/* A 0x4155 or 0x4158 body into c (another id: nothing). 1: something of c changed; 0: nothing; -1: malformed. */
int cpl_calls_merge(struct cpl_calls *c, uint16_t id, const uint8_t *body, size_t len);
/* How many calls have this status. */
int cpl_calls_count(const struct cpl_calls *c, int status);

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
