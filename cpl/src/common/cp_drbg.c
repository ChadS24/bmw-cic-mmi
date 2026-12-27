#include "cp_drbg.h"

#include <pthread.h>
#include <time.h>

#include "cp_log.h"

#define TAG "random"

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int g_seeds;

static long long mono_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (long long)t.tv_sec * 1000000 + t.tv_nsec / 1000;
}

int cp_drbg_seed(mbedtls_ctr_drbg_context *drbg, mbedtls_entropy_context *entropy, const unsigned char *pers,
                 size_t len, const char *who)
{
    long long t0 = mono_us();
    int rc = mbedtls_ctr_drbg_seed(drbg, mbedtls_entropy_func, entropy, pers, len);
    long long us = mono_us() - t0;
    int n;
    pthread_mutex_lock(&g_lock);
    n = ++g_seeds;
    pthread_mutex_unlock(&g_lock);
    /* the clock moves once per tick (1 ms on the CIC), so the ms are whole ticks */
    LOGI(TAG, "%s: seeded in %lld ms%s (seed %d of this process)", who, us / 1000, rc ? ", FAILED" : "", n);
    return rc;
}
