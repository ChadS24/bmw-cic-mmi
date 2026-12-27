/* One random generator per process (the root): an mbed TLS CTR_DRBG seeded once from mbedtls_entropy_func, which on
 * the CIC is timer jitter (cic/cic_entropy.c) and sleeps between samples, so that seed takes a noticeable part of a
 * second. Every user keeps a CTR_DRBG of its own, with its own personalisation and its own lock; cp_drbg_seed seeds
 * it from the root (48 bytes of the root's output), which takes no entropy wait. The root has its own mutex: mbed TLS
 * is built without MBEDTLS_THREADING_C. */
#ifndef CP_DRBG_H
#define CP_DRBG_H

#include <stddef.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>

/* As mbedtls_ctr_drbg_seed(drbg, f, ctx, pers, len) with the process generator as the entropy source; who names it
 * in the log. Seeds the process generator first if nobody has (then it takes as long as a seed did before), and
 * waits for a seed that is under way. `entropy` is not used any more (the callers still own and free theirs).
 * Not 0: mbed TLS's error, and the next call tries the process generator's seed again; drbg is untouched when it was
 * the process generator's seed that failed. May block for seconds: never on the HMI thread. */
int cp_drbg_seed(mbedtls_ctr_drbg_context *drbg, mbedtls_entropy_context *entropy, const unsigned char *pers,
                 size_t len, const char *who);

/* Starts the process generator's seed on a thread of its own, once per process; returns at once. Call it only after
 * the log sink is set (cicplay.c log_setup): the seed logs. */
void cp_drbg_warm(void);

/* f_rng / f_entropy for mbed TLS, straight from the process generator (ctx unused), seeding it first if needed.
 * Thread-safe. len at most MBEDTLS_CTR_DRBG_MAX_REQUEST (1024), as mbedtls_ctr_drbg_random. */
int cp_rng(void *ctx, unsigned char *out, size_t len);

#endif
