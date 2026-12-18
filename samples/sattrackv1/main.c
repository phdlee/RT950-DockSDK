/*
 * Sat Track v1 - satellite catalogue + radio channels (SAT module v3 / satinfo.db).
 *
 * disk0: sats.tle (TLE) and satinfo.db (SatNOGS channels the Manager uploads with "With frequencies").
 *   UP/DOWN / encoder  select satellite
 *   LEFT/RIGHT         select channel of that NORAD
 *   * / #              tune Doppler-corrected downlink (radio hold)
 *   MENU               refresh look / pass / GPS observer
 *   1                  find ISS (25544)   EXIT quit
 */
#include "cec_sdk.h"

#define ROWS 6

static int s_n, s_sel, s_top;
static int s_ch, s_nch;                          /* channel index / count for current NORAD */
static uint32_t s_norad;
static cec_obs_t s_obs = { 37566000, 126978000, 50, 0 };
static char s_file[29];
static char s_status[48];
static cec_look_t s_look;
static uint8_t s_have_look;
static uint8_t s_tuned;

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
        dk_log("sattrackv1: gps obs ok");
    }
}

static void load_channels(const cec_sat_t *s)
{
    s_norad = 0;
    s_nch = 0;
    s_ch = 0;
    if (!sat || sat->h.ver < 3 || !sat->norad_of || !sat->info_count) return;
    s_norad = sat->norad_of(s);
    s_nch = sat->info_count(s_norad);
    if (s_nch < 0) s_nch = 0;
    if (s_ch >= s_nch) s_ch = 0;
    dk_log("sattrackv1: norad %lu channels %d", (unsigned long)s_norad, s_nch);
}

static int rx_mode_of(const cec_satinfo_t *c)
{
    /* map SatNOGS mode string -> RX_* for radio->rx_tune */
    if (c->mode[0] == 'C' && c->mode[1] == 'W') return RX_CW;
    if (c->mode[0] == 'A' && c->mode[1] == 'M') return RX_AM;
    if (c->mode[0] == 'U' || c->mode[0] == 'L' || c->mode[0] == 'S') return RX_DSB; /* USB/LSB/SSB */
    return RX_FM;
}

static void fmt_mhz(char *b, int n, uint32_t f10)
{
    dk_sprintf(b, n, "%lu.%05lu", (unsigned long)(f10 / 100000u), (unsigned long)(f10 % 100000u));
}

static void draw_channel(int y)
{
    char b[52], mh[16];
    cec_satinfo_t ci;
    uint32_t dn, up;
    const char *kind;

    if (sat->h.ver < 3) {
        gfx->line(y, "need sat module v3 (satinfo.db)", FONT12, C_BLACK, C_ORANGE);
        return;
    }
    if (s_nch <= 0) {
        gfx->line(y, "no satinfo.db channels", FONT12, C_BLACK, C_DKGRAY);
        gfx->line(y + 16, "Manager: Satellites + frequencies", FONT12, C_BLACK, C_GRAY);
        return;
    }
    if (sat->info_get(s_norad, s_ch, &ci) != 0) {
        gfx->line(y, "channel read failed", FONT12, C_BLACK, C_ORANGE);
        return;
    }
    kind = (ci.kind & CEC_SATK_BEACON) ? "BCN" :
           (ci.kind & 3) == CEC_SATK_LINEAR ? "LIN" :
           (ci.kind & 3) == CEC_SATK_FM ? "FM " : "TX ";
    dn = s_have_look ? sat->doppler(ci.down_lo, s_look.rate_cms, 0) : ci.down_lo;
    up = 0;
    fmt_mhz(mh, sizeof mh, dn);
    dk_sprintf(b, sizeof b, "%s%d/%d %s %s dn %s", kind, s_ch + 1, s_nch, ci.mode, ci.desc, mh);
    gfx->line(y, b, FONT12, C_BLACK, C_GREEN);
    if (ci.up_lo) {
        up = s_have_look ? sat->doppler(ci.up_lo, s_look.rate_cms, 1) : ci.up_lo;
        fmt_mhz(mh, sizeof mh, up);
        dk_sprintf(b, sizeof b, "up %s%s", mh, ci.invert ? " inv" : "");
        gfx->line(y + 16, b, FONT12, C_BLACK, C_CYAN);
    } else {
        gfx->line(y + 16, "downlink only", FONT12, C_BLACK, C_DKGRAY);
    }
    dk_log("sattrackv1: ch %d %s dn %lu up %lu", s_ch, ci.mode, (unsigned long)dn, (unsigned long)up);
}

