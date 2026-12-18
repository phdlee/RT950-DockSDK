/*
 * gpsinfo - GPS position, UTC and Maidenhead locator (cec/gps.h).
 * Needs perms: gps. Shows fix / where() fallback, own call and grid.
 * Lat/lon printed as integers (Dock vsnprintf has no %%f).
 */
#include "cec_sdk.h"

static uint32_t s_t;

/* 6-character Maidenhead from lat/lon in 1e-6 degrees */
static void latlon_e6_to_grid6(int32_t lat_e6, int32_t lon_e6, char out[7])
{
    /* work in 0.01 degree units to stay in 32-bit int */
    int32_t lo = lon_e6 / 10000 + 18000;   /* 0 .. 36000 = 0.01 deg */
    int32_t la = lat_e6 / 10000 + 9000;    /* 0 .. 18000 */
    int f1, f2, s1, s2, t1, t2;
    if (lo < 0) lo = 0;
    if (la < 0) la = 0;
    if (lo >= 36000) lo = 35999;
    if (la >= 18000) la = 17999;
    f1 = lo / 2000; lo -= f1 * 2000;       /* 20 deg fields */
    f2 = la / 1000; la -= f2 * 1000;       /* 10 deg fields */
    s1 = lo / 200;  lo -= s1 * 200;        /* 2 deg squares */
    s2 = la / 100;  la -= s2 * 100;        /* 1 deg squares */
    t1 = lo / (200 / 24);                  /* 2/24 deg */
    t2 = la / (100 / 24);
    if (t1 > 23) t1 = 23;
    if (t2 > 23) t2 = 23;
    out[0] = (char)('A' + f1); out[1] = (char)('A' + f2);
    out[2] = (char)('0' + s1); out[3] = (char)('0' + s2);
    out[4] = (char)('A' + t1); out[5] = (char)('A' + t2);
    out[6] = 0;
}

static void fmt_deg(char *b, int n, int32_t e6)
{
    int32_t a = e6 < 0 ? -e6 : e6;
    int32_t deg = a / 1000000;
    int32_t frac = (a / 10) % 100000;   /* 5 decimal digits */
    dk_sprintf(b, n, "%s%ld.%05ld", e6 < 0 ? "-" : "", (long)deg, (long)frac);
}

static void draw(void)
{
    char b[48], latb[20], lonb[20], grid[9];
    cec_gps_t g;
    cec_where_t w;
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("GPS INFO", 0, C_BAR);

    if (gps && gps->get(&g) && g.fix) {
        fmt_deg(latb, sizeof latb, g.lat);
        fmt_deg(lonb, sizeof lonb, g.lon);
        dk_sprintf(b, sizeof b, "%s  %s", latb, lonb);
        gfx->line(70, b, FONT16, C_BLACK, C_GREEN);
        latlon_e6_to_grid6(g.lat, g.lon, grid);
        dk_sprintf(b, sizeof b, "grid %s  alt %ld m  sats %u", grid, (long)g.alt_m, g.sats);
        gfx->line(100, b, FONT12, C_BLACK, C_WHITE);
        if (g.time_valid) {
            dk_sprintf(b, sizeof b, "UTC %02u:%02u:%02u  %02u/%02u/%02u",
                       g.hh, g.mm, g.ss, g.day, g.mon, g.year);
            gfx->line(124, b, FONT12, C_BLACK, C_CYAN);
        }
        dk_log("gpsinfo: fix lat=%ld lon=%ld grid=%s", (long)g.lat, (long)g.lon, grid);
    } else if (gps && gps->h.ver >= 2 && gps->where(&w)) {
        fmt_deg(latb, sizeof latb, w.lat_e6);
        fmt_deg(lonb, sizeof lonb, w.lon_e6);
        dk_sprintf(b, sizeof b, "%s  %s", latb, lonb);
        gfx->line(70, b, FONT16, C_BLACK, C_YELLOW);
        latlon_e6_to_grid6(w.lat_e6, w.lon_e6, grid);
        dk_sprintf(b, sizeof b, "stored pos  grid %s  src %u", grid, w.src);
        gfx->line(100, b, FONT12, C_BLACK, C_WHITE);
        dk_log("gpsinfo: where src=%u grid=%s", w.src, grid);
    } else {
        gfx->line(70, "no position", FONT16, C_BLACK, C_RED);
        dk_log("gpsinfo: no fix");
    }

    if (gps) {
        const char *c = gps->my_call();
        if (gps->my_grid(grid)) dk_sprintf(b, sizeof b, "station %s  %s", c && c[0] ? c : "-", grid);
        else dk_sprintf(b, sizeof b, "station %s", c && c[0] ? c : "-");
        gfx->line(160, b, FONT12, C_BLACK, C_GRAY);
        dk_sprintf(b, sizeof b, "GPS %s", gps->is_on() ? "on" : "off");
        gfx->line(184, b, FONT12, C_BLACK, C_GRAY);
    }
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS) return;
    if (key == K_EXIT) dk->quit();
}

static void on_tick(void)
{
    if (dk->millis() - s_t < 1000u) return;
    s_t = dk->millis();
    draw();
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("gpsinfo started");
    draw();
    return &CB;
}
