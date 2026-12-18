/*
 * gpsinfo - GPS position, UTC and Maidenhead locator (cec/gps.h).
 * Needs perms: gps. Shows fix / where() fallback, own call and grid.
 * Lat/lon are printed as integers: no %f in dk_sprintf (it restarts the radio on Docks up to 1.8).
 */
#include "cec_sdk.h"

static uint32_t s_t;
static int s_view = -1;          /* what the screen shows: 0 nothing, 1 live fix, 2 stored position */

/* 6-character Maidenhead from lat/lon in 1e-6 degrees. (sdk/libs/cecgeo.h has cec_latlon_to_grid() for float degrees.) */
static void latlon_e6_to_grid6(int32_t lat_e6, int32_t lon_e6, char out[7])
{
    int32_t lo = lon_e6 + 180000000, la = lat_e6 + 90000000;
    if (lo < 0) lo = 0;
    if (la < 0) la = 0;
    if (lo > 359999999) lo = 359999999;
    if (la > 179999999) la = 179999999;
    out[0] = (char)('A' + lo / 20000000); lo %= 20000000;       /* fields: 20 x 10 degrees */
    out[1] = (char)('A' + la / 10000000); la %= 10000000;
    out[2] = (char)('0' + lo / 2000000);  lo %= 2000000;        /* squares: 2 x 1 degrees */
    out[3] = (char)('0' + la / 1000000);  la %= 1000000;
    out[4] = (char)('A' + lo * 24 / 2000000);                   /* subsquares: 5 x 2.5 minutes */
    out[5] = (char)('A' + la * 24 / 1000000);
    out[6] = 0;
}

static void fmt_deg(char *b, int n, int32_t e6)
{
    int32_t a = e6 < 0 ? -e6 : e6;
    int32_t deg = a / 1000000;
    int32_t frac = (a / 10) % 100000;   /* 5 decimal digits */
    dk_sprintf(b, n, "%s%ld.%05ld", e6 < 0 ? "-" : "", (long)deg, (long)frac);
}

/* line() paints its own background, so the screen is cleared only when the kind of view changes (no flicker, docs/KEYS.md) */
static void view(int v)
{
    if (v == s_view) return;
    s_view = v;
    gfx->fill(60, 0, 240, 230, C_BLACK);
}

static void draw(void)
{
    char b[48], latb[20], lonb[20], grid[9];
    cec_gps_t g;
    cec_where_t w;
    if (gps && gps->get(&g) && g.fix) {
        view(1);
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
        view(2);
        fmt_deg(latb, sizeof latb, w.lat_e6);
        fmt_deg(lonb, sizeof lonb, w.lon_e6);
        dk_sprintf(b, sizeof b, "%s  %s", latb, lonb);
        gfx->line(70, b, FONT16, C_BLACK, C_YELLOW);
        latlon_e6_to_grid6(w.lat_e6, w.lon_e6, grid);
        dk_sprintf(b, sizeof b, "stored pos  grid %s  src %u", grid, w.src);
        gfx->line(100, b, FONT12, C_BLACK, C_WHITE);
        dk_log("gpsinfo: where src=%u grid=%s", w.src, grid);
    } else {
        view(0);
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
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("GPS INFO", 0, C_BAR);
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
    draw();
    return &CB;
}
