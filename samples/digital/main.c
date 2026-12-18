/*
 * digital - FT8 / FT4 / WSPR receive and FT8 / FT4 QSO screens for the Dock.
 *
 * One app component, three menu entries: FT8 (id 0), FT4 (id 1), WSPR (id 2); * switches between them in the app.
 * Radio:  radio->rx_tune(dial, RX_DSB) (baseband, AF open), receiver audio from audio->in_start (9600 Hz, 12 bit).
 * Engines: modules ftx (v2: waterfall rows, TX progress) and wspr (v2: waterfall rows). The waterfall memory is this
 *         app's RAM (s_wf: FT8 29920 B, FT4 13992 B, WSPR 22880 B), so everything else here has to fit in ~800 B.
 * Time:   slot clock = millis() + offset, from the GPS time (gps->utc, +80 ms receiver latency) or by hand: '0' = now is a
 *         slot start, SIDE key (setting "side") = the signals start now (slot + 0.5 s, WSPR + 1 s). LEFT / RIGHT trim
 *         100 ms. The median DT of FT8 / FT4 decodes trims the clock every slot (half of it).
 *         (The old AUTO estimator from the signal power is left out: it needs 750 B the FT8 waterfall leaves no room for.)
 * TX:     FT8 / FT4 with the firmware's QSO sequencer (ft_qso.c, compiled into the app): MENU pick a decode (UP/DOWN,
 *         MENU = answer it, EXIT = cancel), 1 call CQ (again = stop), 2..7 send TX1..TX6, 8 auto sequencing, 9 / PTT /
 *         EXIT stop transmitting. Our slots start TX at slot + 0.5 s; no capture in our own slots.
 *         QSOs are logged as 32 byte records (the old qsolog format) in the app's data area.
 * Keys:   UP / DOWN / encoder band, # clear the list, EXIT back (EXIT held = forced quit, the Dock cleans up).
 * Settings (package.json): call, grid (empty = the radio's own), ft8 / ft4 / wspr dial, TX audio Hz, auto, retries, side.
 * Layout: 0-27 title (mode, dial, UTC), 28-39 status, 40-103 waterfall (64 rows, wraps), 106-273 messages (14 x FONT12),
 *         298-310 TX line.
 * Log (tests): "digital <MODE> dial <f10>", "<MODE> slot <n> src <s> pos <ms into the slot>", "rx <text> [dt <0.1 s>]", "<MODE> decoded <n> total <t>",
 *         "<MODE> wf <rows>" every 5 s.
 */
#include "cec_sdk.h"
#include "ft_qso.h"

#define WF_Y    40
#define WF_H    64
#define MSG_Y   106
#define MSG_N   14
#define TX_Y    298
#define REC_T   28
#define GPS_LATENCY_MS 80
#define DAY_MS  86400000

enum { M_FT8 = 0, M_FT4, M_WSPR };
static const char *const MODE_NAME[3] = {"FT8", "FT4", "WSPR"};
static const char *const DIAL_KEY[3] = {"ft8_dial", "ft4_dial", "wspr_dial"};
/* band presets in 10 Hz units inside the BK4829 range (18-64 MHz needs Work Band 18-64); 27.265 / 27.255 = 11 m */
static const uint32_t BANDS_FT8[]  = {1810000, 2107400, 2491500, 2726500, 2807400, 5031300, 5032300, 14417400, 43217400};
static const uint32_t BANDS_FT4[]  = {1810400, 2114000, 2491900, 2725500, 2818000, 5031800, 14417000};
static const uint32_t BANDS_WSPR[] = {1810460, 2109460, 2492460, 2812460, 5029300, 14448900, 43230000};
static const uint32_t *const BANDS[3] = {BANDS_FT8, BANDS_FT4, BANDS_WSPR};
static const uint8_t NBANDS[3] = {9, 7, 7};

/* message list colours */
enum { CL_NONE = 0, CL_WHITE, CL_CQ, CL_ME, CL_TX, CL_INFO, CL_ERR, CL_WSPR };
static const uint16_t COLS[8] = {C_BLACK, C_WHITE, C_GREEN, C_RED, C_ORANGE, C_YELLOW, C_RED, C_GREEN};