static void refresh_look(void)
{
    cec_sat_t s;
    cec_pass_t p;
    uint32_t t;
    int el;

    s_have_look = 0;
    if (s_n <= 0 || sat->cat_get(s_sel, &s) != 0) return;
    load_channels(&s);
    t = now_utc(&s);
    if (sat->look_set(&s, t, &s_obs, &s_look) == 0) {
        s_have_look = 1;
        el = s_look.el_d10 < 0 ? -s_look.el_d10 : s_look.el_d10;
        dk_log("sattrackv1: look %s az=%d el=%d rate=%ld", s.name, s_look.az_d10 / 10, s_look.el_d10 / 10, (long)s_look.rate_cms);
        (void)el;
    }
    if (sat->pass_set(&s, t, 86400, &s_obs, 5, &p) == 0)
        dk_log("sattrackv1: pass %lu min max %u", (unsigned long)((p.aos > t ? p.aos - t : 0) / 60u), p.max_el);
}

static void draw(void)
{
    char b[52];
    int row, i, y;
    cec_sat_t s;
    cec_pass_t p;
    uint32_t t;
    int el;

    gfx->clear(C_BLACK);
    gfx->status_bar();
    dk_sprintf(b, sizeof b, "%d", s_n);
    gfx->title("SAT TRACK V1", b, C_BAR);

    if (s_n <= 0) {
        gfx->line(70, s_file[0] ? s_file : "no sats.tle on disk0", FONT12, C_BLACK, C_GRAY);
        gfx->line(120, "Upload sats.tle + satinfo.db", FONT16, C_BLACK, C_ORANGE);
        gfx->line(150, "Manager > Satellites", FONT12, C_BLACK, C_GRAY);
        gfx->line(280, s_status[0] ? s_status : "EXIT quit", FONT12, C_BLACK, C_DKGRAY);
        return;
    }

    dk_sprintf(b, sizeof b, "%s  NORAD ch via satinfo.db", s_file[0] ? s_file : "sats.tle");
    gfx->line(50, b, FONT12, C_BLACK, C_GRAY);

    if (s_sel < 0) s_sel = 0;
    if (s_sel >= s_n) s_sel = s_n - 1;
    if (s_top > s_sel) s_top = s_sel;
    if (s_sel >= s_top + ROWS) s_top = s_sel - ROWS + 1;
    if (s_top < 0) s_top = 0;

    for (row = 0; row < ROWS; row++) {
        i = s_top + row;
        y = 66 + row * 18;
        if (i >= s_n || sat->cat_get(i, &s) != 0) continue;
        dk_sprintf(b, sizeof b, "%2d %s", i, s.name);
        gfx->line(y, b, FONT16, i == s_sel ? C_SEL : C_BLACK, C_WHITE);
    }

    if (sat->cat_get(s_sel, &s) == 0) {
        t = now_utc(&s);
        if (s_have_look) {
            el = s_look.el_d10 < 0 ? -s_look.el_d10 : s_look.el_d10;
            dk_sprintf(b, sizeof b, "az %d.%d  el %c%d.%d  %ld km",
                       s_look.az_d10 / 10, s_look.az_d10 % 10,
                       s_look.el_d10 < 0 ? '-' : '+', el / 10, el % 10,
                       (long)(s_look.range_m / 1000));
            gfx->line(180, b, FONT12, C_BLACK, C_WHITE);
        }
        if (sat->pass_set(&s, t, 86400, &s_obs, 5, &p) == 0) {
            dk_sprintf(b, sizeof b, "pass in %lu min  max %u deg",
                       (unsigned long)((p.aos > t ? p.aos - t : 0) / 60u), p.max_el);
            gfx->line(196, b, FONT12, C_BLACK, C_CYAN);
        }
        draw_channel(214);
    }

    gfx->line(270, s_status[0] ? s_status : (s_tuned ? "tuned DN  EXIT releases" : "L/R channel  */# tune"), FONT12, C_BLACK, C_GRAY);
    gfx->line(290, "U/D sat  1 ISS  MENU refresh  EXIT", FONT12, C_BLACK, C_DKGRAY);
}

