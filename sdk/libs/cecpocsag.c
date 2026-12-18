/* cecpocsag.c - see cecpocsag.h. Clean-room POCSAG, written from the public format description. */
#include <string.h>
#include "cecpocsag.h"

#define GEN 0x769u                              /* BCH(31,21) generator x^10 + x^9 + x^8 + x^6 + x^5 + x^3 + 1 */

static uint32_t rem10(uint32_t v31)             /* remainder of a 31 bit value (data in the top 21 bits) modulo GEN */
{
    for (int i = 30; i >= 10; i--) if (v31 >> i & 1u) v31 ^= GEN << (i - 10);
    return v31 & 0x3FFu;
}
static int par32(uint32_t v) { v ^= v >> 16; v ^= v >> 8; v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return (int)(v & 1u); }
static int pop32(uint32_t v) { int n = 0; while (v) { v &= v - 1u; n++; } return n; }

uint32_t cec_pocsag_bch_encode(uint32_t data21)
{
    uint32_t v = (data21 & 0x1FFFFFu) << 10;
    v |= rem10(v);
    return v << 1 | (uint32_t)par32(v);          /* bit 0: even parity of the 31 bits */
}

int cec_pocsag_check(uint32_t cw, uint32_t *fixed)
{
    uint32_t v = cw >> 1;                         /* the 31 bit BCH word */
    if (!rem10(v) && !par32(cw)) { *fixed = cw; return 0; }
    for (int i = 0; i < 32; i++) {                /* one error (in the 31 bits or the parity bit) */
        uint32_t t = cw ^ (1u << i);
        if (!rem10(t >> 1) && !par32(t)) { *fixed = t; return 1; }
    }
    for (int i = 0; i < 32; i++)                  /* two errors */
        for (int j = i + 1; j < 32; j++) {
            uint32_t t = cw ^ (1u << i) ^ (1u << j);
            if (!rem10(t >> 1) && !par32(t)) { *fixed = t; return 2; }
        }
    return -1;
}

/* ------------------------------------------------------------------ receiver ------------------------------------------------------------------ */
static const char NUMCH[17] = "0123456789*U -][";

static void deliver(cec_pocsag_t *d)
{
    if (!d->have) return;
    while (d->nlen && d->cur.numeric[d->nlen - 1] == ' ') d->nlen--;      /* the padding of a numeric message is spaces */
    d->cur.numeric[d->nlen] = 0; d->cur.text[d->tlen] = 0;
    d->have = 0;
    d->msgs_out++;
    if (d->cb) d->cb(&d->cur, d->user);
}

static void msg_bits(cec_pocsag_t *d, uint32_t v20)      /* 20 message bits, MSB first as sent */
{
    for (int i = 19; i >= 0; i--) {
        d->cur.nbits = (uint8_t)(d->cur.nbits + 1 > 255 ? 255 : d->cur.nbits + 1);
        d->acc |= (uint16_t)((v20 >> i & 1u) << d->acc_n);   /* ASCII / digits come LSB first: the n-th received bit is bit n */
        d->acc_n++;
        if (d->acc_n == 7) {                               /* a 7 bit character (alphanumeric reading) */
            unsigned c = d->acc & 0x7Fu;
            if (d->tlen < CEC_POCSAG_MAXMSG && c) d->cur.text[d->tlen++] = c >= 32 && c < 127 ? (char)c : '.';
            else if (d->tlen < CEC_POCSAG_MAXMSG && !c) { /* NUL = end of text padding: ignore */ }
        }
        if (d->acc_n == 7) { d->acc = 0; d->acc_n = 0; }
    }
}

/* the numeric reading of the same bits: 4 bit digits, least significant bit first */
static void msg_bits_num(cec_pocsag_t *d, uint32_t v20)
{
    for (int i = 19; i >= 0; i--) {
        d->nacc = (uint8_t)(d->nacc | (v20 >> i & 1u) << d->nn); d->nn++;
        if (d->nn == 4) { if (d->nlen < CEC_POCSAG_MAXMSG) d->cur.numeric[d->nlen++] = NUMCH[d->nacc & 15u]; d->nacc = 0; d->nn = 0; }
    }
}

static void codeword(cec_pocsag_t *d, uint32_t cw, int where)   /* where = index 0..15 inside the batch */
{
    uint32_t f;
    int r = cec_pocsag_check(cw, &f);
    if (r < 0) {                                       /* damaged: count it, keep the message going */
        if (d->have) { d->cur.lost++; }
        return;
    }
    if (r > 0 && d->have) d->cur.errors++;
    if (f == CEC_POCSAG_IDLE) { deliver(d); return; }
    if (!(f >> 31)) {                                  /* address codeword */
        deliver(d);
        d->have = 1; d->nlen = 0; d->tlen = 0; d->acc = 0; d->acc_n = 0; d->nacc = 0; d->nn = 0;
        memset(&d->cur, 0, sizeof d->cur);
        d->cur.ric = ((f >> 13 & 0x3FFFFu) << 3) | (uint32_t)(where >> 1);
        d->cur.func = (uint8_t)(f >> 11 & 3u);
        if (r > 0) d->cur.errors = 1;
        return;
    }
    if (!d->have) return;                              /* message data without an address (lost it): ignore */
    uint32_t v20 = f >> 11 & 0xFFFFFu;
    msg_bits(d, v20);
    msg_bits_num(d, v20);
}