typedef struct {               /* one line of the list: a decode (freq != 0) or a note */
    char text[REC_T];
    int8_t snr;
    uint8_t col;
    uint16_t freq;
    uint32_t slot;
} rec_t;

static struct {
    uint8_t mode, src;         /* src: 0 free running, 1 manual, 2 GPS */
    bool capturing, decoding, msgs_dirty, tx_wait, tx_drawn_busy, dial_dirty;
    int8_t pick, ndt;
    uint8_t blk_n, blk_done;
    uint16_t slot_msgs, total_msgs, overruns;
    int16_t wf_row, wf_drawn;
    int32_t off, dtc;          /* utc = local + off + dtc (ms of day) */
    int32_t dc;                /* ADC DC estimate x 256 */
    int32_t wf_noise;          /* FT8 / FT4 running row mean (0.5 dB x 16) */
    uint32_t dial[3];
    uint32_t slot, slot_ms, tx_slot;
    uint32_t blk_t, last_sec, last_status, last_msgs, last_gps, last_tx_draw, last_wf_log;
    const uint16_t *volatile blk;
    int8_t dts[12];
    char tx_text[36];
    rec_t recs[MSG_N];
} D;

/* the waterfall / work memory of the engines (the biggest user is FT8) */
static uint8_t s_wf[29920] __attribute__((aligned(8)));

/* module tables (only the ones used, so the app keeps its RAM: no dk_modules()) */
static void mods(void)
{
    gfx = DK_MOD(cec_gfx_t, CEC_MOD_GFX, 1);
    keys = DK_MOD(cec_key_t, CEC_MOD_KEY, 1);
    radio = DK_MOD(cec_radio_t, CEC_MOD_RADIO, 1);
    audio = DK_MOD(cec_audio_t, CEC_MOD_AUDIO, 1);
    gps = DK_MOD(cec_gps_mod_t, CEC_MOD_GPS, 1);
    ftx = DK_MOD(cec_ftx_t, CEC_MOD_FTX, 2);
    wspr = DK_MOD(cec_wspr_t, CEC_MOD_WSPR, 2);
}

/* ---------------- clock ---------------- */
static uint32_t utc_ms(uint32_t local)
{
    int64_t v = (int64_t)local + D.off + D.dtc;
    v %= DAY_MS; if (v < 0) v += DAY_MS;
    return (uint32_t)v;
}

static void gps_sync(void)
{
    uint32_t now = dk->millis();
    if ((uint32_t)(now - D.last_gps) < 1000u) return;
    D.last_gps = now;
    cec_utc_t u;
    if (!gps->utc(&u)) return;
    now = dk->millis();
    D.off = (int32_t)(u.ms_of_day + GPS_LATENCY_MS) - (int32_t)now;
    if (D.src != 2) { D.dtc = 0; D.src = 2; }
}

/* manual: 'now' is lead_ms after a slot start */
static void manual_sync(uint32_t lead_ms)
{
    uint32_t u = (utc_ms(dk->millis()) + DAY_MS - lead_ms) % DAY_MS;
    uint32_t r = (u + D.slot_ms / 2u) / D.slot_ms * D.slot_ms;
    D.off += (int32_t)r - (int32_t)u;
    D.dtc = 0;
    D.src = 1;
    D.slot = 0xFFFFFFFFu;
}

/* ---------------- message list ---------------- */
static void push_rec(const char *t, uint8_t col, int8_t snr, uint16_t freq, uint32_t slot)
{
    memmove(&D.recs[0], &D.recs[1], sizeof D.recs[0] * (MSG_N - 1));
    rec_t *r = &D.recs[MSG_N - 1];
    strncpy(r->text, t, REC_T - 1); r->text[REC_T - 1] = 0;
    r->col = col; r->snr = snr; r->freq = freq; r->slot = slot;
    if (D.pick > 0) D.pick--; else if (D.pick == 0) D.pick = -1;
    D.msgs_dirty = true;
}
static void note(const char *t, uint8_t col) { push_rec(t, col, 0, 0, 0); }

