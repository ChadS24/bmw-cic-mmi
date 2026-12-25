/* phone_status.h: the phone's battery, signal and route out of its iAP2 updates. */
#include "phone_status.h"

#include <string.h>

#include "iap2/iap2_wire.h"

void cpl_phone_clear(struct cpl_phone *p)
{
    p->battery = p->charging = p->signal = -1;
    p->carrier[0] = '\0';
}

void cpl_route_clear(struct cpl_route *r)
{
    r->left_s = r->left_m = -1;
    r->unit = -1;
    r->left[0] = '\0';
    r->destination[0] = '\0';
}

int cpl_phone_told(const struct cpl_phone *p)
{
    return p->battery >= 0 || p->signal >= 0 || p->carrier[0] != '\0';
}

int cpl_route_told(const struct cpl_route *r)
{
    return r->left_s >= 0 || r->left_m >= 0 || r->left[0] != '\0' || r->destination[0] != '\0';
}

/* A number of 1, 2, 4 or 8 bytes, big-endian. 0: read. */
static int number(const struct iap2_param *p, uint64_t *v)
{
    size_t i;
    if (p->len != 1 && p->len != 2 && p->len != 4 && p->len != 8)
        return -1;
    *v = 0;
    for (i = 0; i < p->len; i++)
        *v = *v << 8 | p->data[i];
    return 0;
}

/* A text (UTF-8), with or without the phone's terminator, cut at a character's start if it does not fit, and at a
 * NUL inside. 1: out is another text than before. */
static int text(const struct iap2_param *p, char *out, size_t size)
{
    char was[CPL_DEST_BYTES];
    size_t n = p->len, i;
    if (size > sizeof(was))
        return 0;
    memcpy(was, out, size);
    if (n && p->data[n - 1] == 0)
        n--;
    for (i = 0; i < n; i++)
        if (p->data[i] == 0)
            n = i;
    if (n > size - 1) {
        n = size - 1;
        while (n && (p->data[n] & 0xC0) == 0x80)
            n--;
    }
    memcpy(out, p->data, n);
    out[n] = '\0';
    return strcmp(was, out) != 0;
}

/* *to = v if it is another value. */
static int put_int(int *to, int v)
{
    if (*to == v)
        return 0;
    *to = v;
    return 1;
}

static int put_long(long *to, long v)
{
    if (*to == v)
        return 0;
    *to = v;
    return 1;
}

int cpl_phone_merge(struct cpl_phone *p, uint16_t id, const uint8_t *body, size_t len)
{
    struct iap2_param q;
    uint64_t v;
    int changed = 0;
    if (id != 0xAE01 && id != 0x4158)
        return 0;
    if (!body || iap2_params_validate(body, len) != 0)
        return -1;
    if (id == 0xAE01) {
        if (iap2_param_find(body, len, 5, &q) == 1 && number(&q, &v) == 0 && v <= 2)
            changed |= put_int(&p->charging, (int)v);
        if (iap2_param_find(body, len, 6, &q) == 1 && number(&q, &v) == 0 && v <= 100)
            changed |= put_int(&p->battery, (int)v);
    } else {
        if (iap2_param_find(body, len, 0, &q) == 1 && number(&q, &v) == 0 && v <= 5)
            changed |= put_int(&p->signal, (int)v);
        if (iap2_param_find(body, len, 4, &q) == 1)
            changed |= text(&q, p->carrier, sizeof(p->carrier));
    }
    return changed;
}

int cpl_route_merge(struct cpl_route *r, const uint8_t *body, size_t len)
{
    struct iap2_param q;
    uint64_t v;
    int changed = 0;
    if (!body || iap2_params_validate(body, len) != 0)
        return -1;
    if (iap2_param_find(body, len, 4, &q) == 1)
        changed |= text(&q, r->destination, sizeof(r->destination));
    if (iap2_param_find(body, len, 6, &q) == 1 && number(&q, &v) == 0 && v <= (uint64_t)CPL_LEFT_S_MOST)
        changed |= put_long(&r->left_s, (long)v);
    if (iap2_param_find(body, len, 7, &q) == 1 && number(&q, &v) == 0 && v <= (uint64_t)CPL_LEFT_M_MOST)
        changed |= put_long(&r->left_m, (long)v);
    if (iap2_param_find(body, len, 8, &q) == 1)
        changed |= text(&q, r->left, sizeof(r->left));
    if (iap2_param_find(body, len, 9, &q) == 1 && number(&q, &v) == 0 && v <= 4)
        changed |= put_int(&r->unit, (int)v);
    return changed;
}

