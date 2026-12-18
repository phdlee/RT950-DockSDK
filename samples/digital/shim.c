/* shim.c - the few libc functions the firmware's ft_qso.c uses that sdk/lib/dklib.c does not provide (the app links
   without a C library). snprintf / sprintf go to the Dock's vsnprintf (newlib: %.11s, %+d, %02d ...). */
#include "cec_sdk.h"
#include <stdarg.h>

int snprintf(char *b, size_t n, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    int r = dk->vsnprintf(b, n, fmt, ap);
    va_end(ap);
    return r;
}

int sprintf(char *b, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    int r = dk->vsnprintf(b, 64, fmt, ap);          /* ft_qso.c: reports "+05" only */
    va_end(ap);
    return r;
}

char *strcpy(char *d, const char *s) { char *o = d; while ((*d++ = *s++) != 0) {} return o; }

int atoi(const char *s)
{
    int neg = 0, v = 0;
    while (*s == ' ') s++;
    if (*s == '-' || *s == '+') neg = *s++ == '-';
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}
