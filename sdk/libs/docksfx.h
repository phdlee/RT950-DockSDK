/*
 * docksfx.h - short speaker chirps for Dock packages (cec_sdk.h / audio module).
 * Prefer over dk->beep for app-made tones. Include from one .c only. Call dk_modules() first.
 */
#ifndef DOCKSFX_H
#define DOCKSFX_H

#include "cec_sdk.h"

#define DOCKSFX_RATE 8000u

static uint8_t docksfx_on;
static volatile uint32_t docksfx_ph, docksfx_step, docksfx_left;

static int docksfx_fill(uint16_t *dst, int n)
{
    uint32_t p = docksfx_ph, st = docksfx_step, left = docksfx_left;
    int i;
    for (i = 0; i < n; i++) {
        if (left) {
            p += st;
            dst[i] = (p & 0x80000000u) ? 0xA80u : 0x580u;
            left--;
        } else {
            dst[i] = 0x800u;
        }
    }
    docksfx_ph = p;
    docksfx_left = left;
    return n;
}

static void docksfx_start(void)
{
    if (docksfx_on || !audio) return;
    docksfx_ph = 0;
    docksfx_step = 700u * 536871u;
    docksfx_left = 0;
    audio->speaker(true);
    audio->out_start(DOCKSFX_RATE, docksfx_fill);
    docksfx_on = 1;
}

static void docksfx_stop(void) __attribute__((unused));
static void docksfx_stop(void)
{
    docksfx_left = 0;
    if (!docksfx_on || !audio) return;
    audio->out_stop();
    audio->speaker(false);
    docksfx_on = 0;
}

static void docksfx_beep(uint16_t hz, uint16_t ms)
{
    if (!audio) return;
    if (hz < 200u) hz = 200u;
    if (hz > 4000u) hz = 4000u;
    if (ms < 1u) ms = 1u;
    if (ms > 500u) ms = 500u;
    docksfx_start();
    docksfx_step = (uint32_t)hz * 536871u;
    docksfx_left = (uint32_t)ms * (DOCKSFX_RATE / 1000u);
}

#endif
