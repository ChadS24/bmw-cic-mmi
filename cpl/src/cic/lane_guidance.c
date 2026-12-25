/* lane_guidance.h: the lanes out of an iAP2 0x5204 body. */
#include "lane_guidance.h"

#include <string.h>

#include "iap2/iap2_wire.h"

void cpl_lanes_clear(struct cpl_lane_picture *p)
{
    int i;
    memset(p, 0, sizeof(*p));
    p->index = -1;
    for (i = 0; i < CPL_LANES; i++) {
        p->lane[i].status = -1;
        p->lane[i].angle = CPL_LANE_NO_ANGLE;
    }
}

/* A direction as it is kept: within half a turn either way, else none. */
static int angle_of(const uint8_t *d)
{
    int v = (int16_t)(uint16_t)(d[0] << 8 | d[1]);
    return v >= -180 && v <= 180 ? v : CPL_LANE_NO_ANGLE;
}

/* The lanes of one LaneInformations group: a lane begins at its position, or at the first thing told of a lane. */
static int lanes_of(struct cpl_lane_picture *p, const uint8_t *g, size_t len)
{
    struct iap2_param q;
    size_t at = 0;
    int rc, cur = -1, highlighted = 0;
    size_t i;
    while ((rc = iap2_param_next(g, len, &at, &q)) == 1) {
        struct cpl_lane *l;
        if (q.id > 3)
            continue;
        if (q.id == 0 || cur < 0) {
            if (p->n >= CPL_LANES)
                return 0;                           /* more lanes than are kept: the rest is left out */
            cur = p->n++;
            highlighted = 0;
        }
        l = &p->lane[cur];
        if (q.id == 1 && q.len >= 1) {
            l->status = q.data[q.len - 1] <= 2 ? (signed char)q.data[q.len - 1] : -1;
        } else if (q.id == 2) {
            for (i = 0; i + 1 < q.len; i += 2) {
                int a = angle_of(q.data + i);
                if (a == CPL_LANE_NO_ANGLE)
                    continue;
                if (!highlighted && l->angle == CPL_LANE_NO_ANGLE)
                    l->angle = (short)a;            /* the first, until a highlighted one is told */
                else if (a != l->angle && l->more < CPL_LANE_MORE)
                    l->other[l->more++] = (short)a;
            }
        } else if (q.id == 3 && q.len >= 2) {
            int a = angle_of(q.data), k;
            if (a == CPL_LANE_NO_ANGLE)
                continue;
            if (l->angle != CPL_LANE_NO_ANGLE && l->angle != a) {      /* what stood there is one of the others */
                for (k = 0; k < l->more && l->other[k] != a; k++)
                    ;
                if (k < l->more)
                    l->other[k] = l->angle;
                else if (l->more < CPL_LANE_MORE)
                    l->other[l->more++] = l->angle;
            }
            l->angle = (short)a;
            highlighted = 1;
        }
    }
    return rc;
}

int cpl_lanes_parse(struct cpl_lane_picture *p, const uint8_t *body, size_t len)
{
    struct iap2_param q;
    size_t at = 0;
    int rc, has_index = 0;
    cpl_lanes_clear(p);
    if (!body || iap2_params_validate(body, len) != 0)
        return -1;
    while ((rc = iap2_param_next(body, len, &at, &q)) == 1) {
        if (q.id == 1 && (q.len == 1 || q.len == 2)) {
            p->index = q.len == 2 ? q.data[0] << 8 | q.data[1] : q.data[0];
            has_index = 1;
        } else if (q.id == 2) {
            if (iap2_params_validate(q.data, q.len) != 0 || lanes_of(p, q.data, q.len) < 0) {
                cpl_lanes_clear(p);
                return -1;
            }
        }
    }
    if (rc < 0 || !has_index) {
        cpl_lanes_clear(p);
        return rc < 0 ? -1 : 0;
    }
    return 1;
}