static void tune_downlink(void)
{
    cec_satinfo_t ci;
    uint32_t dn;
    int md;

    if (!radio || !radio->rx_tune) { set_status("no radio module"); draw(); return; }
    if (sat->h.ver < 3 || s_nch <= 0) { set_status("no channels"); draw(); return; }
    if (sat->info_get(s_norad, s_ch, &ci) != 0 || !ci.down_lo) { set_status("no downlink"); draw(); return; }
    dn = s_have_look ? sat->doppler(ci.down_lo, s_look.rate_cms, 0) : ci.down_lo;
    md = rx_mode_of(&ci);
    radio->rx_tune(dn, md);
    s_tuned = 1;
    dk_log("sattrackv1: tune %lu mode %d", (unsigned long)dn, md);
    set_status("tuned downlink");
    draw();
}

static void select_sat(int i)
{
    if (s_n <= 0) return;
    s_sel = i;
    if (s_tuned && radio && radio->rx_off) { radio->rx_off(); s_tuned = 0; }
    refresh_look();
    dk_log("sattrackv1: sel %d", s_sel);
    draw();
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT && type != EV_ENC) return;
    if (key == K_EXIT) {
        if (s_tuned && radio && radio->rx_off) radio->rx_off();
        dk_log("sattrackv1: stop");
        dk->quit();
        return;
    }
    if (type == EV_ENC && s_n > 0) {
        select_sat(key == K_ENC_CW ? (s_sel + 1) % s_n : (s_sel + s_n - 1) % s_n);
        return;
    }
    if (key == K_UP && s_n > 0) { select_sat((s_sel + s_n - 1) % s_n); return; }
    if (key == K_DOWN && s_n > 0) { select_sat((s_sel + 1) % s_n); return; }
    if (key == K_LEFT && s_nch > 0) {
        s_ch = (s_ch + s_nch - 1) % s_nch;
        dk_log("sattrackv1: ch %d", s_ch);
        draw();
        return;
    }
    if (key == K_RIGHT && s_nch > 0) {
        s_ch = (s_ch + 1) % s_nch;
        dk_log("sattrackv1: ch %d", s_ch);
        draw();
        return;
    }
    if (key == K_STAR || key == K_HASH) { tune_downlink(); return; }
    if (key == K_MENU) {
        obs_from_gps();
        refresh_look();
        set_status("refreshed");
        draw();
        return;
    }
    if (key == K_1) {
        int iss = sat->cat_find("25544");
        if (iss < 0) iss = sat->cat_find("ISS");
        dk_log("sattrackv1: iss index %d", iss);
        if (iss >= 0) { set_status("ISS selected"); select_sat(iss); }
        else { set_status("ISS not in catalogue"); draw(); }
        return;
    }
}

static void on_exit(void)
{
    if (s_tuned && radio && radio->rx_off) radio->rx_off();
}

static const cec_app_cb_t CB = { .key = on_key, .exit = on_exit };

const void *dock_main(int entry)
{
    int iss;
    (void)entry;
    dk_modules();
    if (!sat || sat->h.ver < 2) {
        dk_log("sattrackv1: sat module missing");
        set_status("need sat v2+");
        s_n = 0;
        draw();
        return &CB;
    }
    dk_log("sattrackv1: start sat ver %u", (unsigned)sat->h.ver);
    obs_from_gps();
    s_n = sat->cat_open(0);
    sat->cat_file(s_file);
    dk_log("sattrackv1: cat %d file %s", s_n, s_file);
    if (s_n < 0) s_n = 0;
    s_sel = 0;
    s_top = 0;
    iss = sat->cat_find("25544");
    if (iss < 0) iss = sat->cat_find("ISS");
    if (iss >= 0) s_sel = iss;
    dk_log("sattrackv1: iss index %d", iss);
    if (s_n > 0) refresh_look();
    set_status(s_n > 0 ? (sat->h.ver >= 3 ? "v1 ready" : "satinfo needs v3") : "upload sats.tle");
    draw();
    return &CB;
}
