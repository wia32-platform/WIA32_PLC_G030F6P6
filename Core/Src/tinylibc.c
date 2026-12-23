/* memcpy / memset for the VM core, instead of the ones in newlib-nano (about 310 bytes of Flash; these are about
 * 40). The firmware calls them in a few places only (loading the image, programming the Flash, the UART service),
 * never in a hot loop. Byte loops: no alignment assumptions, and the compiler may not turn them back into a call
 * to themselves. Only what the firmware needs is here: a memmove/memcmp/strlen reference is a link error. */

#include <stddef.h>

#define NO_LOOP_PATTERNS __attribute__((optimize("no-tree-loop-distribute-patterns")))

NO_LOOP_PATTERNS void *memcpy(void *dst, const void *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    while (n--) {
        *d++ = *s++;
    }
    return dst;
}

NO_LOOP_PATTERNS void *memset(void *dst, int c, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    while (n--) {
        *d++ = (unsigned char)c;
    }
    return dst;
}