void cec_pocsag_bit(cec_pocsag_t *d, int bit)
{
    d->bits_seen++;
    d->sr = d->sr << 1 | (uint32_t)(bit & 1);
    if (d->state == 0) {                               /* search: the sync word, up to 2 bits wrong, either polarity */
        if (pop32(d->sr ^ CEC_POCSAG_SYNC) <= 2) { d->inv = 0; }
        else if (pop32(~d->sr ^ CEC_POCSAG_SYNC) <= 2) { d->inv = 1; }
        else return;
        d->state = 1; d->cw_bits = 0; d->cw_idx = 0; d->cw = 0; d->batches++;
        return;
    }
    d->cw = d->cw << 1 | (uint32_t)((bit & 1) ^ d->inv);
    if (++d->cw_bits < 32) return;
    d->cw_bits = 0;
    if (d->cw_idx < 16) { codeword(d, d->cw, d->cw_idx); d->cw_idx++; return; }
    /* after 16 codewords the next batch starts with a sync word (this one is it); no sync = the signal is over */
    d->cw_idx = 0;
    if (pop32(d->cw ^ CEC_POCSAG_SYNC) <= 3) { d->batches++; return; }
    deliver(d);
    d->state = 0;
}

void cec_pocsag_init(cec_pocsag_t *d, uint32_t baud, uint32_t sample_rate, cec_pocsag_cb cb, void *user)
{
    memset(d, 0, sizeof *d);
    d->baud = baud; d->spb = (float)sample_rate / (float)baud; d->cb = cb; d->user = user;
}

void cec_pocsag_flush(cec_pocsag_t *d) { deliver(d); d->state = 0; }

void cec_pocsag_audio(cec_pocsag_t *d, const int16_t *x, int n)
{
    /* one pole low pass at about 0.8 x baud, slow mean (DC / carrier offset), zero crossing clock recovery: every crossing pulls the bit phase towards the
       middle of the bit time a little; a sample at the middle decides the bit by the sign of (low passed - mean). */
    float a = 1.0f - 1.0f / (1.0f + 0.25f * d->spb);
    float spb = d->spb;
    for (int i = 0; i < n; i++) {
        float v = (float)x[i];
        d->lp += a * (v - d->lp);
        d->mean += (d->lp - d->mean) * (1.0f / (spb * 64.0f));
        float s = d->lp - d->mean;
        uint8_t neg = s < 0.0f;
        d->phase += 1.0f;
        if (neg != d->neg) {                           /* a transition should fall on the bit border: phase 0 */
            float err = d->phase - spb * 0.5f;         /* a border is half a bit after the middle of the previous bit; early (< 0) or late (> 0) */
            d->phase -= err * 0.18f;
            d->neg = neg;
        }
        if (d->phase >= spb) {                         /* middle of a bit */
            d->phase -= spb;
            cec_pocsag_bit(d, neg ? 0 : 1);
        }
    }
}

/* ------------------------------------------------------------------ encoder ------------------------------------------------------------------ */
int cec_pocsag_enc_message(uint32_t *cw, int max_cw, uint32_t ric, int func, const char *text)
{
    /* collect the message bits */
    uint8_t bits[CEC_POCSAG_MAXMSG * 7 + 28];
    int nb = 0;
    for (const char *p = text; *p && nb + 7 <= (int)sizeof bits - 20; p++) {
        if (func == 0) {                               /* numeric */
            int k = 0; for (; k < 16; k++) if (NUMCH[k] == *p) break;
            if (k == 16) continue;
            for (int i = 0; i < 4; i++) bits[nb++] = (uint8_t)(k >> i & 1);
        } else {
            for (int i = 0; i < 7; i++) bits[nb++] = (uint8_t)(*p >> i & 1);
        }
    }
    int nmsg = (nb + 19) / 20;
    int frame = (int)(ric & 7u);
    int total = 2 * frame + 1 + nmsg;                  /* codewords from the start of the batch up to the end of the message */
    int nbatch = (total + 15) / 16;
    int ncw = nbatch * 17;
    if (ncw > max_cw) return 0;
    for (int b = 0; b < nbatch; b++) {
        cw[b * 17] = CEC_POCSAG_SYNC;
        for (int k = 1; k <= 16; k++) cw[b * 17 + k] = CEC_POCSAG_IDLE;
    }
    int pos = 2 * frame;                               /* index of the address codeword over all batches */
    #define SLOT(i) cw[((i) / 16) * 17 + 1 + (i) % 16]
    SLOT(pos) = cec_pocsag_bch_encode((ric >> 3 & 0x3FFFFu) << 2 | (uint32_t)(func & 3));
    pos++;
    for (int m = 0; m < nmsg; m++, pos++) {
        uint32_t v = 0;
        for (int i = 0; i < 20; i++) {
            int k = m * 20 + i;
            int bit = k < nb ? bits[k] : func == 0 ? ((k - nb) % 4 >= 2) : 0;       /* the tail of the last codeword: numeric = spaces (digit 12), text = zero bits */
            v = v << 1 | (uint32_t)bit;
        }
        SLOT(pos) = cec_pocsag_bch_encode(1u << 20 | v);
    }
    #undef SLOT
    return ncw;
}

int cec_pocsag_modulate(int16_t *dst, int max, const uint32_t *cw, int ncw, int preamble_bits, uint32_t baud, uint32_t fs, int amp)
{
    float spb = (float)fs / (float)baud, ph = 0.0f;
    int n = 0, total = preamble_bits + 32 * ncw;
    for (int b = 0; b < total; b++) {
        int bit = b < preamble_bits ? (b & 1 ? 0 : 1) : (int)(cw[(b - preamble_bits) / 32] >> (31 - (b - preamble_bits) % 32) & 1u);
        ph += spb;
        while (ph >= 1.0f) { if (n >= max) return 0; dst[n++] = (int16_t)(bit ? amp : -amp); ph -= 1.0f; }
    }
    return n;
}
