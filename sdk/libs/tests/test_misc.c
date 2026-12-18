/* PC unit test of ceccrc.h, cecgeo.h, cecdsp.h */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../ceccrc.h"
#include "../cecgeo.h"
#include "../cecdsp.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: " __VA_ARGS__); printf("\n"); } else { printf("  ok:   " __VA_ARGS__); printf("\n"); } } while (0)
static float rms_of(cec_biquad_t *q, float f, float fs)
{
    float s = 0; int n = 4000;
    for (int i = 0; i < n; i++) { float y = cec_biquad(q, sinf(2 * CEC_PI * f * (float)i / fs)); if (i > 1000) s += y * y; }
    return sqrtf(s / (float)(n - 1000));
}
int main(void)
{
    CHECK(cec_crc16_ccitt(0xFFFF, "123456789", 9) == 0x29B1, "CRC-16/CCITT-FALSE check value 0x29B1");
    CHECK(cec_crc16_x25("123456789", 9) == 0x906E, "CRC-16/X.25 (AX.25 FCS) check value 0x906E");
    CHECK(cec_crc32(0, "123456789", 9) == 0xCBF43926u, "CRC-32 check value 0xCBF43926");
    float d = cec_geo_dist_m(37.5665f, 126.9780f, 35.6762f, 139.6503f);
    CHECK(fabsf(d - 1149357.0f) < 3000.0f, "Seoul - Tokyo %.0f km (1149.4 by double precision haversine)", d / 1000);
    float b = cec_geo_bearing(37.5665f, 126.9780f, 35.6762f, 139.6503f);
    CHECK(fabsf(b - 96.70f) < 0.5f, "bearing Seoul -> Tokyo %.1f deg (96.7)", b);
    float la, lo; cec_geo_dest(37.5665f, 126.9780f, b, d, &la, &lo);
    CHECK(fabsf(la - 35.6762f) < 0.05f && fabsf(lo - 139.6503f) < 0.05f, "destination point round trip (%.3f, %.3f)", la, lo);
    CHECK(cec_grid_to_latlon("EN82", &la, &lo) && fabsf(la - 42.5f) < 0.01f && fabsf(lo + 83.0f) < 0.01f, "EN82 centre %.2f %.2f", la, lo);
    CHECK(cec_grid_to_latlon("PM37pm", &la, &lo) && fabsf(la - 37.5208f) < 0.01f && fabsf(lo - 127.2917f) < 0.01f, "PM37pm centre %.4f %.4f", la, lo);
    char g[9]; cec_latlon_to_grid(37.5665f, 126.9780f, g, 6); CHECK(!strcmp(g, "PM37ln"), "Seoul -> %s", g);
    cec_latlon_to_grid(42.7f, -84.6f, g, 8); CHECK(!strncmp(g, "EN72", 4), "Michigan -> %s", g);
    char t[16]; cec_geo_fmt_dm(t, sizeof t, 37.5665f, 0); CHECK(!strcmp(t, "37 33.99N"), "format '%s'", t);
    cec_biquad_t q; cec_biquad_design(&q, CEC_BQ_LOWPASS, 1000, 9600, 0.707f);
    float pass = rms_of(&q, 200, 9600); cec_biquad_design(&q, CEC_BQ_LOWPASS, 1000, 9600, 0.707f); float stop = rms_of(&q, 4000, 9600);
    CHECK(pass > 0.69f && stop < 0.05f, "low pass 1 kHz: 200 Hz %.2f, 4 kHz %.3f (RMS of a sine = 0.707)", pass, stop);
    cec_biquad_design(&q, CEC_BQ_NOTCH, 1000, 9600, 5.0f); CHECK(rms_of(&q, 1000, 9600) < 0.02f, "notch removes 1 kHz");
    cec_goertzel_t gz; cec_goertzel_init(&gz, 1200, 9600, 96); float p = 0; int done = 0;
    for (int i = 0; i < 96; i++) done = cec_goertzel(&gz, sinf(2 * CEC_PI * 1200 * (float)i / 9600), &p);
    CHECK(done && fabsf(p - 0.25f) < 0.02f, "Goertzel 1200 Hz tone power %.3f (0.25)", p);
    cec_goertzel_init(&gz, 2200, 9600, 96); for (int i = 0; i < 96; i++) done = cec_goertzel(&gz, sinf(2 * CEC_PI * 1200 * (float)i / 9600), &p);
    CHECK(p < 0.005f, "Goertzel 2200 Hz on a 1200 Hz tone %.4f", p);
    float taps[31], hist[31]; cec_fir_lowpass(taps, 31, 1000, 9600); cec_fir_t fir; cec_fir_init(&fir, taps, hist, 31);
    float s = 0; for (int i = 0; i < 2000; i++) { float y = cec_fir(&fir, sinf(2 * CEC_PI * 3500 * (float)i / 9600)); if (i > 100) s += y * y; }
    CHECK(sqrtf(s / 1900) < 0.05f, "FIR low pass attenuates 3.5 kHz");
    float re[256], im[256]; for (int i = 0; i < 256; i++) { re[i] = sinf(2 * CEC_PI * 20 * (float)i / 256); im[i] = 0; }
    cec_fft(re, im, 256); int best = 1; float bm = 0; for (int i = 1; i < 128; i++) { float m = re[i] * re[i] + im[i] * im[i]; if (m > bm) { bm = m; best = i; } }
    CHECK(best == 20, "FFT peak at bin %d (20)", best);
    printf(fails ? "== %d FAILED\n" : "== ALL PASSED\n", fails);
    return fails != 0;
}
