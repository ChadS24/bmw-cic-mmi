/* PCM to the DRA300 audio DSP's decoder 3 (DEC2), as io-media's mmipc_writer.so feeds it.
 *
 * How to use it (audio_dra300.c is its user: CarPlay media in the DRA300 audio path):
 *
 *     struct dra300_pcm_cfg cfg;
 *     struct dra300_pcm *p;
 *     dra300_pcm_cfg_default(&cfg);          // 48000 Hz, 2 ch, 16 bit, push mode, 1000 ms replies
 *     p = dra300_pcm_open(&cfg);             // NULL: refused or failed, the reason is logged
 *     n = dra300_pcm_write(p, s16le, frames, 50);   // frames taken (maybe fewer), or < 0
 *     dra300_pcm_stats(p, 1, &st);           // asks the DSP for 0xA7 time info (buffer level)
 *     dra300_pcm_close(p, 2000);             // plays out what is queued (at most 2 s), then closes
 *
 * One writer thread per handle: open, write, drain, flush, pause, stats and close are not
 * meant to be called from several threads at once. The DSP's messages arrive on libdspipc's
 * own threads and are logged by the next call on the handle (stats(p, 0, ...) only logs them).
 *
 * What it sends, from disassembly of mmipc_writer.so and libdspipc.so:
 *   - /dev/dspipc/dra300.0/, command channel 0x15 (command_00000015o/i), stream channel 0x22,
 *     decoder index 2 in every command; channel priority 0x11; two shared buffers of 0x800
 *     bytes (push) or 0x8000 (pull) from dspipc_alloc;
 *   - open: RESET_CONSUMED_BYTES, STOP, PUSH_OR_PULL, START {1, 0x50, 0}, RESUME (pull only);
 *   - data: 32-byte pseudo packs (stream type 0x50 WAVE, channels, bits, BE32 rate) + PCM;
 *   - close: the writer's end of stream (rest of the data, a zero buffer flagged 1, wait for
 *     the DSP's buffer level), PAUSE and FLUSH (pull only), close everything. No STOP at the
 *     end: the writer sends STOP only before the next START.
 * Codec guard: the DSP firmware spins for ever on a decoder type it lacks, so every START is
 * built by one function, always codec 0x50 (WAVE) with a format the firmware's
 * wave_dec_setFormat accepts; there is no codec parameter, and commands other than the eight
 * this module uses are refused before anything is sent.
 * Not run on a car. */
#ifndef DRA300_PCM_H
#define DRA300_PCM_H

#include <stddef.h>
#include <stdint.h>

/* Results. >= 0 is success; the names (dra300_pcm_strerror) are the codes the log lines carry. */
enum dra300_result {
    DRA300_OK = 0,
    DRA300_NOT_SENT = 1,      /* push mode: PAUSE / RESUME / FLUSH are not sent (mmipc_writer skips them) */
    DRA300_E_ARG = -1,        /* NULL handle, bad config value */
    DRA300_E_FORMAT = -2,     /* not a format wave_dec_setFormat accepts */
    DRA300_E_NOLIB = -3,      /* libdspipc.so not loadable (or not on QNX) */
    DRA300_E_IPC = -4,        /* a libdspipc call failed */
    DRA300_E_TIMEOUT = -5,    /* no reply / no buffer back in time */
    DRA300_E_DSP = -6,        /* the DSP answered with an error (op type 0x0F) */
    DRA300_E_REFUSED = -7,    /* the command guard refused a message: nothing was sent */
    DRA300_E_BROKEN = -8,     /* an earlier failure left the session unusable: close it */
    DRA300_E_NOMEM = -9
};
const char *dra300_pcm_strerror(int result);

