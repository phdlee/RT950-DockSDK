/* PC unit test of cecscan: a simulated world of signals (frequency, on at, off at) and a loop that ticks every millisecond like a radio would */
#include <stdio.h>
#include <string.h>
#include "../cecscan.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: " __VA_ARGS__); printf("\n"); } else { printf("  ok:   " __VA_ARGS__); printf("\n"); } } while (0)

typedef struct { uint32_t f, on, off; } sig_t;
static sig_t sigs[8]; static int nsig;
static int sq_at(uint32_t f, uint32_t t) { for (int i = 0; i < nsig; i++) if (sigs[i].f == f && t >= sigs[i].on && t < sigs[i].off) return 1; return 0; }

typedef struct { uint32_t t, f; } hit_t;
static hit_t hits[64]; static int nh, retunes, wraps, resumed;
static uint32_t tuned_at;
static void run(cec_scan_t *s, uint32_t ms, void (*act)(cec_scan_t *, uint32_t))
{
    nh = retunes = wraps = resumed = 0;
    for (uint32_t t = 0; t < ms; t++) {
        if (act) act(s, t);
        int ev = cec_scan_tick(s, t, sq_at(cec_scan_freq(s), t) && 1);
        if (ev & CEC_SCAN_RETUNE) { retunes++; tuned_at = t; }
        if (ev & CEC_SCAN_HIT && nh < 64) { hits[nh].t = t; hits[nh].f = cec_scan_freq(s); nh++; }
        if (ev & CEC_SCAN_WRAPPED) wraps++;
        if (ev & CEC_SCAN_RESUMED) resumed++;
    }
}

static const cec_scan_ch_t L[] = { {14500000, 0}, {14512500, 0}, {14525000, CEC_SCAN_SKIP}, {14537500, 0}, {14550000, CEC_SCAN_PRIORITY}, {14562500, 0} };

static void act_skip_first(cec_scan_t *s, uint32_t t) { static int done; if (t == 0) done = 0; if (!done && s->state == CEC_SCAN_HOLDING && t > 600) { cec_scan_skip(s); done = 1; } }
static void act_pause(cec_scan_t *s, uint32_t t) { if (t == 100) cec_scan_pause(s); if (t == 400) cec_scan_resume(s, t); }
static void act_hold_resume(cec_scan_t *s, uint32_t t) { if (t == 2000) cec_scan_resume(s, t); }

