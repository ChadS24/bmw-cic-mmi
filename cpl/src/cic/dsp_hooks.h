/* Between the CIC's media backends (video_dsp.c, audio_dsp.c) and the
 * session (cicplay.c). */
#ifndef CIC_DSP_HOOKS_H
#define CIC_DSP_HOOKS_H

#include <stdint.h>

/* video_dsp.c calls request(user) when the DSP writer (cicaalive) asks for a
 * key frame (it attached, or lost sync). cicplay.c sets it to
 * airplay_force_key_frame. request runs on a backend thread and must return
 * at once. NULL clears it. */
void video_dsp_set_key_frame_request(void (*request)(void *user), void *user);
/* Any thread: the same request, from libcicplay itself (rgb_route.c's resync: a new RGB
 * session id goes out in the SEI of the next IDR). 1 if a hook was set. */
int video_dsp_request_key_frame(void);

/* audio_dsp.c: if s owns the output, what is queued for it is dropped (buffered audio was paused, flushed or moved):
 * the DRA300's FIFO restarts and primes again. The stream keeps the output. NULL is ignored. */
struct audio_stream;
void audio_dsp_flush(struct audio_stream *s);
/* count packets of s were lost on the way (ap_reorder.h): AAC-LC is concealed for that long, so the FIFO's level holds;
 * LPCM is left alone. NULL is ignored. */
void audio_dsp_lost(struct audio_stream *s, unsigned count);

#endif
