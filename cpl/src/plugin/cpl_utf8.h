/* One UTF-8 character read, for three of the plugin's UTF-8 to UTF-16 decoders: cpl_meta_utf16 (cpl_meta_hmi.cpp),
 * kl_text (kombi_list.h) and hud_utf16 (hud_arrow.h). CPPlugin.cpp's sh_widen (CPPlugin.so) decodes on its own: 2- and
 * 3-byte sequences only, and a byte that starts no complete sequence is taken as Latin-1. What a decoder makes of what it reads (a '?', a space, whether a
 * character written too long counts) stays its own. No C library here, and valid C as well as C++. */
#ifndef CPL_UTF8_H
#define CPL_UTF8_H

/* What cpl_utf8_next returns for a byte that starts nothing (0x80..0xbf, 0xf8..0xff) or a character cut short.
 * Above 0xffff, so cpl_utf8_bmp says no to it. */
#define CPL_UTF8_BAD 0xffffffffu

/* The character *p points to; *p must not point to the ending 0. *p is moved past what was read: the lead byte and
 * the continuation bytes that follow it, as many as the lead byte asks for at most. A character cut short (a byte
 * that is not a continuation, the ending 0 among them) is CPL_UTF8_BAD and that byte is left for the next character.
 * *low is the smallest character that needs as many bytes (0 for a byte alone and for a byte that starts nothing):
 * a character below it was written too long. Up to 0x1fffff, as four bytes can hold. */
static inline unsigned cpl_utf8_next(const unsigned char** p, unsigned* low) {
    const unsigned char* s = *p;
    unsigned c = *s++, more = 0, cp = c, lo = 0;
    if (c < 0x80) {}
    else if ((c & 0xe0) == 0xc0) { more = 1; cp = c & 0x1f; lo = 0x80; }
    else if ((c & 0xf0) == 0xe0) { more = 2; cp = c & 0x0f; lo = 0x800; }
    else if ((c & 0xf8) == 0xf0) { more = 3; cp = c & 0x07; lo = 0x10000; }
    else cp = CPL_UTF8_BAD;
    for (; more; --more) {
        if ((*s & 0xc0) != 0x80) { cp = CPL_UTF8_BAD; break; }
        cp = cp << 6 | (*s++ & 0x3f);
    }
    *p = s; *low = lo;
    return cp;
}
/* 1: a character of the basic plane that is not half a surrogate pair, so one UTF-16 unit. 0 also for CPL_UTF8_BAD. */
static inline int cpl_utf8_bmp(unsigned cp) { return cp <= 0xffff && !(cp >= 0xd800 && cp <= 0xdfff); }

#endif
