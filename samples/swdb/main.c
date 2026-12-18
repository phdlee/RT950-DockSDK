/*
 * SW DB (test) - browse the Manager-uploaded shortwave list on disk0:
 *   file "swlist.db" (CEC_TMP_SWLIST), layout docs/DATA_FILES.md
 * Fallback: if the file is missing, walk bcast->sw_station() (Dock built-in samples).
 *
 * UP/DOWN  move   LEFT/RIGHT  jump +-50 rows   MENU  open broadcast RX
 * 1  bcast->sw_station(sel) check   EXIT quit
 */
#include "cec_sdk.h"

#define ROWS     10
#define RAM_MAX  180
#define NLANG_MAX 24

typedef struct {
    uint16_t khz, start, end;
    uint8_t lang, days, power;
    char name[23];
} rec_t;

static struct {
    int count, nlang;
    char date[13];
    char source[25];
    char langs[NLANG_MAX][13];
    int from_disk;          /* 1 = disk0 swlist.db */
    uint16_t file_id;
    int scan_khz;           /* built-in collect */
} D;

static rec_t ram[RAM_MAX];
static uint8_t cache[128];  /* 4 records */
static int cache_base = -1;
static int s_sel, s_top;

static int u16le(const uint8_t *p) { return p[0] | (p[1] << 8); }

static int open_disk(void)
{
    cec_tmp_info_t fi;
    uint8_t h[64];
    int i, n, nl;

    if (!disk) return 0;
    D.file_id = disk->find_name("swlist.db", &fi);
    if (!D.file_id) {
        dk_log("swdb: no swlist.db on disk0");
        return 0;
    }
    if (disk->read(D.file_id, 0, h, 64) != 64) {
        dk_log("swdb: read header fail");
        return 0;
    }
    if (h[0] != 'S' || h[1] != 'W' || h[2] != 'D' || h[3] != 'B' || u16le(h + 4) != 1) {
        dk_log("swdb: bad magic");
        return 0;
    }
    n = u16le(h + 6);
    nl = u16le(h + 8);
    if (n <= 0 || n > 4080 || nl < 0 || nl > NLANG_MAX) {
        dk_log("swdb: bad counts %d %d", n, nl);
        return 0;
    }
    D.count = n;
    D.nlang = nl;
    for (i = 0; i < 12; i++) D.date[i] = (char)h[12 + i];
    D.date[12] = 0;
    for (i = 0; i < 24; i++) D.source[i] = (char)h[24 + i];
    D.source[24] = 0;
    for (i = 0; i < 12 && (uint8_t)D.date[i] == 0xFF; i++) D.date[i] = 0;
    for (i = 0; i < nl; i++) {
        uint8_t lb[12];
        int k;
        if (disk->read(D.file_id, 0x40u + (uint32_t)i * 12u, lb, 12) != 12) return 0;
        for (k = 0; k < 12; k++) D.langs[i][k] = (lb[k] && lb[k] != 0xFF) ? (char)lb[k] : 0;
        D.langs[i][12] = 0;
    }
    dk_log("swdb: disk0 %d stations %d langs %s", D.count, D.nlang, D.date);
    return 1;
}

static int get_disk(int i, rec_t *r)
{
    int b, k;
    const uint8_t *p;
    if (i < 0 || i >= D.count || !D.file_id) return 0;
    b = i & ~3;
    if (b != cache_base) {
        if (disk->read(D.file_id, 0x200u + (uint32_t)b * 32u, cache, 128) <= 0) return 0;
        cache_base = b;
    }
    p = cache + 32 * (i - b);
    r->khz = (uint16_t)u16le(p);
    r->start = (uint16_t)u16le(p + 2);
    r->end = (uint16_t)u16le(p + 4);
    r->lang = p[6];
    r->days = p[7];
    r->power = p[8];
    for (k = 0; k < 22; k++) r->name[k] = (p[10 + k] && p[10 + k] != 0xFF) ? (char)p[10 + k] : 0;
    r->name[22] = 0;
    return 1;
}

static int get(int i, rec_t *r)
{
    if (D.from_disk) return get_disk(i, r);
    if (i < 0 || i >= D.count) return 0;
    *r = ram[i];
    return 1;
}

static void scan_step(void)
{
    int n;
    for (n = 0; n < 300 && D.scan_khz; n++) {
        cec_sw_info_t s;
        int k = D.scan_khz;
        D.scan_khz = (k + 5 > 30000) ? 0 : k + 5;
        if (!bcast || !bcast->sw_station((uint16_t)k, &s) || D.count >= RAM_MAX) continue;
        if (D.count && ram[D.count - 1].khz + 5 >= k) {
            int j = 0;
            while (ram[D.count - 1].name[j] && ram[D.count - 1].name[j] == s.name[j]) j++;
            if (!ram[D.count - 1].name[j] && !s.name[j]) continue;
        }
        {
            int l = 0;
            rec_t *r = &ram[D.count];
            while (l < D.nlang) {
                int j = 0;
                while (D.langs[l][j] && D.langs[l][j] == s.lang[j]) j++;
                if (!D.langs[l][j] && !s.lang[j]) break;
                l++;
            }
            if (l == D.nlang && D.nlang < NLANG_MAX) {
                int j;
                for (j = 0; j < 12; j++) D.langs[l][j] = s.lang[j];
                D.langs[l][12] = 0;
                D.nlang++;
            }
            r->khz = (uint16_t)k;
            r->start = s.start;
            r->end = s.end;
            r->lang = (uint8_t)l;
            r->days = 0;
            r->power = 0;
            for (l = 0; l < 22; l++) r->name[l] = s.name[l];
            r->name[22] = 0;
            D.count++;
        }
    }
}

