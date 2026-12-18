/*
 * Sat DB (test) - browse the Manager-uploaded satellite catalogue on disk0:
 *   file "sats.tle" (CEC_TMP_TLE), via sat module v2 cat_* (docs/DATA_FILES.md)
 *
 * UP/DOWN / encoder  select satellite
 * MENU  refresh look + next pass
 * 1  find ISS (25544)   EXIT quit
 */
#include "cec_sdk.h"

#define ROWS 8

static int s_n, s_sel, s_top;
static cec_obs_t s_obs = { 37566000, 126978000, 50, 0 };   /* Seoul fallback */
static char s_file[29];
static char s_status[48];

static void set_status(const char *s)
{
    int i;
    for (i = 0; i < (int)sizeof s_status - 1 && s[i]; i++) s_status[i] = s[i];
    s_status[i] = 0;
}

static uint32_t now_utc(const cec_sat_t *s)
{
    cec_utc_t u;
    cec_gps_t g;
    if (gps && gps->utc(&u) && gps->get(&g) && g.year) {
        int y = 2000 + g.year, m = g.mon, d = g.day;
        int32_t days;
        if (m <= 2) { y--; m += 12; }
        days = 365 * y + y / 4 - y / 100 + y / 400 + (153 * (m - 3) + 2) / 5 + d - 719469;
        return (uint32_t)days * 86400u + u.ms_of_day / 1000u;
    }
    return s->epoch_unix + 3600u;
}

static void obs_from_gps(void)
{
    cec_obs_t me;
    if (gps && gps->here && gps->here(&me) == 0) {
        s_obs = me;
        dk_log("satdb: gps obs ok");
    }
}

static void draw_detail(void)
{
    char b[52];
    cec_sat_t s;
    cec_look_t l;
    cec_pass_t p;
    uint32_t t;
    int el;

    if (s_n <= 0 || sat->cat_get(s_sel, &s) != 0) {
        gfx->line(230, "no satellite", FONT16, C_BLACK, C_ORANGE);
        return;
    }
    t = now_utc(&s);
    if (sat->look_set(&s, t, &s_obs, &l) == 0) {
        el = l.el_d10 < 0 ? -l.el_d10 : l.el_d10;
        dk_sprintf(b, sizeof b, "az %d.%d  el %c%d.%d  %ld km",
                   l.az_d10 / 10, l.az_d10 % 10,
                   l.el_d10 < 0 ? '-' : '+', el / 10, el % 10,
                   (long)(l.range_m / 1000));
        gfx->line(230, b, FONT12, C_BLACK, C_WHITE);
        dk_log("satdb: look %s az=%d el=%d", s.name, l.az_d10 / 10, l.el_d10 / 10);
    }
    if (sat->pass_set(&s, t, 86400, &s_obs, 5, &p) == 0) {
        dk_sprintf(b, sizeof b, "pass in %lu min  max %u deg",
                   (unsigned long)((p.aos > t ? p.aos - t : 0) / 60u), p.max_el);
        gfx->line(248, b, FONT12, C_BLACK, C_CYAN);
        dk_log("satdb: pass %lu min max %u", (unsigned long)((p.aos > t ? p.aos - t : 0) / 60u), p.max_el);
    } else {
        gfx->line(248, "no pass in 24h (el>5)", FONT12, C_BLACK, C_DKGRAY);
    }
}

static void draw(void)
{
    char b[52];
    int row, i, y;
    cec_sat_t s;

    gfx->clear(C_BLACK);
    gfx->status_bar();
    dk_sprintf(b, sizeof b, "%d", s_n);
    gfx->title("SAT DB", b, C_BAR);

    if (s_n <= 0) {
        gfx->line(70, s_file[0] ? s_file : "no sats.tle on disk0", FONT12, C_BLACK, C_GRAY);
        gfx->line(120, "Upload sats.tle in Manager", FONT16, C_BLACK, C_ORANGE);
        gfx->line(150, "Satellites page (Celestrak)", FONT12, C_BLACK, C_GRAY);
        gfx->line(280, s_status[0] ? s_status : "EXIT quit", FONT12, C_BLACK, C_DKGRAY);
        return;
    }

    dk_sprintf(b, sizeof b, "disk0: %s", s_file[0] ? s_file : "sats.tle");
    gfx->line(52, b, FONT12, C_BLACK, C_GRAY);

    if (s_sel < 0) s_sel = 0;
    if (s_sel >= s_n) s_sel = s_n - 1;
    if (s_top > s_sel) s_top = s_sel;
    if (s_sel >= s_top + ROWS) s_top = s_sel - ROWS + 1;
    if (s_top < 0) s_top = 0;

    for (row = 0; row < ROWS; row++) {
        i = s_top + row;
        y = 68 + row * 18;
        if (i >= s_n || sat->cat_get(i, &s) != 0) {
            gfx->line(y, "", FONT16, C_BLACK, C_WHITE);
            continue;
        }
        dk_sprintf(b, sizeof b, "%2d %s", i, s.name);
        gfx->line(y, b, FONT16, i == s_sel ? C_SEL : C_BLACK, C_WHITE);
    }

    draw_detail();
    gfx->line(270, s_status[0] ? s_status : "U/D select  MENU refresh", FONT12, C_BLACK, C_GRAY);
    gfx->line(290, "1 find ISS   EXIT quit", FONT12, C_BLACK, C_DKGRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT && type != EV_ENC) return;
    if (key == K_EXIT) { dk->quit(); return; }

    if (type == EV_ENC && s_n > 0) {
        if (key == K_ENC_CW) s_sel = (s_sel + 1) % s_n;
        else s_sel = (s_sel + s_n - 1) % s_n;
        dk_log("satdb: sel %d", s_sel);
        draw();
        return;
    }
    if (key == K_UP && s_n > 0) {
        s_sel = (s_sel + s_n - 1) % s_n;
        dk_log("satdb: sel %d", s_sel);
        draw();
        return;
    }
    if (key == K_DOWN && s_n > 0) {
        s_sel = (s_sel + 1) % s_n;
        dk_log("satdb: sel %d", s_sel);
        draw();
        return;
    }
    if (key == K_MENU && s_n > 0) {
        set_status("refreshed");
        obs_from_gps();
        draw();
        return;
    }
    if (key == K_1) {
        int iss = sat->cat_find("25544");
        if (iss < 0) iss = sat->cat_find("ISS");
        dk_log("satdb: iss index %d", iss);
        if (iss >= 0) {
            s_sel = iss;
            set_status("ISS selected");
        } else set_status("ISS not in catalogue");
        draw();
        return;
    }
}

static const cec_app_cb_t CB = { .key = on_key };

const void *dock_main(int entry)
{
    int iss;
    (void)entry;
    dk_modules();
    if (!sat || sat->h.ver < 2) {
        dk_log("satdb: sat module v2 missing");
        set_status("need sat v2");
        s_n = 0;
        draw();
        return &CB;
    }
    obs_from_gps();
    s_n = sat->cat_open(0);
    sat->cat_file(s_file);
    dk_log("satdb: cat %d file %s", s_n, s_file);
    if (s_n < 0) s_n = 0;
    s_sel = 0;
    s_top = 0;
    iss = sat->cat_find("25544");
    if (iss < 0) iss = sat->cat_find("ISS");
    if (iss >= 0) s_sel = iss;
    dk_log("satdb: iss index %d", iss);
    set_status(s_n > 0 ? "catalogue ready" : "upload sats.tle");
    draw();
    return &CB;
}
