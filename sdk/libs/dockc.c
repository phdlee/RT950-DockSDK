/*
 * dockc.c - the C library names the plain-C helper libraries in sdk/libs use (sinf, cosf, sqrtf, atan2f ..., snprintf,
 * vsnprintf), mapped to the Dock: the math functions to the MATH module (mathf), the printf family to dk->vsnprintf.
 * Add it to a component that uses cecgeo.h, cecdsp.h, cecax25.c, cecpocsag.c or cecscan.c:
 *
 *     main_SRCS := main.c ../../sdk/libs/cecax25.c ../../sdk/libs/dockc.c
 *
 * Call dk_modules() before the first math call (it sets mathf). --gc-sections drops what you do not use.
 */
#include "cec_sdk.h"
#include <stdarg.h>

float sinf(float x)            { return mathf->sinf(x); }
float cosf(float x)            { return mathf->cosf(x); }
float tanf(float x)            { return mathf->tanf(x); }
float asinf(float x)           { return mathf->asinf(x); }
float acosf(float x)           { return mathf->acosf(x); }
float atan2f(float y, float x) { return mathf->atan2f(y, x); }
float atanf(float x)           { return mathf->atan2f(x, 1.0f); }
float sqrtf(float x)           { return mathf->sqrtf(x); }
float expf(float x)            { return mathf->expf(x); }
float logf(float x)            { return mathf->logf(x); }
float log10f(float x)          { return mathf->log10f(x); }
float powf(float x, float y)   { return mathf->powf(x, y); }
float floorf(float x)          { return mathf->floorf(x); }
float ceilf(float x)           { float f = mathf->floorf(x); return f == x ? f : f + 1.0f; }
float fabsf(float x)           { return x < 0 ? -x : x; }
float fmodf(float x, float y)  { if (y == 0.0f) return 0.0f; float q = x / y; q = q < 0 ? -mathf->floorf(-q) : mathf->floorf(q); return x - q * y; }

int vsnprintf(char *buf, size_t n, const char *fmt, va_list ap) { return dk->vsnprintf(buf, n, fmt, ap); }
int snprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    int r = dk->vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}
