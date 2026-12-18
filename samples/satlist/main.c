/*
 * satlist - the Dock's satellite catalogue (sat module v2) and shortwave list (bcast module) as a simple screen.
 *   UP / DOWN: satellite, the screen shows its az / el / range now (GPS time, else the TLE epoch + 1 h) and the next pass.
 *   1: look up the SW station on 9580 kHz (the disk0 "swlist.db" or the built-in sample list). EXIT: quit.
 */
#include "cec_sdk.h"

static int s_n, s_sel;
static cec_obs_t s_obs;   /* filled in dock_main: GPS/here, else 0,0 */

static uint32_t now_utc(const cec_sat_t *s)
{
    cec_utc_t u; cec_gps_t g;
    if (gps && gps->utc(&u) && gps->get(&g) && g.year) {
        /* days from 1970 to the date (years 2000..2099) */
        int y = 2000 + g.year, m = g.mon, d = g.day;
        if (m <= 2) { y--; m += 12; }
        int32_t days = 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d - 719469;
        return (uint32_t)days * 86400u + u.ms_of_day / 1000u;
    }
    return s->epoch_unix + 3600u;
}

static void draw(void)
{
    char b[48], f[29];
    gfx->clear(C_BLACK);
    gfx->status_bar();
    s_n = sat->cat_file(f);
    dk_sprintf(b, sizeof b, "%d sats", s_n);
    gfx->title("SATELLITES", b, C_BAR);
    gfx->line(56, f[0] ? f : "no catalogue in disk0", FONT12, C_BLACK, C_GRAY);
    if (s_n <= 0) return;
    cec_sat_t s;
    if (sat->cat_get(s_sel, &s)) return;
    gfx->line(76, s.name, FONT24, C_BLACK, C_YELLOW);
    cec_look_t l; cec_pass_t p;
    uint32_t t = now_utc(&s);
    if (!sat->look_set(&s, t, &s_obs, &l)) {
        dk_sprintf(b, sizeof b, "az %d.%d  el %d.%d  %ld km", l.az_d10 / 10, l.az_d10 % 10, l.el_d10 / 10, (l.el_d10 < 0 ? -l.el_d10 : l.el_d10) % 10, (long)(l.range_m / 1000));
        gfx->line(110, b, FONT16, C_BLACK, C_WHITE);
        dk_log("look %s az=%d el=%d", s.name, l.az_d10 / 10, l.el_d10 / 10);
        if (sat->h.ver >= 3) {                                    /* v3: its radio channels (satinfo.db) with Doppler */
            uint32_t no = sat->norad_of(&s);
            cec_satinfo_t ci;
            int nc = sat->info_count(no);
            if (nc > 0 && sat->info_get(no, 0, &ci) == 0) {
                uint32_t dn = sat->doppler(ci.down_lo, l.rate_cms, 0), up = ci.up_lo ? sat->doppler(ci.up_lo, l.rate_cms, 1) : 0;
                dk_sprintf(b, sizeof b, "%s dn %lu.%05lu up %lu.%05lu", ci.mode, (unsigned long)(dn / 100000u), (unsigned long)(dn % 100000u), (unsigned long)(up / 100000u), (unsigned long)(up % 100000u));
                gfx->line(156, b, FONT12, C_BLACK, C_GREEN);
            }
            dk_log("channels %lu %d %s", (unsigned long)no, nc, nc > 0 ? ci.desc : "-");
        }
    }
    if (sat->pass_set(&s, t, 86400, &s_obs, 10, &p) == 0) {
        dk_sprintf(b, sizeof b, "next pass in %lu min, max %u deg", (unsigned long)((p.aos > t ? p.aos - t : 0) / 60u), p.max_el);
        gfx->line(134, b, FONT12, C_BLACK, C_CYAN);
        dk_log("pass in %lu min max %u", (unsigned long)((p.aos > t ? p.aos - t : 0) / 60u), p.max_el);
    }
    gfx->line(290, "UP/DN sat  1 SW 9580 kHz  EXIT", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_UP && s_n) { s_sel = (s_sel + s_n - 1) % s_n; draw(); }
    if (key == K_DOWN && s_n) { s_sel = (s_sel + 1) % s_n; draw(); }
    if (key == K_1) {
        cec_sw_info_t w;
        bool ok = bcast->sw_station(9580, &w);
        dk_log("sw 9580 %s", ok ? w.name : "-");
        gfx->line(170, ok ? w.name : "no station", FONT16, C_BLACK, C_GREEN);
    }
}

static const cec_app_cb_t CB = { .key = on_key };

const void *dock_main(int entry)
{
    dk_modules();
    if (!sat || sat->h.ver < 2) { dk_log("sat module v2 missing"); dk->quit(); return &CB; }
    if (!(gps && gps->here(&s_obs) == 0)) {
        s_obs.lat_e6 = 0; s_obs.lon_e6 = 0; s_obs.alt_m = 0; s_obs.pad = 0;
        dk_log("satlist: no position, using 0,0");
    }
    int n = sat->cat_open(0);
    char f[29]; sat->cat_file(f);
    dk_log("cat %d file %s", n, f);
    int iss = sat->cat_find("25544");
    if (iss >= 0) s_sel = iss;
    dk_log("iss index %d", iss);
    draw();
    return &CB;
}