struct dra300_pcm_cfg {
    int rate;       /* 8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100, 48000 */
    int channels;   /* 1 or 2 */
    int bits;       /* 8 (unsigned), 16, 24 (3 bytes), 32; little-endian, interleaved */
    int push;       /* 1 push (streamed, 2 x 2 KB buffers), 0 pull (2 x 32 KB) */
    int reply_ms;   /* how long each command waits for the DSP's reply (> 0) */
    int pull_packs; /* pull: a buffer goes to the DSP with this many packs, or when full (1..64). mmipc_writer sends at
                     * 7 list entries, one pack each; beyond 7 the packs that follow share the 7th entry, contiguous in
                     * the buffer (16 packs of 2016 bytes fill 32 KB). That the DSP reads several packs from one entry is
                     * inferred from mmipc_writer splitting a pack across buffers, not seen. */
};
/* 48000 Hz, 2 channels, 16 bit, push, 1000 ms (what mmipc_writer waits), 7 packs per pull buffer (as mmipc_writer). */
void dra300_pcm_cfg_default(struct dra300_pcm_cfg *cfg);
/* 1 if wave_dec_setFormat (firmware) accepts this format, else 0. */
int dra300_pcm_format_ok(int rate, int channels, int bits);

struct dra300_pcm;
/* Opens the device, both channels and buffers and runs the start sequence. NULL if the
 * config is refused or a step fails (logged with its code); then nothing stays open. */
struct dra300_pcm *dra300_pcm_open(const struct dra300_pcm_cfg *cfg);
/* Queues `frames` interleaved frames (channels x bits/8 bytes each). Blocks while both
 * shared buffers are with the DSP, at most timeout_ms (0: never waits). Returns the frames
 * taken (fewer than asked only when the time ran out; the caller keeps the rest), or < 0:
 * DRA300_E_TIMEOUT if none were taken, DRA300_E_BROKEN / DRA300_E_IPC on failure. */
long dra300_pcm_write(struct dra300_pcm *p, const void *pcm, size_t frames, int timeout_ms);
/* Hands the partly filled buffer to the DSP and waits (at most timeout_ms) until the DSP
 * has given both buffers back. 0 or < 0. */
int dra300_pcm_drain(struct dra300_pcm *p, int timeout_ms);
/* Drops what is not yet sent; pull mode sends FLUSH (the DSP drops what it holds). The next
 * pack is marked first (+0xF = 1) and its position restarts at 0. Push: DRA300_NOT_SENT. */
int dra300_pcm_flush(struct dra300_pcm *p);
/* pause = 1: PAUSE, 0: RESUME (pull mode). Push: DRA300_NOT_SENT (stop writing instead). */
int dra300_pcm_pause(struct dra300_pcm *p, int pause);

#define DRA300_LEVEL_UNSET 0xFFFFFEEFu   /* mmipc_writer's "buffer level not known yet" */
struct dra300_pcm_stats {
    uint64_t bytes_written;    /* PCM bytes put into packs */
    uint64_t bytes_dropped;    /* PCM bytes dropped by flush / close without play-out */
    unsigned long packs, buffers_sent, buffers_returned;
    int buffers_with_dsp;      /* 0..2 */
    int audio_out;             /* last 0xB0: 1 on, 0 off, -1 none yet */
    unsigned long timeinfo_replies;
    uint32_t dsp_decoded;      /* 0xA7 reply +0x0C (BE32) */
    uint32_t dsp_elapsed;      /* +0x10 */
    uint32_t dsp_level;        /* +0x14: the DSP's buffer level, DRA300_LEVEL_UNSET until a reply */
    uint32_t dsp_consumed;     /* +0x1C: bytes the DSP consumed since RESET_CONSUMED_BYTES */
    unsigned long error_replies, refused, msgs_lost;
};
/* Copies the counters. query = 1 first asks the DSP for time info (0xA7) and waits for the
 * reply (reply_ms); its result is returned (the counters are copied either way). */
int dra300_pcm_stats(struct dra300_pcm *p, int query, struct dra300_pcm_stats *st);
/* The same, the time info reply waited for at most wait_ms (> 0) instead of reply_ms: for a
 * writer thread that must not stop for long (audio_dra300.c asks every 5 s). */
int dra300_pcm_query(struct dra300_pcm *p, int wait_ms, struct dra300_pcm_stats *st);
/* Ends the session. play_out_ms > 0: sends what is queued and waits (at most that long) for
 * the DSP to play it, as mmipc_writer at end of stream; 0: drops it. Then PAUSE + FLUSH
 * (pull), channels closed, memory freed. Logs a summary. p is invalid afterwards. */
void dra300_pcm_close(struct dra300_pcm *p, int play_out_ms);

#endif