static void draw_msgs(void)
{
    char b[48];
    for (int i = 0; i < MSG_N; i++) {
        const rec_t *r = &D.recs[i];
        if (!r->col) b[0] = 0;
        else if (!r->freq) dk_sprintf(b, sizeof b, "%s", r->text);
        else if (r->col == CL_WSPR) {
            uint32_t u = r->slot * 120u;
            dk_sprintf(b, sizeof b, "%02u%02u %+3d %4u %s", (unsigned)(u / 3600u % 24u), (unsigned)(u / 60u % 60u), r->snr, r->freq, r->text);
        } else {
            uint32_t sec = (uint32_t)((uint64_t)r->slot * D.slot_ms / 1000u % 60u);
            dk_sprintf(b, sizeof b, "%02u %+3d %4u %s", (unsigned)sec, r->snr, r->freq, r->text);
        }
        bool sel = i == D.pick;
        gfx->line(MSG_Y + i * 12, b, FONT12, sel ? C_SEL : C_BLACK, sel ? C_WHITE : COLS[r->col & 7]);
    }
}

/* ---------------- drawing ---------------- */
static uint16_t heat(int q)          /* 0..15 -> black, blue, cyan, yellow, white */
{
    static const uint16_t P[16] = {0x0000, 0x0006, 0x000C, 0x0013, 0x0019, 0x01DF, 0x03DF, 0x05FF,
                                   0x07FB, 0x07F0, 0x5FE0, 0xBFE0, 0xFFE0, 0xFEA0, 0xFF6F, 0xFFFF};
    return P[q < 0 ? 0 : q > 15 ? 15 : q];
}

static void draw_wf_row(const uint8_t *row, int nbins, bool four_bit)
{
    uint16_t px[240];
    if (four_bit) {
        for (int x = 0; x < 240; x++) { int v = row[x * nbins / 240] - 2; px[x] = heat(v > 0 ? v * 2 : 0); }
    } else {
        int32_t sum = 0;
        for (int b = 0; b < nbins; b++) sum += row[b];
        int32_t mean16 = sum * 16 / nbins;
        D.wf_noise = D.wf_noise ? D.wf_noise + (mean16 - D.wf_noise) / 8 : mean16;
        int noise = (int)(D.wf_noise / 16);
        for (int x = 0; x < 240; x++) {
            int b0 = x * nbins / 240, b1 = (x + 1) * nbins / 240, m = 0;
            for (int b = b0; b <= b1 && b < nbins; b++) if (row[b] > m) m = row[b];
            px[x] = heat((m - noise) / 3);
        }
    }
    gfx->lcd_window(0, WF_Y + D.wf_row, 240, WF_Y + D.wf_row + 1);
    gfx->lcd_push(px, 240);
    D.wf_row = (int16_t)((D.wf_row + 1) % WF_H);
    gfx->lcd_window(0, WF_Y + D.wf_row, 240, WF_Y + D.wf_row + 1);   /* cursor line */
    gfx->lcd_push_color(C_RED, 240);
}

static void draw_title(void)
{
    char f[16], t[12];
    uint32_t k = D.dial[D.mode];
    dk_sprintf(f, sizeof f, "%lu.%03lu", (unsigned long)(k / 100000u), (unsigned long)(k / 100u % 1000u));
    uint32_t u = utc_ms(dk->millis()) / 1000u;
    if (D.src == 2) dk_sprintf(t, sizeof t, "%02lu:%02lu:%02lu", (unsigned long)(u / 3600u), (unsigned long)(u / 60u % 60u), (unsigned long)(u % 60u));
    else dk_sprintf(t, sizeof t, "--:--:%02lu", (unsigned long)(u % 60u));
    gfx->fill(0, 0, 240, 28, C_BAR);
    gfx->text(2, 4, MODE_NAME[D.mode], FONT24, C_BAR, C_YELLOW);
    gfx->text(6, 70, f, FONT16, C_BAR, C_WHITE);
    gfx->text(6, 160, t, FONT16, C_BAR, D.src == 2 ? C_GREEN : D.src == 1 ? C_YELLOW : C_ORANGE);
}

