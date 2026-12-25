/* The phone's lane guidance (iAP2 0x5204 RouteGuidanceLaneGuidanceInformation), for the cluster's lane areas. Pure:
 * a body in, lanes out; nothing is logged.
 *
 * As luka-dev/mib2q-carplay-rgi has it from iOS's accessoryd (hook/routeguidance/rgd_tlv.h, docs/cluster-and-rgi/
 * LANE_GUIDANCE.md): the message has 1 LaneGuidanceIndex (u16), the number of this lane picture, 2 LaneInformations
 * (a group; a lane begins with its 0 position) and 3 a description (text, not taken). A lane has 0 its position
 * (u16), 1 its status (u8: 0 not good, 1 good, 2 preferred), 2 its directions (i16 each, degrees) and 3 the
 * highlighted direction (i16; 1000: none). 0x5201 says which picture is the current one (16 LaneGuidanceCurrentIndex,
 * 18 whether it is to be shown). The phone sends lanes only if the route guidance component declares 7
 * MaxLaneGuidanceDescriptionLength and 8 MaxLaneGuidanceStorageCapacity.
 * Not read in a capture of our own. Taken as given there: the positions count from the left, and a direction is in
 * degrees clockwise from straight on, as a maneuver's way out is. */
#ifndef CIC_LANE_GUIDANCE_H
#define CIC_LANE_GUIDANCE_H

#include <stddef.h>
#include <stdint.h>

#define CPL_LANES 8                 /* lanes of a picture that are kept */
#define CPL_LANE_MORE 2             /* directions of a lane beside its main one */
#define CPL_LANE_NO_ANGLE 1000      /* the phone's own "none" */

struct cpl_lane {
    signed char status;             /* 0 not good, 1 good, 2 preferred; -1 not told */
    unsigned char more;             /* how many of other[] */
    short angle;                    /* its main direction (the highlighted one, else the first), CPL_LANE_NO_ANGLE none */
    short other[CPL_LANE_MORE];
};

struct cpl_lane_picture {
    int index;                      /* the picture's number, -1: none */
    int n;                          /* lanes, from the left */
    struct cpl_lane lane[CPL_LANES];
};

void cpl_lanes_clear(struct cpl_lane_picture *p);
/* A 0x5204 body into *p. 1: a picture with its number; 0: none in it (*p cleared); -1: malformed (*p cleared). */
int cpl_lanes_parse(struct cpl_lane_picture *p, const uint8_t *body, size_t len);

#endif
