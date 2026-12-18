/*
 * sysinfo - battery, theme, Dock version and module count (cec/sys.h).
 */
#include "cec_sdk.h"

static uint32_t s_t;

static void draw(void)
{
    char b[48];
    cec_power_t p;
    cec_sys_t si;
    dk_sprintf(b, sizeof b, "dk %u  modules %d", dk->version, dk->mod_count());
    gfx->line(70, b, FONT16, C_BLACK, C_WHITE);

    if (sys) {
        sys->power_info(&p);
        dk_sprintf(b, sizeof b, "batt %u.%u V  %u%%  theme %u",
                   p.batt_dv / 10u, p.batt_dv % 10u, p.batt_pct, p.theme);
        gfx->line(100, b, FONT12, C_BLACK, C_GREEN);
        dk_sprintf(b, sizeof b, "CPU %u MHz  up %lu s", p.cpu_mhz, (unsigned long)p.uptime_s);
        gfx->line(120, b, FONT12, C_BLACK, C_CYAN);
        sys->sys_info(&si);
        dk_sprintf(b, sizeof b, "fw %s  hw %s", si.version, si.hw);
        gfx->line(148, b, FONT12, C_BLACK, C_WHITE);
        dk_sprintf(b, sizeof b, "GPS %u  BT %u  APRS %u  ch %u",
                   si.gps_state, si.bt_on, si.aprs_on, si.channels);
        gfx->line(168, b, FONT12, C_BLACK, C_GRAY);
        if (sys->h.ver >= 3) {
            cec_pwrmon_t pm;
            sys->pwr_mon(&pm);
            dk_sprintf(b, sizeof b, "pwr_mon state %u  %u mV", pm.state, pm.mv);
            gfx->line(196, b, FONT12, C_BLACK, C_YELLOW);
        }
        dk_log("sysinfo: batt=%u pct=%u theme=%u", p.batt_dv, p.batt_pct, p.theme);
    } else {
        gfx->line(100, "no sys module", FONT16, C_BLACK, C_RED);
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
    dk_log("sysinfo started");
    gfx->fill(20, 0, 240, 300, C_BLACK);          /* once: line() paints its own background, so draw() does not flicker */
    gfx->title("SYS INFO", 0, C_BAR);
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
    draw();
    return &CB;
}
