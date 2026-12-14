#include <stdlib.h>
#include <string.h>

#include "aac_dec.h"
#include "neaacdec.h"

#define OBJECT_TYPE_LC 2
#define MAX_AU 6144   /* far above the 768 bytes per channel of a valid unit */

struct aac_dec {
    NeAACDecHandle faad;
    int rate, channels;
    const char *error;
};

/* Access units with nothing in them, bit by bit (ISO/IEC 14496-3 4.4.2):
 *   element id (SCE 000, CPE 001), tag 0000, CPE: common_window 0,
 *   per channel: global_gain 8 x 0, ics_info (reserved 0, long window 00, shape 0, max_sfb 000000,
 *                no prediction 0), no pulse, TNS or gain control 000,
 *   END 111, zero fill. */
static const uint8_t SILENT_MONO[] = {0x00, 0x00, 0x00, 0x07};             /* 7 + 22 + 3 = 32 bits */
static const uint8_t SILENT_STEREO[] = {0x20, 0x00, 0x00, 0x00, 0x00, 0x00, 0x0E}; /* 8 + 44 + 3 = 55 */

struct aac_dec *aac_dec_open(int sample_rate, int channels)
{
    const int rate_index = sample_rate == 48000 ? 3 : sample_rate == 44100 ? 4 : -1;
    struct aac_dec *d;
    NeAACDecConfigurationPtr c;
    unsigned long rate = 0;
    unsigned char config[2], ch = 0;

    if (rate_index < 0 || (channels != 1 && channels != 2))
        return NULL;
    d = calloc(1, sizeof(*d));
    if (!d)
        return NULL;
    d->rate = sample_rate;
    d->channels = channels;
    d->error = "none";
    d->faad = NeAACDecOpen();
    if (!d->faad)
        goto fail;
    c = NeAACDecGetCurrentConfiguration(d->faad);
    c->defObjectType = OBJECT_TYPE_LC;
    c->defSampleRate = (unsigned long)sample_rate;
    c->outputFormat = FAAD_FMT_16BIT;
    c->downMatrix = 0;
    if (!NeAACDecSetConfiguration(d->faad, c))
        goto fail;
    /* AudioSpecificConfig: object type (5 bits), rate index (4), channels (4), 1024 samples, no
     * core coder, no extension (3 x 0). */
    config[0] = (unsigned char)(OBJECT_TYPE_LC << 3 | rate_index >> 1);
    config[1] = (unsigned char)((rate_index & 1) << 7 | channels << 3);
    if (NeAACDecInit2(d->faad, config, sizeof(config), &rate, &ch) < 0 ||
        rate != (unsigned long)sample_rate || ch != channels)
        goto fail;
    return d;
fail:
    aac_dec_close(d);
    return NULL;
}

int aac_dec_run(struct aac_dec *d, const uint8_t *au, size_t len, const int16_t **pcm)
{
    NeAACDecFrameInfo info;
    void *out;

    *pcm = NULL;
    if (!au || !len || len > MAX_AU) {
        d->error = "bad length";
        return -1;
    }
    memset(&info, 0, sizeof(info));
    out = NeAACDecDecode(d->faad, &info, (unsigned char *)au, (unsigned long)len);
    if (info.error) {
        d->error = NeAACDecGetErrorMessage(info.error);
        return -1;
    }
    if (!out || info.channels != d->channels || info.samplerate != (unsigned long)d->rate) {
        d->error = out ? "channels or rate not as set up" : "no audio in it";
        return -1;
    }
    if (!info.samples)
        return 0;
    *pcm = out;
    return (int)(info.samples / info.channels);
}

int aac_dec_conceal(struct aac_dec *d, const int16_t **pcm)
{
    return d->channels == 2 ? aac_dec_run(d, SILENT_STEREO, sizeof(SILENT_STEREO), pcm)
                            : aac_dec_run(d, SILENT_MONO, sizeof(SILENT_MONO), pcm);
}

void aac_dec_reset(struct aac_dec *d)
{
    if (d)
        NeAACDecPostSeekReset(d->faad, 0);   /* frame count 0: the next unit's PCM is withheld */
}

const char *aac_dec_error(const struct aac_dec *d) { return d->error; }

void aac_dec_close(struct aac_dec *d)
{
    if (!d)
        return;
    if (d->faad)
        NeAACDecClose(d->faad);
    free(d);
}