static void draw(void)
{
    char b[52];
    int row, i, y;
    rec_t r;

    gfx->clear(C_BLACK);
    gfx->status_bar();
    dk_sprintf(b, sizeof b, "%d", D.count);
    gfx->title("SW DB", b, C_BAR);

    if (D.scan_khz)
        dk_sprintf(b, sizeof b, "built-in scan %d kHz...", D.scan_khz);
    else if (D.from_disk)
        dk_sprintf(b, sizeof b, "disk0 swlist.db  %s", D.date[0] ? D.date : "");
    else
        dk_sprintf(b, sizeof b, "built-in (no swlist.db)");
    gfx->line(52, b, FONT12, C_BLACK, C_GRAY);

    if (D.count <= 0) {
        gfx->line(120, "Upload swlist.db in Manager", FONT16, C_BLACK, C_ORANGE);
        gfx->line(150, "Shortwave stations page", FONT12, C_BLACK, C_GRAY);
        return;
    }

    if (s_sel < 0) s_sel = 0;
    if (s_sel >= D.count) s_sel = D.count - 1;
    if (s_top > s_sel) s_top = s_sel;
    if (s_sel >= s_top + ROWS) s_top = s_sel - ROWS + 1;
    if (s_top < 0) s_top = 0;

    for (row = 0; row < ROWS; row++) {
        i = s_top + row;
        y = 70 + row * 18;
        if (i >= D.count || !get(i, &r)) {
            gfx->line(y, "", FONT16, C_BLACK, C_WHITE);
            continue;
        }
        dk_sprintf(b, sizeof b, "%5u %s", r.khz, r.name);
        gfx->line(y, b, FONT16, i == s_sel ? C_SEL : C_BLACK, C_WHITE);
    }

    if (get(s_sel, &r)) {
        const char *lang = (r.lang < D.nlang) ? D.langs[r.lang] : "?";
        dk_sprintf(b, sizeof b, "%s  %04u-%04u UTC  %ukW", lang, r.start, r.end, r.power);
        gfx->line(256, b, FONT12, C_BLACK, C_CYAN);
    }
    gfx->line(280, "U/D move  L/R +-50  MENU radio", FONT12, C_BLACK, C_DKGRAY);
    gfx->line(300, "1 check bcast->sw_station", FONT12, C_BLACK, C_DKGRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    rec_t r;
    if (type != EV_PRESS && type != EV_REPEAT && type != EV_ENC) return;
    if (type == EV_ENC) {
        if (D.count) {
            if (key == K_ENC_CW) s_sel = (s_sel + 1) % D.count;
            else s_sel = (s_sel + D.count - 1) % D.count;
            draw();
        }
        return;
    }
    if (key == K_EXIT) { dk->quit(); return; }
    if (!D.count || D.scan_khz) return;
    if (key == K_UP) {
        s_sel = (s_sel + D.count - 1) % D.count;
        if (get(s_sel, &r)) dk_log("swdb: sel %u %s", r.khz, r.name);
        draw();
        return;
    }
    if (key == K_DOWN) {
        s_sel = (s_sel + 1) % D.count;
        if (get(s_sel, &r)) dk_log("swdb: sel %u %s", r.khz, r.name);
        draw();
        return;
    }
    if (key == K_LEFT) {
        s_sel -= 50;
        if (s_sel < 0) s_sel = 0;
        draw();
        return;
    }
    if (key == K_RIGHT) {
        s_sel += 50;
        if (s_sel >= D.count) s_sel = D.count - 1;
        draw();
        return;
    }
    if (key == K_MENU && get(s_sel, &r)) {
        dk_log("swdb: tune %u %s", r.khz, r.name);
        dk->screen_open(CEC_SCR_RADIO, r.khz);
        return;
    }
    if (key == K_1 && get(s_sel, &r) && bcast) {
        cec_sw_info_t w;
        bool ok = bcast->sw_station(r.khz, &w);
        dk_log("swdb: bcast %u %s", r.khz, ok ? w.name : "-");
        gfx->line(256, ok ? w.name : "bcast: no entry", FONT12, C_BLACK, ok ? C_GREEN : C_RED);
    }
}

static void on_tick(void)
{
    static uint32_t t0;
    if (!D.scan_khz) return;
    scan_step();
    if (!D.scan_khz) {
        dk_log("swdb: built-in %d stations %d langs", D.count, D.nlang);
        s_sel = 0;
        s_top = 0;
        draw();
        return;
    }
    if (dk->millis() - t0 > 400u) { t0 = dk->millis(); draw(); }
}

static void on_event(uint32_t ev, uint32_t arg)
{
    (void)arg;
    if (ev == CEC_AE_RESUME) draw();
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .event = on_event };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    s_sel = s_top = 0;
    D.count = D.nlang = 0;
    D.scan_khz = 0;
    D.from_disk = open_disk();
    if (!D.from_disk) {
        D.date[0] = 'S'; D.date[1] = 'A'; D.date[2] = 'M'; D.date[3] = 'P'; D.date[4] = 'L'; D.date[5] = 'E'; D.date[6] = 0;
        D.scan_khz = 2300;
        dk_log("swdb: fallback built-in scan");
    }
    draw();
    return &CB;
}
