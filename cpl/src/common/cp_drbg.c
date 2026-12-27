#include "cp_drbg.h"

#include <pthread.h>
#include <time.h>

#include "cp_log.h"

#define TAG "random"

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;      /* g_seeds, g_warm: never held over a seed */
static int g_seeds;            /* generators seeded from the root (the line's count, as before) */
static int g_warm;             /* cp_drbg_warm started its thread */

/* The root. g_root_lock is held over its seed (so a caller who comes early waits there) and over every draw.
 * Lock order: a site's own lock -> g_root_lock -> cic_entropy.c g_lock -> cp_log's lock. Nothing under g_root_lock
 * takes a site's lock. The three objects are only touched with g_root_lock held and are never freed once seeded:
 * they live as long as the process. */
static pthread_mutex_t g_root_lock = PTHREAD_MUTEX_INITIALIZER;
static mbedtls_entropy_context g_root_entropy;
static mbedtls_ctr_drbg_context g_root;
static int g_root_ready;       /* under g_root_lock; set once, never cleared */

#ifdef CP_DRBG_TEST
/* Host test only: stands in for mbedtls_entropy_func when set. cp_drbg_test_reset at the end of this file. */
int (*cp_drbg_test_entropy)(void *ctx, unsigned char *out, size_t len);
#define ROOT_ENTROPY (cp_drbg_test_entropy ? cp_drbg_test_entropy : mbedtls_entropy_func)
#else
#define ROOT_ENTROPY mbedtls_entropy_func
#endif

static long long mono_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

/* g_root_lock held, g_root_ready 0. 0, or mbed TLS's error with the root left unseeded (the next caller tries again).
 * mbed TLS's defaults on purpose, the same as each user's generator had: AES-256, 48 bytes of entropy, no prediction
 * resistance, a reseed every 10000 draws. A failed seed frees both contexts, since mbedtls_ctr_drbg_seed may not be
 * called twice on one context (mbed TLS 3.6 ctr_drbg.h). who is one of our own fixed texts. */
static int root_seed_locked(const char *who)
{
    long long t0 = mono_us();
    int rc;
    mbedtls_entropy_init(&g_root_entropy);
    mbedtls_ctr_drbg_init(&g_root);
    rc = mbedtls_ctr_drbg_seed(&g_root, ROOT_ENTROPY, &g_root_entropy, (const unsigned char *)"cpl-process", 11);
    if (rc != 0) {
        mbedtls_ctr_drbg_free(&g_root);
        mbedtls_entropy_free(&g_root_entropy);
        LOGE(TAG, "process generator: seed FAILED after %lld ms (-0x%04x), asked by: %s; the next user tries again",
             (mono_us() - t0) / 1000, (unsigned)-rc, who);
        return rc;
    }
    g_root_ready = 1;
    LOGI(TAG, "process generator: seeded in %lld ms from the entropy source, asked by: %s", (mono_us() - t0) / 1000,
         who);
    return 0;
}

int cp_rng(void *ctx, unsigned char *out, size_t len)
{
    int rc;
    (void)ctx;
    pthread_mutex_lock(&g_root_lock);
    rc = g_root_ready ? 0 : root_seed_locked("a draw");
    if (rc == 0)
        rc = mbedtls_ctr_drbg_random(&g_root, out, len);
    pthread_mutex_unlock(&g_root_lock);
    return rc;
}

static void *warm_main(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&g_root_lock);
    if (!g_root_ready)
        (void)root_seed_locked("the background");   /* a failure is logged there; the first user tries again */
    pthread_mutex_unlock(&g_root_lock);
    return NULL;
}

void cp_drbg_warm(void)
{
    pthread_attr_t a;
    pthread_t t;
    int was, rc;
    pthread_mutex_lock(&g_lock);
    was = g_warm;
    g_warm = 1;
    pthread_mutex_unlock(&g_lock);
    if (was)
        return;
    pthread_attr_init(&a);
    pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    rc = pthread_create(&t, &a, warm_main, NULL);
    pthread_attr_destroy(&a);
    if (rc != 0) {
        pthread_mutex_lock(&g_lock);
        g_warm = 0;                      /* a later watch start may try again */
        pthread_mutex_unlock(&g_lock);
        LOGW(TAG, "process generator: no thread for the early seed (rc %d): the first user seeds it", rc);
    }
}

int cp_drbg_seed(mbedtls_ctr_drbg_context *drbg, mbedtls_entropy_context *entropy, const unsigned char *pers,
                 size_t len, const char *who)
{
    long long t0 = mono_us(), us;
    int rc, n, first;
    (void)entropy;
    pthread_mutex_lock(&g_root_lock);            /* waits here while the background seed runs */
    first = !g_root_ready;
    rc = g_root_ready ? 0 : root_seed_locked(who);
    pthread_mutex_unlock(&g_root_lock);
    /* Only with a seeded root, so that after a failure drbg is still as mbedtls_ctr_drbg_init left it and the caller
     * may call again (cp_wireless.c does). The seed takes 48 bytes of the root through cp_rng, and pers. */
    if (rc == 0)
        rc = mbedtls_ctr_drbg_seed(drbg, cp_rng, NULL, pers, len);
    else
        first = 0;
    us = mono_us() - t0;
    pthread_mutex_lock(&g_lock);
    n = ++g_seeds;
    pthread_mutex_unlock(&g_lock);
    /* the clock moves once per tick (1 ms on the CIC), so the ms are whole ticks; they include a wait for the
     * background seed */
    LOGI(TAG, "%s: seeded in %lld ms%s from the process generator%s (seed %d of this process)", who, us / 1000,
         rc ? ", FAILED" : "", first ? ", which it seeded first" : "", n);
    return rc;
}

#ifdef CP_DRBG_TEST
/* Host test only: back to a process that has seeded nothing. No other thread may be in this file. */
void cp_drbg_test_reset(void);
void cp_drbg_test_reset(void)
{
    pthread_mutex_lock(&g_root_lock);
    if (g_root_ready) {
        mbedtls_ctr_drbg_free(&g_root);
        mbedtls_entropy_free(&g_root_entropy);
    }
    g_root_ready = 0;
    pthread_mutex_unlock(&g_root_lock);
    pthread_mutex_lock(&g_lock);
    g_warm = 0;
    g_seeds = 0;
    pthread_mutex_unlock(&g_lock);
}
#endif