void cpl_calls_clear(struct cpl_calls *c)
{
    memset(c, 0, sizeof(*c));
    c->muted = -1;
}

int cpl_calls_front(const struct cpl_calls *c)
{
    static const int order[] = {CPL_CALL_ST_RINGING, 1, 3, CPL_CALL_ST_ACTIVE, CPL_CALL_ST_HELD, 6};
    size_t k;
    int i;
    for (k = 0; k < sizeof(order) / sizeof(order[0]); k++)
        for (i = 0; i < CPL_CALLS; i++)
            if (c->call[i].status == order[k])
                return i;
    return -1;
}

int cpl_calls_count(const struct cpl_calls *c, int status)
{
    int i, n = 0;
    for (i = 0; i < CPL_CALLS; i++)
        n += c->call[i].status == status && status != 0;
    return n;
}

int cpl_calls_merge(struct cpl_calls *c, uint16_t id, const uint8_t *body, size_t len)
{
    struct iap2_param q;
    uint64_t v;
    char uuid[CPL_CALL_UUID_BYTES];
    int i, at = -1, free_at = -1, known = 0, changed = 0;
    if (id != 0x4155 && id != 0x4158)
        return 0;
    if (!body || iap2_params_validate(body, len) != 0)
        return -1;
    if (id == 0x4158) {
        if (iap2_param_find(body, len, 9, &q) == 1 && number(&q, &v) == 0 && v <= 1)
            changed = put_int(&c->muted, (int)v);
        return changed;
    }
    uuid[0] = '\0';
    if (iap2_param_find(body, len, 4, &q) == 1)
        text(&q, uuid, sizeof(uuid));
    for (i = 0; i < CPL_CALLS; i++) {
        if (!c->call[i].status) {
            if (free_at < 0)
                free_at = i;
            continue;
        }
        known++;
        if (uuid[0] ? strcmp(c->call[i].uuid, uuid) == 0 : at < 0)
            at = i;
    }
    if (!uuid[0] && known != 1)                 /* no name for the call: only if there is just one it can be */
        at = -1;
    if (iap2_param_find(body, len, 2, &q) != 1 || number(&q, &v) != 0 || v > 6)
        return 0;                               /* no status in it: nothing of ours */
    if (at < 0) {
        if (v == 0 || !uuid[0] || free_at < 0)
            return 0;                           /* the end of a call that is not known, or no place left */
        at = free_at;
        memcpy(c->call[at].uuid, uuid, sizeof(uuid));
        c->call[at].status = 0;
        c->call[at].direction = 0;
        c->call[at].who[0] = '\0';
    }
    if (v != 0) {                               /* who it is with, and which way it goes */
        uint64_t d;
        struct iap2_param name;
        if (iap2_param_find(body, len, 3, &q) == 1 && number(&q, &d) == 0 && (d == 1 || d == 2))
            changed |= put_int(&c->call[at].direction, (int)d);
        if (c->keep_who) {
            int named = iap2_param_find(body, len, 1, &name) == 1 && name.len > 0 && name.data[0] != 0;
            if (named)
                changed |= text(&name, c->call[at].who, sizeof(c->call[at].who));
            else if (!c->call[at].who[0] && iap2_param_find(body, len, 0, &q) == 1)
                changed |= text(&q, c->call[at].who, sizeof(c->call[at].who));
        }
    }
    if (c->call[at].status == (int)v)
        return changed;
    c->call[at].status = (int)v;                /* 0, disconnected: the place is free again */
    if (v == 0) {
        c->ended++;
        memcpy(c->ended_who, c->call[at].who, sizeof(c->ended_who));
        c->call[at].who[0] = '\0';
        c->call[at].direction = 0;
        c->call[at].uuid[0] = '\0';
        if (!cpl_calls_count(c, CPL_CALL_ST_ACTIVE) && !cpl_calls_count(c, CPL_CALL_ST_HELD) &&
            !cpl_calls_count(c, CPL_CALL_ST_RINGING) && !cpl_calls_count(c, 1) && !cpl_calls_count(c, 3) &&
            !cpl_calls_count(c, 6))
            c->muted = -1;                      /* no call left: the next one starts unmuted, until told */
    }
    return 1;
}

