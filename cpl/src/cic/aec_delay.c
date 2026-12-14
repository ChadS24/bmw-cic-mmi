/* The echo delay tracker (aec_delay.h). */
#include "aec_delay.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define DEC 4                       /* 16 kHz -> 4 kHz */
#define TAPS 63                     /* the decimation's low-pass, cut at 1.8 kHz */
#define WIN 8000                    /* 2 s at 4 kHz */
#define HOP 4000                    /* an estimate a second */
#define HOP_SEEK 2000               /* ... every 0.5 s until the echo is found, from 1 s of sound on (WIN / 2) */
#define NFFT 16384                  /* >= WIN + 2 * MAXLAG: no wrap within the lags looked at */
#define LOG2N 14
#define MAXLAG 2400                 /* 600 ms at 4 kHz */
#define BAND_LO 150                 /* Hz: below, road rumble; above BAND_HI the 4 kHz signal ends (and a call's audio, */
#define BAND_HI 1900                /* 8 kHz on the wire, has nothing past 4 kHz; whitened empty bins make a false peak) */
#define REF_RMS_MIN 150.0f          /* the reference must carry sound in the window */
#define CONF_MIN 8.0f               /* peak over mean |correlation|: typically 11..60 on far-end speech windows */
#define AGREE 16                    /* 4 ms: two estimates this close agree */
#define CONF_ONE 14.0f              /* not found yet: accept a single high-confidence estimate immediately rather than
                                       waiting several seconds for two agreeing ones while echo passes through */
#define DRIFT_MAX 160               /* 40 ms: once trusted, a move this small is taken at once (drift); larger ones need
                                       two estimates that agree (a timeline placed again after an xrun) */

typedef struct {
    float re, im;
} cpx;

struct aec_delay {
    float h[TAPS];
    float hist_m[TAPS], hist_r[TAPS];
    int hpos, phase;
    float win_m[WIN], win_r[WIN];   /* ring of the last WIN decimated samples */
    int wpos, filled, since;
    cpx w[NFFT / 2];
    uint16_t rev[NFFT];
    cpx z[NFFT];
    cpx s[NFFT / 2];                /* smoothed cross-spectrum (band bins only) */
    int have_s;
    float cc[2 * MAXLAG + 1];
    /* decision */
    int locked, delay4, prev4, have_prev, last4;
    float conf;
    unsigned long estimates, rejected, quiet;
};

struct aec_delay *aec_delay_new(void)
{
    struct aec_delay *d = calloc(1, sizeof(*d));
    int i, j;
    if (!d)
        return NULL;
    for (i = 0; i < TAPS; i++) {   /* windowed sinc, cut-off 1800 Hz at 16 kHz, unity gain at DC */
        double x = i - (TAPS - 1) / 2.0, fc = 1800.0 / 16000.0;
        double s = x == 0 ? 2 * fc : sin(2 * M_PI * fc * x) / (M_PI * x);
        d->h[i] = (float)(s * (0.54 - 0.46 * cos(2 * M_PI * i / (TAPS - 1))));
    }
    {
        double sum = 0;
        for (i = 0; i < TAPS; i++)
            sum += d->h[i];
        for (i = 0; i < TAPS; i++)
            d->h[i] = (float)(d->h[i] / sum);
    }
    for (i = 0; i < NFFT / 2; i++) {
        d->w[i].re = (float)cos(-2 * M_PI * i / NFFT);
        d->w[i].im = (float)sin(-2 * M_PI * i / NFFT);
    }
    for (i = 0; i < NFFT; i++) {
        int r = 0;
        for (j = 0; j < LOG2N; j++)
            r |= ((i >> j) & 1) << (LOG2N - 1 - j);
        d->rev[i] = (uint16_t)r;
    }
    return d;
}

void aec_delay_free(struct aec_delay *d)
{
    free(d);
}

static void fft(struct aec_delay *d, cpx *a)
{
    int i, len;
    for (i = 0; i < NFFT; i++) {
        int r = d->rev[i];
        if (r > i) {
            cpx t = a[i];
            a[i] = a[r];
            a[r] = t;
        }
    }
    for (len = 2; len <= NFFT; len <<= 1) {
        int half = len >> 1, step = NFFT / len, k;
        for (i = 0; i < NFFT; i += len)
            for (k = 0; k < half; k++) {
                cpx w = d->w[k * step], *p = a + i + k, *q = p + half;
                float tr = q->re * w.re - q->im * w.im, ti = q->re * w.im + q->im * w.re;
                q->re = p->re - tr;
                q->im = p->im - ti;
                p->re += tr;
                p->im += ti;
            }
    }
}

static int iabs(int v)
{
    return v < 0 ? -v : v;
}

