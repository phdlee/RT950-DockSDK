/*
 * compat.c - runtime of the CEC App Store compatibility kit: the old app's `api` pointer, dock_main() that runs the old
 * init / returns the old callbacks, and the C library pieces the old sdk/lib/libapp.c gave apps.
 */
#include "compat_internal.h"
#include "cec_appkit.h"

const cec_api_t *api = &g_compat_api;
int cec_entry;                                     /* the Dock entry id the app was started with (old apps had only one) */

const void *dock_main(int entry)
{
    dk_modules();
    cec_entry = entry;
    if (cec_app_init) cec_app_init();
    return cec_app_cbptr;
}

char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) { } return r; }
char *strchr(const char *s, int c) { for (; *s; s++) if (*s == (char)c) return (char *)s; return c ? 0 : (char *)s; }
int atoi(const char *s) { int v = 0, n = 0; while (*s == ' ') s++; if (*s == '-') n = 1, s++; else if (*s == '+') s++; while (*s >= '0' && *s <= '9') v = v * 10 + *s++ - '0'; return n ? -v : v; }
int vsnprintf(char *buf, size_t n, const char *fmt, va_list ap) { return dk->vsnprintf(buf, n, fmt, ap); }
int snprintf(char *buf, size_t n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = dk->vsnprintf(buf, n, fmt, ap); va_end(ap); return r; }
float sinf(float x) { return mathf->sinf(x); }
float cosf(float x) { return mathf->cosf(x); }
float sqrtf(float x) { return mathf->sqrtf(x); }
float log10f(float x) { return mathf->log10f(x); }
float atan2f(float y, float x) { return mathf->atan2f(y, x); }
float expf(float x) { return mathf->expf(x); }
float powf(float x, float y) { return mathf->powf(x, y); }
float floorf(float x) { return mathf->floorf(x); }

int cec_printf(int y, int x, int font_, uint16_t bg, uint16_t fg, const char *fmt, ...)
{
    char b[64];
    va_list ap; va_start(ap, fmt); dk->vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    return gfx->text(y, x, b, font_, bg, fg);
}
void cec_log(const char *fmt, ...) { va_list ap; va_start(ap, fmt); dk->vlog(fmt, ap); va_end(ap); }
uint32_t cec_rand(void)
{
    static uint32_t s;
    if (!s) s = dk->millis() | 1u;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}