/* Every state of a list has another number, across lists too (the callers hold one lock for all of it). */
static unsigned g_recents_gen;

void cpl_recents_clear(struct cpl_recents *r)
{
    memset(r, 0, sizeof(*r));
    r->available = -1;
    r->count = -1;
    r->gen = ++g_recents_gen;
}

int cpl_recents_row(const struct cpl_recents *r, int row)
{
    int i, n = 0;
    if (r->available != 1 || row < 0)
        return -1;
    for (i = 0; i < CPL_RECENTS && (r->count < 0 || i < r->count); i++)
        if (r->e[i].number[0] && r->e[i].callable && n++ == row)
            return i;
    return -1;
}

int cpl_recents_usable(const struct cpl_recents *r)
{
    int n = 0;
    while (cpl_recents_row(r, n) >= 0)
        n++;
    return n;
}

/* One entry (the group's content) into its place. 1: the place changed. */
static int recents_entry(struct cpl_recents *r, const uint8_t *g, size_t len)
{
    struct iap2_param q;
    uint64_t v;
    char num[CPL_NUMBER_BYTES], who[CPL_WHO_BYTES];
    int at, type = 0, callable = 1, changed = 0;
    if (iap2_param_find(g, len, 0, &q) != 1 || number(&q, &v) != 0 || v >= CPL_RECENTS)
        return 0;                               /* no place told, or one there is no room for */
    at = (int)v;
    num[0] = who[0] = '\0';
    if (iap2_param_find(g, len, 1, &q) == 1) {
        size_t n = q.len;
        if (n && q.data[n - 1] == 0)
            n--;
        if (n < sizeof(num))                    /* one that does not fit is none: never a number cut short */
            text(&q, num, sizeof(num));
    }
    if (!num[0]) {                              /* nothing to call: the place is empty now, whatever it held */
        if (!r->e[at].number[0] && !r->e[at].who[0])
            return 0;
        memset(&r->e[at], 0, sizeof(r->e[at]));
        return 1;
    }
    if (iap2_param_find(g, len, 2, &q) == 1)
        text(&q, who, sizeof(who));
    if (!who[0])
        memcpy(who, num, sizeof(num));          /* no name told: the number stands for it (who is the longer) */
    if (iap2_param_find(g, len, 6, &q) == 1 && number(&q, &v) == 0 && v <= 3)
        type = (int)v;
    if (iap2_param_find(g, len, 5, &q) == 1 && (number(&q, &v) != 0 || v != 1))
        callable = 0;                           /* FaceTime, or something else: shown nowhere, called never */
    if (strcmp(r->e[at].number, num) != 0 || strcmp(r->e[at].who, who) != 0) {
        memset(&r->e[at], 0, sizeof(r->e[at]));
        memcpy(r->e[at].number, num, sizeof(num));
        memcpy(r->e[at].who, who, sizeof(who));
        changed = 1;
    }
    changed |= put_int(&r->e[at].type, type);
    changed |= put_int(&r->e[at].callable, callable);
    return changed;
}

int cpl_recents_merge(struct cpl_recents *r, const uint8_t *body, size_t len)
{
    struct iap2_param q;
    uint64_t v;
    size_t at = 0;
    int changed = 0, i;
    if (!body || iap2_params_validate(body, len) != 0)
        return -1;
    while (iap2_param_next(body, len, &at, &q) == 1)    /* the entries are lists themselves: all or nothing */
        if (q.id == 1 && iap2_params_validate(q.data, q.len) != 0)
            return -1;
    if (iap2_param_find(body, len, 0, &q) == 1 && number(&q, &v) == 0 && v <= 1) {
        if (v == 0 && r->available != 0) {
            cpl_recents_clear(r);
            r->available = 0;
            return 1;
        }
        changed |= put_int(&r->available, (int)v);
    }
    if (iap2_param_find(body, len, 2, &q) == 1 && number(&q, &v) == 0) {
        int n = v > CPL_RECENTS ? CPL_RECENTS : (int)v;
        changed |= put_int(&r->count, n);
        for (i = n; i < CPL_RECENTS; i++)       /* what is past the list's end is gone */
            if (r->e[i].number[0] || r->e[i].who[0]) {
                memset(&r->e[i], 0, sizeof(r->e[i]));
                changed = 1;
            }
    }
    at = 0;
    while (iap2_param_next(body, len, &at, &q) == 1)
        if (q.id == 1)
            changed |= recents_entry(r, q.data, q.len);
    if (changed)
        r->gen = ++g_recents_gen;
    return changed;
}