static void draw_status(void)
{
    char b[48];
    uint32_t pos = utc_ms(dk->millis()) % D.slot_ms;
    const char *st = D.decoding ? "DEC" : D.capturing ? "RX " : "-- ";
    int32_t dtc = D.dtc / 100;
    dk_sprintf(b, sizeof b, "%s %3lus %s DT%+ld.%ld msg %d/%d", st, (unsigned long)(pos / 1000u),
               D.src == 2 ? "GPS" : D.src == 1 ? "MAN" : "SYNC", (long)(dtc / 10), (long)(dtc < 0 ? -dtc % 10 : dtc % 10),
               D.slot_msgs, D.total_msgs);
    gfx->canvas_open(0, 240, 28, 40, C_BLACK);
    gfx->fill(38, 0, (int)(pos * 240u / D.slot_ms), 2, D.decoding ? C_ORANGE : C_GREEN);
    gfx->text(28, 2, b, FONT12, C_BLACK, C_WHITE);
    gfx->canvas_flush();
}

static void draw_tx(void)
{
    char b[48];
    if (D.mode == M_WSPR) { gfx->line(TX_Y, "UP/DN band * mode 0 sync # clear", FONT12, C_BLACK, C_DKGRAY); return; }
    bool busy = ftx->tx_busy();
    if (busy) dk_sprintf(b, sizeof b, "TX%u %s %u%%", g_qso.tx_n, D.tx_text, ftx->tx_progress());
    else if (g_qso.tx_on) dk_sprintf(b, sizeof b, "%s>%u %s", g_qso.autoseq ? "A" : "M", g_qso.tx_n, g_qso.tx_msg);
    else dk_sprintf(b, sizeof b, "%s %s %uHz 1CQ MENU pick", g_qso.autoseq ? "AUTO" : "MAN", qso_state_name(), g_qso.audio);
    gfx->line(TX_Y, b, FONT12, busy ? C_RED : C_BLACK, busy ? C_WHITE : g_qso.tx_on ? C_YELLOW : C_DKGRAY);
    D.tx_drawn_busy = busy;
}

static void draw_all(void)
{
    gfx->clear(C_BLACK);
    draw_title();
    draw_status();
    gfx->hline(WF_Y + WF_H + 1, 0, 240, C_DKGRAY);
    draw_msgs();
    draw_tx();
}

