/*
 * mapdot - world dot map with day/night shade (cec/map.h / wmap).
 * Marks own position when GPS or where() is available.
 */
#include "cec_sdk.h"

static uint32_t s_t;

static void draw(void)
{
    char b[40];
    uint32_t utc_ms = 0;
    int doy = 80;
    cec_map_mark_t mark;
    int nmark = 0;
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("MAP DOT", 0, C_BAR);

    if (!wmap) {
        gfx->line(140, "no map module", FONT16, C_BLACK, C_RED);
        dk_log("mapdot: missing");
        return;
    }

    if (gps) {
        cec_utc_t u;
        if (gps->utc(&u)) {
            utc_ms = (uint32_t)u.hh * 3600000u + (uint32_t)u.mm * 60000u +
                     (uint32_t)u.ss * 1000u + u.ms;
            /* rough day-of-year from month/day */
            static const uint16_t mdays[] = { 0,31,59,90,120,151,181,212,243,273,304,334 };
            if (u.mon >= 1 && u.mon <= 12)
                doy = mdays[u.mon - 1] + u.day;
        }
        {
            cec_gps_t g;
            cec_where_t w;
            int32_t lat = 0, lon = 0;
            int have = 0;
            if (gps->get(&g) && g.fix) { lat = g.lat; lon = g.lon; have = 1; }
            else if (gps->h.ver >= 2 && gps->where(&w)) { lat = w.lat_e6; lon = w.lon_e6; have = 1; }
            if (have) {
                mark.lat = (int16_t)(lat / 1000000);
                mark.lon = (int16_t)(lon / 1000000);
                mark.color = C_YELLOW;
                mark.shape = 2;
                mark.pad = 0;
                nmark = 1;
            }
        }
    }

    /* pitch 3: 216 x 81 map */
    wmap->draw(90, 12, 3, CEC_MAP_SHADE | CEC_MAP_GRID | CEC_MAP_SUN, utc_ms, doy);
    if (nmark) wmap->marks(90, 12, 3, &mark, nmark);

    if (wmap->h.ver >= 2) {
        uint32_t vs = wmap->vec_size();
        dk_sprintf(b, sizeof b, "vector map %lu bytes", (unsigned long)vs);
        gfx->line(200, b, FONT12, C_BLACK, C_GRAY);
    }
    dk_sprintf(b, sizeof b, "marks %d", nmark);
    gfx->line(220, b, FONT12, C_BLACK, C_WHITE);
    dk_log("mapdot: drawn marks=%d", nmark);
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS) return;
    if (key == K_EXIT) dk->quit();
}

static void on_tick(void)
{
    if (dk->millis() - s_t < 60000u) return;                /* the shade moves slowly */
    s_t = dk->millis();
    draw();
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("mapdot started");
    draw();
    return &CB;
}