/* Every list has another number (the callers hold one lock for all of it). */
static unsigned g_queue_gen;
/* text() takes nothing that is longer than its own buffer: what is read with it has to fit there. */
typedef char cpl_texts_fit_text[CPL_QUEUE_TEXT <= CPL_DEST_BYTES && CPL_WHO_BYTES <= CPL_DEST_BYTES &&
                                CPL_NUMBER_BYTES <= CPL_DEST_BYTES ? 1 : -1];
/* No queue is this long: a place beyond it is none (and nothing is ever counted on from one that could overflow). */
#define CPL_QUEUE_PLACE_MOST 1000000

void cpl_queue_clear(struct cpl_queue *q)
{
    memset(q, 0, sizeof(*q));
    q->available = -1;
    q->index = -1;
    q->count = -1;
    q->gen = ++g_queue_gen;
}

/* No list any more. 1: there was one. */
static int queue_no_list(struct cpl_queue *q)
{
    int had = q->n != 0;
    memset(q->title, 0, sizeof(q->title));
    q->n = 0;
    q->start = 0;
    if (had)
        q->gen = ++g_queue_gen;
    return had;
}

int cpl_queue_merge_playing(struct cpl_queue *q, const uint8_t *body, size_t len)
{
    struct iap2_param g, p;
    uint64_t v;
    int changed = 0;
    if (!body || iap2_params_validate(body, len) != 0)
        return -1;
    if (iap2_param_find(body, len, 1, &g) != 1)
        return 0;                               /* no playback attributes in it */
    if (iap2_params_validate(g.data, g.len) != 0)
        return -1;
    if (iap2_param_find(g.data, g.len, 2, &p) == 1 && number(&p, &v) == 0 && v <= CPL_QUEUE_PLACE_MOST)
        changed |= put_long(&q->index, (long)v);
    if (iap2_param_find(g.data, g.len, 3, &p) == 1 && number(&p, &v) == 0 && v <= CPL_QUEUE_PLACE_MOST) {
        int was_told = q->count >= 0;
        if (put_long(&q->count, (long)v)) {
            changed = 1;
            if (was_told)
                queue_no_list(q);               /* another queue: the list there was is not its (a new one follows) */
        }
    }
    if (iap2_param_find(g.data, g.len, 14, &p) == 1 && number(&p, &v) == 0 && v <= 1) {
        changed |= put_int(&q->available, (int)v);
        if (v == 0)
            changed |= queue_no_list(q);        /* what there was is not the queue's any more */
    }
    return changed;
}

int cpl_queue_merge_list(struct cpl_queue *q, const uint8_t *data, size_t len)
{
    struct iap2_param p, t;
    char title[CPL_QUEUE_ROWS][CPL_QUEUE_TEXT];
    uint64_t v;
    size_t at = 0;
    unsigned start = 0;
    int n = 0;
    if (!data || len == 0)
        return queue_no_list(q);
    if (iap2_params_validate(data, len) != 0 || iap2_param_find(data, len, 1, &p) != 1 || number(&p, &v) != 0 ||
        v > CPL_QUEUE_PLACE_MOST) {
        queue_no_list(q);
        q->gen = ++g_queue_gen;                 /* said as a change even if there was none: nothing of it is to be used */
        return -1;
    }
    start = (unsigned)v;
    memset(title, 0, sizeof(title));
    while (iap2_param_next(data, len, &at, &p) == 1) {
        if (p.id != 2)
            continue;
        if (iap2_params_validate(p.data, p.len) != 0) {
            queue_no_list(q);
            q->gen = ++g_queue_gen;
            return -1;
        }
        if (n >= CPL_QUEUE_ROWS)
            continue;                           /* more than the rows asked for: the first of them */
        if (iap2_param_find(p.data, p.len, 1, &t) == 1)
            text(&t, title[n], sizeof(title[n]));
        if (!title[n][0] && iap2_param_find(p.data, p.len, 12, &t) == 1)
            text(&t, title[n], sizeof(title[n]));
        n++;
    }
    if (n == q->n && start == q->start && memcmp(title, q->title, sizeof(title)) == 0)
        return 0;
    memcpy(q->title, title, sizeof(title));
    q->n = n;
    q->start = start;
    q->gen = ++g_queue_gen;
    return 1;
}
