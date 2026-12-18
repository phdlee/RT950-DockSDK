/* PC unit test of cecax25: addresses, UI frames, HDLC, AFSK modulator -> demodulator (noise, clock error, DC), KISS, APRS build / parse */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../cecax25.h"
#include "../ceccrc.h"
static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: " __VA_ARGS__); printf("\n"); } else { printf("  ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static uint8_t got[8][CEC_AX25_MAXFRAME]; static int gotn[8], ngot;
static void cb(const uint8_t *f, int n, void *u) { (void)u; if (ngot < 8) { memcpy(got[ngot], f, (size_t)n); gotn[ngot] = n; } ngot++; }
static uint32_t rs = 777; static float frand(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) / 8388608.0f - 1.0f; }

static int audio_roundtrip(const uint8_t *frame, int n, uint32_t fs, float clock, float noise, int dc, int nframes)
{
    static uint8_t bits[6000]; static int16_t pcm[120000], x[120000];
    int nb = 0;
    for (int k = 0; k < nframes; k++) { int m = cec_hdlc_encode(bits + nb, 6000 - nb, frame, n, k ? 4 : 30); if (!m) return -1; nb += m; }
    int ns = cec_afsk_mod(pcm, 120000, bits, nb, (uint32_t)((float)fs * clock), 9000, 1200);
    int len = 800 + ns + 800;
    for (int i = 0; i < len; i++) { float v = (i >= 800 && i < 800 + ns ? (float)pcm[i - 800] : 0.0f) + noise * 9000.0f * frand() + (float)dc; x[i] = (int16_t)v; }
    cec_afsk_t d; cec_afsk_init(&d, fs, 1200, cb, 0); ngot = 0;
    cec_afsk_audio(&d, x, len);
    return ngot;
}

