/*
 * busdemo - poll the Dock event bus (docs/EVENTS.md, dk->version >= 4).
 * Shows the last few event ids.
 */
#include "cec_sdk.h"

#define NLOG 8
static uint16_t s_ids[NLOG];
static uint8_t s_n;
static uint32_t s_t;

static void push(uint16_t id)
{
    if (s_n < NLOG) s_ids[s_n++] = id;
    else {
        for (int i = 1; i < NLOG; i++) s_ids[i - 1] = s_ids[i];
        s_ids[NLOG - 1] = id;
    }
    dk_log("busdemo: id=%u", id);
}

static void draw(void)
{
    char b[40];
    if (dk->version < 4) {
        gfx->line(140, "needs Dock 4+ event bus", FONT12, C_BLACK, C_RED);
        return;
    }
    dk_sprintf(b, sizeof b, "dk %u  last %d events", dk->version, s_n);
    gfx->line(60, b, FONT12, C_BLACK, C_CYAN);
    for (int i = 0; i < s_n; i++) {
        dk_sprintf(b, sizeof b, "[%d] id %u", i, s_ids[i]);
        gfx->line(90 + i * 18, b, FONT16, C_BLACK, C_WHITE);
    }
    if (s_n == 0) gfx->line(90, "waiting for bus events...", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS) return;
    if (key == K_EXIT) dk->quit();
}

static void on_tick(void)
{
    cec_bus_ev_t e;
    int changed = 0;
    if (dk->version < 4) return;
    while (dk->bus_poll(&e)) {
        push(e.id);
        changed = 1;
    }
    if (changed || dk->millis() - s_t > 2000u) {
        s_t = dk->millis();
        draw();
    }
}

static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_BUS && dk->version >= 4) {
        cec_bus_ev_t e;
        while (dk->bus_poll(&e)) push(e.id);
        draw();
    }
    (void)arg;
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .event = on_event };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("busdemo started");
    gfx->fill(20, 0, 240, 300, C_BLACK);          /* once: line() paints its own background, so draw() does not flicker */
    gfx->title("BUS DEMO", 0, C_BAR);
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
    if (dk->version >= 4) {
        cec_bus_ev_t e;
        if (dk->bus_last(CEC_BUS_BATTERY, &e)) push(e.id);
        if (dk->bus_last(CEC_BUS_GPS_FIX, &e)) push(e.id);
    }
    draw();
    return &CB;
}
