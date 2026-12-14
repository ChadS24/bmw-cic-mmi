/* AAC-LC decoder for CarPlay's compressed media (stream 102 over Wi-Fi, buffered stream 103):
 * raw access units (no ADTS) in, interleaved native S16 out. A thin layer over FAAD2
 * (third_party/faad2, float LC-only build).
 * One instance per stream; not thread safe. */
#ifndef CIC_AAC_DEC_H
#define CIC_AAC_DEC_H

#include <stddef.h>
#include <stdint.h>

#define AAC_DEC_FRAMES 1024            /* PCM frames per access unit */

struct aac_dec;

/* 44100 or 48000 Hz, 1 or 2 channels, as SETUP names them (CarPlay sends no AudioSpecificConfig).
 * NULL: another format, or no memory. */
struct aac_dec *aac_dec_open(int sample_rate, int channels);

/* Decodes one access unit. Returns the PCM frames in *pcm (interleaved, the open's channel count,
 * valid until the next call): AAC_DEC_FRAMES, or 0 for the first unit after the open or a reset
 * (its first half has no predecessor to overlap with). < 0: the unit is damaged, nothing decoded;
 * the next good one decodes again. */
int aac_dec_run(struct aac_dec *d, const uint8_t *au, size_t len, const int16_t **pcm);

/* Stands in for one lost access unit: an empty one is decoded, so the sound fades out over the last
 * good unit's overlap and the next one fades in, and time goes on. Same return as aac_dec_run. */
int aac_dec_conceal(struct aac_dec *d, const int16_t **pcm);

/* The next unit does not follow the last one (flush, seek, another stream played meanwhile). */
void aac_dec_reset(struct aac_dec *d);

/* FAAD2's message for the last aac_dec_run that returned < 0. */
const char *aac_dec_error(const struct aac_dec *d);

void aac_dec_close(struct aac_dec *d);

#endif