int main(void)
{
    cec_ax25_addr_t a;
    CHECK(cec_ax25_addr_parse(&a, "KD8CEC-7") && !strcmp(a.call, "KD8CEC") && a.ssid == 7, "address KD8CEC-7");
    CHECK(!cec_ax25_addr_parse(&a, "TOOLONGCALL") && !cec_ax25_addr_parse(&a, "AB-16") && !cec_ax25_addr_parse(&a, ""), "bad addresses refused");
    CHECK(cec_ax25_addr_parse(&a, "wide2-1*") && a.repeated && a.ssid == 1, "digipeater with H bit, lower case accepted");
    char t[12]; cec_ax25_addr_text(&a, t, sizeof t); CHECK(!strcmp(t, "WIDE2-1*"), "text back '%s'", t);

    uint8_t frame[CEC_AX25_MAXFRAME]; char info[100];
    int il = cec_aprs_pos(info, sizeof info, 37566500, 126978000, '/', '>', "RT-950 Pro");
    CHECK(il > 0 && !strncmp(info, "!3733.99N/12658.68E>RT-950 Pro", 30), "APRS position '%s'", info);
    int n = cec_ax25_ui(frame, sizeof frame, "KD8CEC-7", "APRS", "WIDE1-1,WIDE2-1", (const uint8_t *)info, il);
    CHECK(n == 14 + 14 + 2 + il, "UI frame length %d", n);
    cec_ax25_t f;
    CHECK(cec_ax25_parse(&f, frame, n) && !strcmp(f.src.call, "KD8CEC") && f.src.ssid == 7 && !strcmp(f.dest.call, "APRS") && f.ndigi == 2 && !strcmp(f.digi[1].call, "WIDE2") && f.control == 3 && f.pid == 0xF0 && f.info_len == il, "frame parses back");
    cec_aprs_pkt_t p;
    CHECK(cec_aprs_parse(&p, (const char *)f.info, f.info_len) && p.has_pos && p.lat >= 37566000 && p.lat <= 37567000 && p.lon >= 126977000 && p.lon <= 126979000 && p.sym == '>' && !strcmp(p.comment, "RT-950 Pro"), "APRS position parses (%d, %d) '%s'", p.lat, p.lon, p.comment);
    cec_aprs_msg(info, sizeof info, "N0CALL", "hello there", "42");
    CHECK(!strcmp(info, ":N0CALL   :hello there{42"), "APRS message '%s'", info);
    CHECK(cec_aprs_parse(&p, info, (int)strlen(info)) && p.type == ':' && !strcmp(p.to, "N0CALL") && !strcmp(p.text, "hello there") && !strcmp(p.msgid, "42"), "message parses: to %s text %s id %s", p.to, p.text, p.msgid);
    cec_aprs_ack(info, sizeof info, "KD8CEC-7", "42"); cec_aprs_parse(&p, info, (int)strlen(info));
    CHECK(p.is_ack && !strcmp(p.msgid, "42"), "ack for id 42");
    int32_t sla = -33868800, slo = 151209300; cec_aprs_pos(info, sizeof info, sla, slo, '/', '-', "");
    cec_aprs_parse(&p, info, (int)strlen(info));
    CHECK(p.has_pos && p.lat < -33860000 && p.lat > -33870000 && p.lon > 151200000 && p.lon < 151220000, "southern / eastern position round trip (%d, %d)", p.lat, p.lon);

    uint8_t bits[2000];
    int nb = cec_hdlc_encode(bits, sizeof bits, frame, n, 1);
    int run = 0, maxrun = 0; for (int i = 8; i < nb - 8; i++) { run = bits[i] ? run + 1 : 0; if (run > maxrun) maxrun = run; }
    CHECK(nb > 0 && maxrun <= 5, "bit stuffing: no run of more than 5 ones inside the frame (%d)", maxrun);
    cec_afsk_t d; cec_afsk_init(&d, 9600, 1200, cb, 0); ngot = 0;
    for (int i = 0; i < nb; i++) cec_hdlc_bit(&d, bits[i]);
    CHECK(ngot == 1 && gotn[0] == n && !memcmp(got[0], frame, (size_t)n), "HDLC decode of the bit stream: frame back");

    CHECK(audio_roundtrip(frame, n, 9600, 1.0f, 0.0f, 0, 1) == 1 && gotn[0] == n && !memcmp(got[0], frame, (size_t)n), "AFSK audio at 9600 Hz: clean round trip");
    CHECK(audio_roundtrip(frame, n, 9600, 1.0f, 0.0f, 0, 3) == 3, "three frames in a row (%d)", ngot);
    CHECK(audio_roundtrip(frame, n, 9600, 1.0f, 0.15f, 800, 3) >= 2, "noise 0.15 + DC offset: >= 2 of 3 frames (%d)", ngot);
    CHECK(audio_roundtrip(frame, n, 9600, 1.01f, 0.05f, 0, 3) >= 2, "sender clock 1 %% off: >= 2 of 3 frames (%d)", ngot);
    CHECK(audio_roundtrip(frame, n, 48000, 1.0f, 0.05f, 0, 2) == 2, "48000 Hz audio (%d)", ngot);

    uint8_t k[CEC_AX25_MAXFRAME * 2]; uint8_t raw[8] = { 1, 0xC0, 2, 0xDB, 3, 0xC0, 0xDB, 4 };
    int kn = cec_kiss_encode(k, sizeof k, raw, 8);
    cec_kiss_t ks; memset(&ks, 0, sizeof ks); const uint8_t *fp = 0; int r = 0;
    for (int i = 0; i < kn; i++) { int m = cec_kiss_feed(&ks, k[i], &fp); if (m) r = m; }
    CHECK(kn == 15 && r == 8 && !memcmp(fp, raw, 8), "KISS escapes FEND / FESC and decodes back (%d bytes framed)", kn);
    printf(fails ? "== %d FAILED\n" : "== ALL PASSED\n", fails);
    return fails != 0;
}