/* Correlation over the window; 1 when an estimate was made. */
static int estimate(struct aec_delay *d)
{
    int i, k, lo = BAND_LO * NFFT / 4000, hi = BAND_HI * NFFT / 4000, best = 0;
    float e = 0, peak = -1e30f, mean = 0;
    for (i = 0; i < WIN; i++)
        e += d->win_r[i] * d->win_r[i];
    if (sqrtf(e / WIN) < REF_RMS_MIN) {
        d->quiet++;
        return 0;
    }
    /* both windows in one FFT: z = mic + i ref, oldest first */
    for (i = 0; i < WIN; i++) {
        int j = (d->wpos + i) % WIN;
        d->z[i].re = d->win_m[j];
        d->z[i].im = d->win_r[j];
    }
    for (; i < NFFT; i++)
        d->z[i].re = d->z[i].im = 0;
    fft(d, d->z);
    for (k = lo; k <= hi; k++) {
        cpx zk = d->z[k], zc = {d->z[NFFT - k].re, -d->z[NFFT - k].im};
        cpx m = {(zk.re + zc.re) / 2, (zk.im + zc.im) / 2};
        cpx r = {(zk.im - zc.im) / 2, -(zk.re - zc.re) / 2};   /* (zk - zc) / 2i */
        cpx c = {m.re * r.re + m.im * r.im, m.im * r.re - m.re * r.im};   /* m conj(r) */
        if (d->have_s) {
            d->s[k].re = 0.5f * d->s[k].re + 0.5f * c.re;
            d->s[k].im = 0.5f * d->s[k].im + 0.5f * c.im;
        } else {
            d->s[k] = c;
        }
    }
    d->have_s = 1;
    /* whitened, band only, Hermitian; the inverse as conj(fft(conj)) */
    memset(d->z, 0, sizeof(d->z));
    for (k = lo; k <= hi; k++) {
        float mag = sqrtf(d->s[k].re * d->s[k].re + d->s[k].im * d->s[k].im) + 1e-9f;
        d->z[k].re = d->s[k].re / mag;
        d->z[k].im = -d->s[k].im / mag;
        d->z[NFFT - k].re = d->s[k].re / mag;
        d->z[NFFT - k].im = d->s[k].im / mag;
    }
    fft(d, d->z);
    for (i = -MAXLAG; i <= MAXLAG; i++) {
        float v = d->z[i >= 0 ? i : NFFT + i].re;
        d->cc[i + MAXLAG] = v;
        mean += fabsf(v);
        if (v > peak) {
            peak = v;
            best = i;
        }
    }
    mean /= 2 * MAXLAG + 1;
    d->conf = mean > 0 ? peak / mean : 0;
    d->last4 = best;
    d->estimates++;
    if (d->conf < CONF_MIN) {
        d->rejected++;
        return 1;
    }
    if (d->locked && iabs(best - d->delay4) <= DRIFT_MAX) {
        d->delay4 = best;
        d->have_prev = 0;
    } else if ((d->have_prev && iabs(best - d->prev4) <= AGREE) || (!d->locked && d->conf >= CONF_ONE)) {
        d->delay4 = best;
        d->locked = 1;
        d->have_prev = 0;
    } else {
        d->prev4 = best;
        d->have_prev = 1;
    }
    return 1;
}

int aec_delay_push(struct aec_delay *d, const int16_t *mic, const int16_t *ref, int n)
{
    int i, made = 0;
    if (!d)
        return 0;
    for (i = 0; i < n; i++) {
        d->hist_m[d->hpos] = mic[i];
        d->hist_r[d->hpos] = ref[i];
        d->hpos = (d->hpos + 1) % TAPS;
        if (++d->phase < DEC)
            continue;
        d->phase = 0;
        {
            float om = 0, orr = 0;
            int k, p = d->hpos;   /* the oldest sample */
            for (k = 0; k < TAPS; k++) {
                om += d->h[k] * d->hist_m[p];
                orr += d->h[k] * d->hist_r[p];
                if (++p == TAPS)
                    p = 0;
            }
            d->win_m[d->wpos] = om;
            d->win_r[d->wpos] = orr;
        }
        d->wpos = (d->wpos + 1) % WIN;
        if (d->filled < WIN)
            d->filled++;
        if (++d->since >= (d->locked ? HOP : HOP_SEEK) && d->filled >= (d->locked ? WIN : WIN / 2)) {
            d->since = 0;
            made |= estimate(d);
        }
    }
    return made;
}

void aec_delay_get(const struct aec_delay *d, struct aec_delay_est *out)
{
    memset(out, 0, sizeof(*out));
    if (!d)
        return;
    out->locked = d->locked;
    out->delay = d->delay4 * DEC;
    out->conf = d->conf;
    out->last = d->last4 * DEC;
    out->estimates = d->estimates;
    out->rejected = d->rejected;
    out->quiet = d->quiet;
}
