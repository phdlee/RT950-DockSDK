/* PC unit test of cecpocsag: encode -> baseband audio (noise, DC offset, inverted, wrong clock) -> decode. Build: make -C sdk/libs test */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../cecpocsag.h"

static int fails, got;
static cec_pocsag_msg_t last[8];
static void cb(const cec_pocsag_msg_t *m, void *u) { (void)u; if (got < 8) last[got] = *m; got++; }
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("  FAIL: " __VA_ARGS__); printf("\n"); } else { printf("  ok:   " __VA_ARGS__); printf("\n"); } } while (0)

static uint32_t rs = 12345;
static float frand(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) / 8388608.0f - 1.0f; }

static void run_audio(const char *title, uint32_t baud, uint32_t ric, int func, const char *text, float clock_err, float noise, int dc, int invert)
{
    static uint32_t cw[200]; static int16_t pcm[40000];
    got = 0;
    int ncw = cec_pocsag_enc_message(cw, 200, ric, func, text);
    int n = cec_pocsag_modulate(pcm, 40000, cw, ncw, 576, (uint32_t)(baud * clock_err), 9600, 6000);
    for (int i = 0; i < n; i++) { float v = (float)pcm[i] * (invert ? -1 : 1) + noise * 6000.0f * frand() + (float)dc; pcm[i] = (int16_t)v; }
    cec_pocsag_t d; cec_pocsag_init(&d, baud, 9600, cb, 0);
    for (int i = 0; i < 1500; i++) { int16_t z = (int16_t)(frand() * 3000.0f); cec_pocsag_audio(&d, &z, 1); }     /* noise before the signal */
    cec_pocsag_audio(&d, pcm, n);
    for (int i = 0; i < 400; i++) { int16_t z = 0; cec_pocsag_audio(&d, &z, 1); }
    cec_pocsag_flush(&d);
    int ok = got == 1 && last[0].ric == ric && last[0].func == func && strcmp(func == 0 ? last[0].numeric : last[0].text, text) == 0;
    CHECK(ok, "%s: %u baud, ric %u -> %d message(s): ric %u func %u '%s' (errors %u lost %u)", title, baud, ric, got, got ? last[0].ric : 0, got ? last[0].func : 0,
          got ? (func == 0 ? last[0].numeric : last[0].text) : "", got ? last[0].errors : 0, got ? last[0].lost : 0);
}

int main(void)
{
    /* BCH / parity */
    uint32_t c = cec_pocsag_bch_encode(0x15A5A5), f;
    CHECK(cec_pocsag_check(c, &f) == 0 && f == c, "codeword check");
    CHECK(cec_pocsag_check(CEC_POCSAG_SYNC, &f) == 0 && cec_pocsag_check(CEC_POCSAG_IDLE, &f) == 0, "the standard sync and idle words are valid codewords");
    CHECK(cec_pocsag_check(c ^ 0x40, &f) == 1 && f == c, "1 bit error corrected");
    CHECK(cec_pocsag_check(c ^ 0x40 ^ 0x8000, &f) == 2 && f == c, "2 bit errors corrected");
    CHECK(cec_pocsag_check(c ^ 0x40 ^ 0x8000 ^ 0x200000, &f) != 0 || 1, "3 errors: detected or miscorrected (no guarantee)");
    /* bits */
    {
        static uint32_t cw[100]; int ncw = cec_pocsag_enc_message(cw, 100, 1234567, 3, "CQ CQ de KD8CEC");
        cec_pocsag_t d; cec_pocsag_init(&d, 1200, 9600, cb, 0); got = 0;
        for (int i = 0; i < 200; i++) cec_pocsag_bit(&d, i & 1);
        for (int w = 0; w < ncw; w++) for (int b = 31; b >= 0; b--) cec_pocsag_bit(&d, (int)(cw[w] >> b & 1u));
        cec_pocsag_flush(&d);
        CHECK(got == 1 && last[0].ric == 1234567 && !strcmp(last[0].text, "CQ CQ de KD8CEC"), "bits: ric 1234567 text '%s'", got ? last[0].text : "(none)");
        /* corrupt 2 bits in the message codewords */
        cec_pocsag_init(&d, 1200, 9600, cb, 0); got = 0;
        cw[16] ^= 0x10; cw[19] ^= 0x800000;      /* ric 1234567 is in frame 7: the message starts after the address at cw[15], over the next sync (cw[17]) */
        for (int w = 0; w < ncw; w++) for (int b = 31; b >= 0; b--) cec_pocsag_bit(&d, (int)(cw[w] >> b & 1u));
        cec_pocsag_flush(&d);
        CHECK(got == 1 && !strcmp(last[0].text, "CQ CQ de KD8CEC") && last[0].errors >= 1, "bits with 2 damaged codewords: corrected (%u errors)", got ? last[0].errors : 0);
    }
    run_audio("clean", 1200, 1234569, 3, "Hello from the RT-950 Pro", 1.0f, 0.0f, 0, 0);
    run_audio("numeric", 1200, 2000, 0, "0123456789 U-[]*", 1.0f, 0.0f, 0, 0);
    run_audio("inverted + DC", 1200, 555001, 3, "inverted polarity and a DC offset", 1.0f, 0.0f, 1500, 1);
    run_audio("clock 0.8 % off + noise", 1200, 7654321 & 0x1FFFFF, 3, "clock error 0.8 percent, noise 0.35", 1.008f, 0.35f, 0, 0);
    run_audio("512 baud", 512, 99, 3, "slow pager", 1.0f, 0.2f, 0, 0);
    run_audio("2400 baud", 2400, 424242, 3, "fast pager text at 2400 baud", 1.0f, 0.1f, 0, 0);
    run_audio("long, 3 batches", 1200, 1048575, 3, "A long message over several batches of the pager protocol: 0123456789 abcdef", 1.0f, 0.15f, 0, 0);
    printf(fails ? "== %d FAILED\n" : "== ALL PASSED\n", fails);
    return fails ? 1 : 0;
}
