/* mbedtls_ctr_drbg_seed with its time in the log. On the CIC the entropy comes from timer jitter (cic/cic_entropy.c),
 * which sleeps between its samples, so a seed can take a noticeable part of a second; several are made at a Connect.
 * The line says which generator, how long its seed took and how many seeds this process has made, so a log tells
 * what seeding one generator per process instead would save. */
#ifndef CP_DRBG_H
#define CP_DRBG_H

#include <stddef.h>

#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>

/* As mbedtls_ctr_drbg_seed(drbg, mbedtls_entropy_func, entropy, pers, len); who names it in the log. */
int cp_drbg_seed(mbedtls_ctr_drbg_context *drbg, mbedtls_entropy_context *entropy, const unsigned char *pers,
                 size_t len, const char *who);

#endif
