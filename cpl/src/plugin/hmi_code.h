/* HmiMain's code that the plugin calls, wraps or reads its signals from: where it is in the build it was read from, its
 * length and what its bytes add up to (FNV-1a, its literals not included). It is used only if the same bytes are there.
 * Only libcicplay includes this (cpl_hmi_services.inc), after dlsym is declared. */
#ifndef CPL_HMI_CODE_H
#define CPL_HMI_CODE_H
#include "hmi_object.h"

struct HmiCode { unsigned long at; unsigned bytes, fnv; };
typedef HmiCode DarkCode;   /* the dark mode's and the car's tables */
typedef HmiCode HudCode;    /* the cluster's: arrows, lists */

static unsigned hmi_fnv(const unsigned char* p, unsigned n) {
    unsigned h = FNV1A_BASIS;
    for (unsigned i = 0; i < n; ++i) h = ((h ^ p[i]) * FNV1A_PRIME) & 0xffffffffu;
    return h;
}
/* Is code of that many bytes at that address inside the program's code (lo .. hi)? Asked before any of it is read. */
static int hud_code_in(unsigned long at, unsigned bytes, unsigned long lo, unsigned long hi) {
    return lo && hi > lo && !(at & 1UL) && at >= lo && at < hi && bytes <= hi - at;
}
/* HmiMain's code: from _btext to _fini; both 0 without self. */
static void hmi_text_range(void* self, unsigned long* lo, unsigned long* hi) {
    *lo = self ? (unsigned long)dlsym(self, "_btext") : 0;
    *hi = self ? (unsigned long)dlsym(self, "_fini") : 0;
}
/* 1 if each of the n entries has its bytes, in order; at the first that has not, 0 and no further one is read. With lo
 * an entry is first asked to be inside lo .. hi (hud_code_in) and is not read if it is not. lo 0: not asked, for tables
 * whose build was already told by its profile; a caller that asks passes lo only once it knows lo && hi > lo. */
static int hmi_code_ok(const HmiCode* c, unsigned n, unsigned long lo, unsigned long hi) {
    for (unsigned i = 0; i < n; ++i)
        if ((lo && !hud_code_in(c[i].at, c[i].bytes, lo, hi)) || hmi_fnv((const unsigned char*)c[i].at, c[i].bytes) != c[i].fnv)
            return 0;
    return 1;
}
#endif