int main(void)
{
    cec_scan_cfg_t cfg = CEC_SCAN_CFG_DEFAULT; cfg.settle_ms = 20; cfg.hang_ms = 300;
    cec_scan_t s;

    /* list: two signals, one on a skipped entry, carrier resume */
    nsig = 0; sigs[nsig++] = (sig_t){ 14537500, 0, 100000 }; sigs[nsig++] = (sig_t){ 14525000, 0, 100000 };
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 600, 0);
    CHECK(nh == 1 && hits[0].f == 14537500, "finds the signal at 145.375 and ignores the skipped entry (hits %d, f %lu)", nh, nh ? (unsigned long)hits[0].f : 0ul);
    CHECK(hits[0].t >= 60 && hits[0].t < 160, "stop time ~ entries x (settle + 1) = %lu ms", (unsigned long)hits[0].t);
    CHECK(s.state == CEC_SCAN_HOLDING, "holding while the carrier is there");

    /* carrier gone: resumes after hang_ms */
    nsig = 0; sigs[nsig++] = (sig_t){ 14537500, 0, 700 };
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 2000, 0);
    CHECK(nh == 1 && resumed == 1 && s.state == CEC_SCAN_SCANNING, "carrier rule: resumed once after the carrier left (resumed %d)", resumed);
    CHECK(wraps >= 3, "wraps around the list (%d)", wraps);

    /* hold rule: stays until resume() */
    cfg.resume = CEC_SCAN_RESUME_HOLD; nsig = 0; sigs[nsig++] = (sig_t){ 14537500, 0, 500 };
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 1900, 0);
    CHECK(s.state == CEC_SCAN_HOLDING && resumed == 0, "hold rule: still holding after the carrier left");
    run(&s, 2100, act_hold_resume);
    CHECK(resumed == 1, "hold rule: resume() lets it go on");

    /* time rule */
    cfg.resume = CEC_SCAN_RESUME_TIME; cfg.dwell_ms = 400; nsig = 0; sigs[nsig++] = (sig_t){ 14537500, 0, 1000000 };
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 3000, 0);
    CHECK(nh >= 4 && hits[1].t - hits[0].t >= 400 && hits[1].t - hits[0].t < 800, "time rule: leaves after dwell although the carrier stays, comes back each round (hits %d, gap %lu)", nh, nh > 1 ? (unsigned long)(hits[1].t - hits[0].t) : 0ul);

    /* lockout of the current frequency */
    cfg.resume = CEC_SCAN_RESUME_CARRIER; nsig = 0; sigs[nsig++] = (sig_t){ 14537500, 0, 1000000 }; sigs[nsig++] = (sig_t){ 14562500, 0, 1000000 };
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 1500, act_skip_first);
    CHECK(s.nlocked == 1 && s.locked[0] == 14537500, "skip() locks out the frequency");
    CHECK(nh >= 2 && hits[nh - 1].f == 14562500, "after the lockout the next signal is found (last hit %lu)", (unsigned long)hits[nh - 1].f);

    /* pause */
    nsig = 0;
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 90, 0); int r1 = retunes; run(&s, 300, act_pause);
    CHECK(retunes < r1 + 12, "pause stops the tuning (retunes after: %d)", retunes);

    /* priority visits: signal only on the priority channel, holding on another channel */
    cfg.prio_interval_ms = 500; cfg.resume = CEC_SCAN_RESUME_CARRIER; nsig = 0; sigs[nsig++] = (sig_t){ 14550000, 1000, 1400 }; sigs[nsig++] = (sig_t){ 14500000, 0, 100000 };
    cec_scan_init_list(&s, L, 6, &cfg);
    run(&s, 3000, 0);
    int prio_hit = 0; for (int i = 0; i < nh; i++) if (hits[i].f == 14550000) prio_hit++;
    CHECK(prio_hit >= 1, "the priority channel is visited and found while the scan has other entries (priority hits %d, all hits %d)", prio_hit, nh);

    /* range */
    cfg.prio_interval_ms = 0; nsig = 0; sigs[nsig++] = (sig_t){ 14501250 + 5 * 1250, 0, 1000000 };
    cec_scan_init_range(&s, 14500000, 14510000, 1250, &cfg);
    CHECK(cec_scan_count(&s) == 9, "range 145.000 - 145.100 step 12.5 kHz = 9 steps (%lu)", (unsigned long)cec_scan_count(&s));
    run(&s, 800, 0);
    CHECK(nh == 1 && hits[0].f == 14501250 + 5 * 1250, "range scan finds 145.0.. + 6 steps (%lu)", nh ? (unsigned long)hits[0].f : 0ul);

    /* direction down + step */
    nsig = 0; cec_scan_init_range(&s, 14500000, 14510000, 2500, &cfg); cec_scan_set_dir(&s, -1);
    run(&s, 100, 0);
    CHECK(cec_scan_freq(&s) < 14510000, "scanning down starts below the top (%lu)", (unsigned long)cec_scan_freq(&s));
    uint32_t f0 = cec_scan_freq(&s); cec_scan_step(&s, 1); cec_scan_tick(&s, 5000, 0);
    CHECK(cec_scan_freq(&s) == f0 + 2500, "manual step +1 goes one entry up (%lu -> %lu)", (unsigned long)f0, (unsigned long)cec_scan_freq(&s));

    /* all entries skipped: no crash, no tuning */
    static const cec_scan_ch_t Z[] = { {10000000, CEC_SCAN_SKIP}, {10012500, CEC_SCAN_SKIP} };
    cec_scan_init_list(&s, Z, 2, &cfg); int ev = 0; for (uint32_t t = 0; t < 200; t++) ev |= cec_scan_tick(&s, t, 0);
    CHECK(!(ev & CEC_SCAN_HIT), "a list of only skipped entries never reports a hit");
    /* 32 bit time wrap */
    nsig = 0; sigs[nsig++] = (sig_t){ 14537500, 0, 0xFFFFFFFFu };
    cec_scan_init_list(&s, L, 6, &cfg); uint32_t base = 0xFFFFFF00u; int hit = 0;
    for (uint32_t t = 0; t < 400; t++) { uint32_t now = base + t; int e = cec_scan_tick(&s, now, cec_scan_freq(&s) == 14537500 ); if (e & CEC_SCAN_RETUNE) tuned_at = now; if (e & CEC_SCAN_HIT) hit++; }
    CHECK(hit >= 1, "works across the wrap of the 32 bit millisecond counter");
    printf(fails ? "== %d FAILED\n" : "== ALL PASSED\n", fails);
    return fails != 0;
}
