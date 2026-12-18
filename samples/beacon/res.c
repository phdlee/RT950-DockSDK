/*
 * beacon - a RESIDENT package: runs in the background next to every app.
 *   - tray: a blinking mark on the top edge while "tray" is on (System Settings > Apps > Beacon Watch)
 *   - tap: counts the receiver audio blocks (read only, interrupt context: only counting there)
 *   - key: a long press of 9 on the main screen is taken (logged) - the Dock keeps every other key
 *   - ctl: apps ask it with dk->res_ctl(1, 0) for the block count; ctl(0) is its id
 */
#include "cec_sdk.h"

#define ID 0x4E434542u                     /* "BECN" */
static volatile uint32_t s_blocks;
static uint32_t s_t;

static void tap(const uint16_t *s, int n) { (void)s; (void)n; s_blocks++; }

static void tick(void)
{
    uint32_t t = dk->millis();
    if (t - s_t < 5000u) return;
    s_t = t;
    dk_log("beacon blocks=%lu", (unsigned long)s_blocks);
}

static bool key(uint8_t k, uint8_t type)
{
    if (k == K_9 && type == EV_LONG) { dk_log("beacon hotkey"); return true; }
    return false;
}

static uint32_t ctl(uint32_t cmd, uint32_t arg)
{
    if (cmd == 0) return ID;
    if (cmd == 1) return s_blocks;
    return 0;
}

static void on_exit(void) { dk->tray_set(0, 0); dk_log("beacon off"); }

static const cec_res_cb_t CB = { .tap = tap, .tick = tick, .key = key, .ctl = ctl, .exit = on_exit };

const void *dock_main(int entry)
{
    dk_modules();
    if (dk_cfg("tray", 1)) dk->tray_set(RGB565(0, 255, 120), (uint16_t)dk_cfg("blink", 1000));
    dk_log("beacon on");
    return &CB;
}
