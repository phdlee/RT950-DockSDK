/* sstv_host.c - PC test of the SSTV module engine (src/modules/sstv): decode a WAV, or encode -> decode round trip.
 *
 *   D=../../../../CECRT950ProBase/src/modules/sstv; gcc -O2 -I$D sstv_host.c $D/sstv_{modes,rx,tx}.c -o sstv_host
 *   sstv_host rx in.wav out.ppm          decode (AUTO), write the picture, print the bar check
 *   sstv_host tx <mode 1..33> out.ppm    encode the test pattern with the module's encoder, decode it again
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sstv_modes.h"
#include "sstv_rx.h"
#include "sstv_tx.h"

static uint8_t g_mem[SSTV_RX_MEM * 4], g_tx[SSTV_TX_MEM * 2];   /* 8 line sets; 4 TX lines (PD 50 / 90) */
static uint8_t g_img[320][320][3];
static int g_maxy = -1, g_split = 128;
static const int BARS[8][3] = { {255,255,255},{255,255,0},{0,255,255},{0,255,0},{255,0,255},{255,0,0},{0,0,255},{0,0,0} };

static void poll(void)
{
    uint16_t px[320];
    int y;
    while ((y = sstv_rx_line(px, 320)) >= 0) {
        if (y > 255) continue;
        for (int x = 0; x < 320; x++) {
            g_img[y][x][0] = (uint8_t)((px[x] >> 11) << 3); g_img[y][x][1] = (uint8_t)(((px[x] >> 5) & 63) << 2); g_img[y][x][2] = (uint8_t)((px[x] & 31) << 3);
        }
        if (y > g_maxy) g_maxy = y;
    }
}

static int check(int lines, const char *ppm)
{
    FILE *f = fopen(ppm, "wb");
    fprintf(f, "P6 320 %d 255\n", lines); fwrite(g_img, 1, (size_t)lines * 320 * 3, f); fclose(f);
    int y = lines / 4, bad = 0;
    char s[9] = { 0 };
    for (int i = 0; i < 8; i++) {
        uint8_t *p = g_img[y][i * 40 + 20];
        int best = 0, bd = 1 << 30;
        for (int k = 0; k < 8; k++) {
            int d = 0; for (int c = 0; c < 3; c++) d += (p[c] - BARS[k][c]) * (p[c] - BARS[k][c]);
            if (d < bd) { bd = d; best = k; }
        }
        s[i] = "WYCGMRBK"[best]; if (best != i) bad++;
        printf(" bar%d %3d %3d %3d", i, p[0], p[1], p[2]);
    }
    /* grey ramp: mean abs error on line 3/4 */
    long e = 0; int yr = lines * 3 / 4;
    for (int x = 8; x < 312; x++) { int want = x * 255 / 319; for (int c = 0; c < 3; c++) e += labs((long)g_img[yr][x][c] - want); }
    sstv_rx_info_t i; sstv_rx_info(&i);
    printf("\nbars=%s ramp_err=%.1f lines=%d mode=%d vis=%d dropped=%d pictures=%d fskid='%s'\n", s, e / (304.0 * 3), g_maxy + 1, i.mode, i.vis, i.dropped,
           i.pictures, i.fskid);
    return bad || g_maxy + 1 != lines || e / (304.0 * 3) > 12.0;
}

static int pat(int y, uint16_t *px)
{
    for (int x = 0; x < 320; x++) {
        int r, g, b;
        if (y < g_split) { r = BARS[x / 40][0]; g = BARS[x / 40][1]; b = BARS[x / 40][2]; }
        else { r = g = b = x * 255 / 319; }
        px[x] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: rx in.wav out.ppm | tx mode out.ppm\n"); return 2; }
    sstv_rx_begin(0, g_mem, sizeof g_mem, RXO_PUSH);
    if (!strcmp(argv[1], "rx")) {
        FILE *f = fopen(argv[2], "rb");
        if (!f) return 2;
        fseek(f, 44, SEEK_SET);
        int16_t b[2048]; uint16_t s[2048]; size_t n;
        while ((n = fread(b, 2, 2048, f)) > 0) {
            for (size_t k = 0; k < n; k++) s[k] = (uint16_t)(2048 + b[k] / 16);
            sstv_rx_samples(s, (int)n);
            poll();
        }
        fclose(f);
        for (int k = 0; k < 2048; k++) s[k] = 2048;              /* the receiver goes on after the signal */
        sstv_rx_samples(s, 2048); poll();
        sstv_rx_info_t i; sstv_rx_info(&i);
        return check(i.lines ? i.lines : 256, argv[3]);
    }
    int mode = atoi(argv[2]);
    const sstv_mode_t *m = sstv_mode(mode);
    if (!m) return 2;
    g_split = sstv_out_lines(m) / 2;
    if (!sstv_tx_prepare(mode, g_tx, sizeof g_tx, pat, 0, "", 0)) return 2;
    uint16_t d[4096], s[2048];
    int fed = 0;
    for (int k = 0; k < 4000; k++) s[k % 2048] = 2048;
    sstv_rx_samples(s, 2048);
    for (;;) {
        sstv_tx_task();
        int n = sstv_tx_fill(d, 4096);
        for (int k = 0; k < n / 2; k++) s[k] = d[2 * k];          /* 19200 -> 9600 */
        sstv_rx_samples(s, n / 2); fed += n / 2;
        poll();
        if (n < 4096) break;
    }
    for (int k = 0; k < 2048; k++) s[k] = 2048;
    sstv_rx_samples(s, 2048); poll();
    printf("tx %s: %.1f s\n", m->name, fed / 9600.0);
    return check(sstv_out_lines(m), argv[3]);
}