/* ---------------- settings / station ---------------- */
static void station_update(void)
{
    char c[12], g[6];
    dk_cfg_str("call", c, sizeof c);
    if (!c[0]) { const char *m = gps->my_call(); strncpy(c, m ? m : "", sizeof c - 1); c[sizeof c - 1] = 0; }
    dk_cfg_str("grid", g, sizeof g);
    if (!g[0] && !gps->my_grid(g)) g[0] = 0;
    g[4] = 0;
    for (char *p = c; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
    if (g[0] >= 'a' && g[0] <= 'r') g[0] = (char)(g[0] - 32);
    if (g[1] >= 'a' && g[1] <= 'r') g[1] = (char)(g[1] - 32);
    qso_set_station(c, g);
}

static void read_cfg(void)
{
    for (int m = 0; m < 3; m++) D.dial[m] = (uint32_t)dk_cfg(DIAL_KEY[m], (int32_t)BANDS[m][0]);
    if (!g_qso.my[0] || !g_qso.audio)
        qso_init("", "", (uint16_t)dk_cfg("audio", 1500), dk_cfg("auto", 1) != 0, (uint8_t)dk_cfg("retries", 4));
    else { g_qso.autoseq = dk_cfg("auto", 1) != 0; g_qso.max_tries = (uint8_t)dk_cfg("retries", 4); }
    station_update();
}

/* ---------------- engines ---------------- */
static int proto_now(void) { return D.mode == M_FT4 ? FTX_FT4 : FTX_FT8; }

static bool tx_decide(uint32_t slot);
static void new_slot(uint32_t slot)
{
    D.decoding = false;
    D.slot = slot;
    D.capturing = !tx_decide(slot);
    D.slot_msgs = 0;
    D.ndt = 0;
    if (D.mode == M_WSPR) wspr->slot_start(); else ftx->slot_start();
    D.wf_drawn = 0;
    dk_log("%s slot %lu src %d pos %lu%s", MODE_NAME[D.mode], (unsigned long)slot, D.src,
           (unsigned long)(utc_ms(dk->millis()) % D.slot_ms), D.capturing ? "" : " tx");
}

static void feed(const int16_t *x, int n, uint32_t local0)
{
    uint32_t slot = utc_ms(local0) / D.slot_ms;
    if (slot != D.slot) new_slot(slot);
    if (D.capturing && !D.decoding) { if (D.mode == M_WSPR) wspr->push(x, n); else ftx->push(x, n); }
}

static void process_block(const uint16_t *raw, uint32_t t_end)
{
    int16_t pcm[256];
    for (int c = 0; c < 2048; c += 256) {
        for (int i = 0; i < 256; i++) {
            int32_t v = (int32_t)(raw[c + i] & 0xFFFu) << 8;
            D.dc += (v - D.dc) >> 10;
            int32_t s = ((v - D.dc) >> 8) * 16;
            pcm[i] = (int16_t)(s > 32767 ? 32767 : s < -32768 ? -32768 : s);
        }
        feed(pcm, 256, t_end - (uint32_t)((2048 - c) * 1000 / 9600));
    }
}

static void ain_cb(const uint16_t *s, int n)        /* interrupt: remember the block only */
{
    (void)n;
    D.blk = s; D.blk_t = dk->millis(); D.blk_n++;
}

static void engine_begin(void)
{
    if (D.mode == M_WSPR) { ftx->end(); wspr->begin(s_wf, CEC_WSPR_MEM); D.slot_ms = 120000u; }
    else {
        wspr->end();
        int proto = proto_now();
        if (!ftx->begin(proto, s_wf, ftx->wf_bytes(proto))) dk_log("ftx begin failed");
        ftx->hash_clear();
        D.slot_ms = D.mode == M_FT4 ? 7500u : 15000u;
    }
    D.slot = 0xFFFFFFFFu; D.capturing = false; D.decoding = false;
    D.wf_noise = 0;
}

static void tune(void)
{
    radio->rx_tune(D.dial[D.mode], RX_DSB);
    D.slot = 0xFFFFFFFFu; D.capturing = false;
}

/* ---------------- transmit ---------------- */
static bool tx_decide(uint32_t slot)
{
    D.tx_wait = false;
    if (D.mode == M_WSPR || D.src == 0 || ftx->tx_busy()) return false;     /* never transmit without a slot clock */
    char m[36];
    uint8_t tones[105];
    if (!qso_tx_due(slot, m)) return false;
    if (!ftx->make_tones(proto_now(), m, tones)) { note("TX: message not encodable", CL_ERR); qso_halt(); return false; }
    strncpy(D.tx_text, m, sizeof D.tx_text - 1);
    D.tx_slot = slot;
    D.tx_wait = true;
    return true;
}

static void log_qso(const char *dx, const char *gr, int8_t s, int8_t r)
{
    struct __attribute__((packed)) {
        uint8_t tag, mode; char call[12]; char grid[4]; uint32_t f10, utc_s; uint8_t day, mon, year; int8_t sent, rcvd; uint8_t audio_hz_div10;
    } q;
    _Static_assert(sizeof q == 32, "qso record");
    memset(&q, 0, sizeof q);
    q.tag = 'Q'; q.mode = D.mode; strncpy(q.call, dx, sizeof q.call); memcpy(q.grid, gr, 4);
    q.f10 = D.dial[D.mode];
    q.utc_s = 0xFFFFFFFFu;
    cec_utc_t u;
    if (D.src == 2 && gps->utc(&u)) { q.utc_s = u.ms_of_day / 1000u; q.day = u.day; q.mon = u.mon; q.year = u.year; }
    q.sent = s; q.rcvd = r; q.audio_hz_div10 = (uint8_t)(g_qso.audio / 10u > 255u ? 255u : g_qso.audio / 10u);
    /* append: first free record (tag 0xFF) of the data area */
    uint32_t size = dk->data_size(), off;
    bool ok = false;
    for (off = 0; off + 32u <= size; off += 32u) {
        uint8_t t = 0;
        if (!dk->data_read(off, &t, 1)) break;
        if (t == 0xFF) { ok = dk->data_write(off, &q, 32); break; }
    }
    char b[48];
    dk_sprintf(b, sizeof b, "QSO %s %s %+d/%+d %s", dx, gr, s, r, ok ? "logged" : "LOG FULL");
    note(b, CL_INFO);
    dk_log("%s", b);
}

static void tx_task(void)
{
    if (D.tx_wait) {
        uint32_t u = utc_ms(dk->millis());
        uint32_t slot = u / D.slot_ms, pos = u % D.slot_ms;
        if (slot != D.tx_slot) D.tx_wait = false;                     /* clock moved: skip this one */
        else if (pos >= 500u) {
            uint8_t tones[105];
            D.tx_wait = false;
            if (!ftx->make_tones(proto_now(), D.tx_text, tones) || !ftx->tx_start(proto_now(), tones, D.dial[D.mode], g_qso.audio)) {
                note("TX refused (band / permission)", CL_ERR); qso_halt();
            } else {
                char b[48];
                dk_sprintf(b, sizeof b, "%02lu TX %s", (unsigned long)(slot * (D.slot_ms / 1000u) % 60u), D.tx_text);
                note(b, CL_TX);
                dk_log("tx %s", D.tx_text);
            }
        }
    }
    char dx[12], gr[5]; int8_t s, r;
    if (qso_take_log(dx, gr, &s, &r)) log_qso(dx, gr, s, r);
    uint32_t now = dk->millis();
    bool busy = ftx->tx_busy();
    if (busy != D.tx_drawn_busy || (busy && (uint32_t)(now - D.last_tx_draw) >= 500u)) { D.last_tx_draw = now; draw_tx(); }
}

/* armed in the first 2 s of one of our slots: transmit in this slot (late start, like WSJT-X) */
static void tx_try_now(void)
{
    if (ftx->tx_busy() || D.tx_wait || D.slot == 0xFFFFFFFFu) return;
    uint32_t u = utc_ms(dk->millis());
    if (u / D.slot_ms != D.slot || u % D.slot_ms > 2000u) return;
    if (tx_decide(D.slot)) D.capturing = false;
}

static void tx_stop(void)
{
    if (D.mode != M_WSPR) ftx->tx_abort();
    qso_halt();
    D.tx_wait = false;
}
static bool tx_active(void) { return D.mode != M_WSPR && (ftx->tx_busy() || g_qso.tx_on || D.tx_wait); }

/* ---------------- keys ---------------- */
static void pick_move(int d)
{
    int i = D.pick;
    for (int k = 0; k < MSG_N; k++) {
        i += d;
        if (i < 0 || i >= MSG_N) return;
        if (D.recs[i].freq && D.recs[i].col != CL_WSPR) { D.pick = (int8_t)i; draw_msgs(); return; }
    }
}

static bool ft_key(uint8_t type, uint8_t key)       /* FT8 / FT4 transmit keys; true = handled */
{
    if (D.mode == M_WSPR) return false;
    if (D.pick >= 0) {
        if (type == EV_ENC) { pick_move(key == K_ENC_CW ? 1 : -1); return true; }
        if (type != EV_PRESS && type != EV_REPEAT) return true;
        if (key == K_UP) { pick_move(-1); return true; }
        if (key == K_DOWN) { pick_move(1); return true; }
        if (key == K_EXIT) { D.pick = -1; draw_msgs(); return true; }
        if (key == K_MENU) {
            const rec_t *p = &D.recs[D.pick];
            ft_msg_t m;
            memset(&m, 0, sizeof m);
            strncpy(m.text, p->text, sizeof m.text - 1); m.snr = p->snr; m.freq = p->freq; m.slot = p->slot;
            D.pick = -1; draw_msgs();
            station_update();
            if (!g_qso.my[0]) { note("Set your call sign (settings)", CL_ERR); return true; }
            if (!dk_cfg("hold", 0)) g_qso.audio = m.freq;
            if (qso_answer(&m)) {
                char b[48]; dk_sprintf(b, sizeof b, "-> %s (%s)", g_qso.dx, g_qso.tx_msg); note(b, CL_INFO); tx_try_now();
            }
            draw_tx();
            return true;
        }
        return true;
    }
    if (type == EV_PRESS && key == K_PTT) { if (tx_active()) { tx_stop(); draw_tx(); } return true; }
    if (type != EV_PRESS) return false;
    int d = keys->digit(key);
    if (key == K_MENU) { D.pick = MSG_N; pick_move(-1); if (D.pick >= MSG_N) D.pick = -1; return true; }   /* newest decode */
    if (d == 1) {
        station_update();
        if (g_qso.state == Q_CQ && g_qso.tx_on) qso_halt();
        else if (!g_qso.my[0]) note("Set your call sign (settings)", CL_ERR);
        else qso_cq(D.slot + 1u);
        draw_tx(); return true;
    }
    if (d >= 2 && d <= 7) { station_update(); qso_manual(d - 1, D.slot + 1u); tx_try_now(); draw_tx(); return true; }
    if (d == 8) { g_qso.autoseq = !g_qso.autoseq; draw_tx(); return true; }
    if (d == 9 || (key == K_EXIT && tx_active())) { tx_stop(); draw_tx(); return true; }
    return false;
}

static void band_step(int dir)
{
    const uint32_t *b = BANDS[D.mode];
    int n = NBANDS[D.mode];
    uint32_t cur = D.dial[D.mode], f = b[dir > 0 ? 0 : n - 1];
    if (dir > 0) { for (int i = 0; i < n; i++) if (b[i] > cur) { f = b[i]; break; } }
    else { for (int i = n - 1; i >= 0; i--) if (b[i] < cur) { f = b[i]; break; } }
    tx_stop();
    D.dial[D.mode] = f;
    D.dial_dirty = true;
    tune();
    draw_title();
    dk_log("%s dial %lu", MODE_NAME[D.mode], (unsigned long)f);
}

static void set_mode(int m)
{
    tx_stop();
    D.mode = (uint8_t)(m % 3);
    engine_begin();
    tune();
    draw_all();
    dk_log("digital %s dial %lu", MODE_NAME[D.mode], (unsigned long)D.dial[D.mode]);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (ft_key(type, key)) return;
    if (type == EV_ENC) { band_step(key == K_ENC_CW ? 1 : -1); return; }
    if (type != EV_PRESS) return;
    switch (key) {
    case K_UP: band_step(1); return;
    case K_DOWN: band_step(-1); return;
    case K_STAR: set_mode(D.mode + 1); return;
    case K_0: manual_sync(0); draw_title(); return;
    case K_SIDE_A: case K_SIDE_B:
        if ((key == K_SIDE_B) == (dk_cfg("side", 1) == 1)) { manual_sync(D.mode == M_WSPR ? 1000u : 500u); draw_title(); }
        return;
    case K_LEFT: D.dtc -= 100; return;
    case K_RIGHT: D.dtc += 100; return;
    case K_HASH: memset(D.recs, 0, sizeof D.recs); D.total_msgs = 0; D.pick = -1; D.msgs_dirty = true; return;
    case K_EXIT: dk->quit(); return;
    default: return;
    }
}

/* ---------------- main loop ---------------- */
static void finish_decode(void)
{
    D.decoding = false;
    D.capturing = false;
    if (D.mode != M_WSPR && D.ndt >= 2) {               /* auto DT: half of the median per slot */
        for (int i = 1; i < D.ndt; i++) for (int j = i; j > 0 && D.dts[j] < D.dts[j - 1]; j--) { int8_t t = D.dts[j]; D.dts[j] = D.dts[j - 1]; D.dts[j - 1] = t; }
        int med = D.dts[D.ndt / 2];
        if (med >= 2 || med <= -2) D.dtc -= med * 50;
    }
    dk_log("%s decoded %d total %d cand %d", MODE_NAME[D.mode], D.slot_msgs, D.total_msgs,
           D.mode == M_WSPR ? wspr->candidates() : ftx->candidates());
}

static void decode_some(void)
{
    uint32_t t0 = dk->millis();
    do {
        int got = 0;
        bool more;
        if (D.mode == M_WSPR) {
            cec_wspr_line_t l;
            more = wspr->decode_step(&l, &got);
            if (got) { push_rec(l.text, CL_WSPR, l.snr, l.freq, D.slot); dk_log("rx %s", l.text); }
        } else {
            cec_ftx_line_t l;
            more = ftx->decode_step(&l, &got);
            if (got) {
                ft_msg_t r;
                memset(&r, 0, sizeof r);
                strncpy(r.text, l.text, sizeof r.text - 1); r.snr = l.snr; r.freq = l.freq; r.slot = D.slot;
                bool me = qso_for_me(l.text);
                push_rec(l.text, me ? CL_ME : !strncmp(l.text, "CQ ", 3) ? CL_CQ : CL_WHITE, l.snr, l.freq, D.slot);
                qso_rx(&r);
                if (me) draw_tx();
                if (D.ndt < (int)sizeof D.dts) D.dts[D.ndt++] = l.dt10;
                dk_log("rx %s dt %d", l.text, l.dt10);
            }
        }
        if (got) { D.slot_msgs++; D.total_msgs++; }
        if (!more) { finish_decode(); break; }
    } while ((uint32_t)(dk->millis() - t0) < 15u);
}

static void on_tick(void)
{
    if (D.mode != M_WSPR) tx_task();
    gps_sync();
    /* audio */
    if (D.blk_n != D.blk_done) {
        uint8_t n = D.blk_n;
        if ((uint8_t)(n - D.blk_done) > 1 && D.capturing && !D.decoding) D.overruns++;
        D.blk_done = n;
        process_block(D.blk, D.blk_t);
    }
    /* capture complete -> decode */
    bool full = D.mode == M_WSPR ? wspr->full() : ftx->full();
    if (D.capturing && !D.decoding && full) {
        D.decoding = true;
        if (D.mode == M_WSPR) wspr->decode_start(); else ftx->decode_start();
    }
    if (D.decoding) decode_some();
    /* waterfall */
    int rows;
    if (D.mode == M_WSPR) {
        uint8_t tmp[CEC_WSPR_NBIN];
        rows = wspr->steps();
        while (D.wf_drawn < rows) { const uint8_t *r = wspr->row(D.wf_drawn++, tmp); if (r) draw_wf_row(r, CEC_WSPR_NBIN, true); }
    } else {
        int nb = 0; ftx->last_row(&nb);
        rows = ftx->blocks();
        while (D.wf_drawn < rows) { const uint8_t *r = ftx->row(D.wf_drawn++); if (r && nb) draw_wf_row(r, nb, false); }
    }
    /* title clock / status / list */
    uint32_t now = dk->millis();
    if ((uint32_t)(now - D.last_wf_log) >= 5000u) {
        D.last_wf_log = now;
        dk_log("%s wf %d ovr %u", MODE_NAME[D.mode], rows, D.overruns);
    }
    if ((uint32_t)(now - D.last_status) >= 250u) { D.last_status = now; draw_status(); }
    uint32_t sec = utc_ms(now) / 1000u;
    if (sec != D.last_sec) { D.last_sec = sec; draw_title(); }
    if (D.msgs_dirty && ((uint32_t)(now - D.last_msgs) >= 300u || !D.decoding)) { D.msgs_dirty = false; D.last_msgs = now; draw_msgs(); }
}

static void on_exit(void)
{
    tx_stop();
    audio->in_stop();
    ftx->end(); wspr->end();
    radio->rx_off();
    if (D.dial_dirty) {                                  /* keep the last band per mode (one sector write) */
        for (int m = 0; m < 3; m++) { int i = dk->cfg_find(DIAL_KEY[m]); if (i >= 0 && dk->cfg_get(i) != (int32_t)D.dial[m]) dk->cfg_set(i, (int32_t)D.dial[m]); }
    }
    dk_log("digital bye");
}

static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_CFG) {
        uint32_t f = D.dial[D.mode];
        read_cfg();
        if (D.dial[D.mode] != f) tune();
    }
    draw_all();
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .exit = on_exit, .event = on_event };

static void old_key(uint8_t type, uint8_t key) { if (type == EV_PRESS && key == K_EXIT) dk->quit(); }
static const cec_app_cb_t CB_OLD = { .key = old_key };          /* a Dock without the modules: message, EXIT */

const void *dock_main(int entry)
{
    mods();
    if (!gfx || !keys || !radio || !audio || !gps || !ftx || !wspr) {
        dk_log("digital: this Dock has no ftx / wspr v2");
        if (gfx) { gfx->clear(C_BLACK); gfx->text_c(150, "Dock too old (ftx/wspr v2)", FONT16, C_BLACK, C_RED); }
        return &CB_OLD;
    }
    memset(&D, 0, sizeof D);
    D.pick = -1;
    D.dc = 0x5BE << 8;
    read_cfg();
    D.mode = (uint8_t)(entry % 3);
    engine_begin();
    tune();
    D.blk_done = D.blk_n;
    audio->in_start(ain_cb);
    draw_all();
    dk_log("digital %s dial %lu call %s grid %s", MODE_NAME[D.mode], (unsigned long)D.dial[D.mode], g_qso.my, g_qso.grid);
    return &CB;
}
