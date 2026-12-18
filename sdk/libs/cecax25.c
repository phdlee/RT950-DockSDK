/* cecax25.c - see cecax25.h */
#include <string.h>
#include <math.h>
#include "cecax25.h"
#include "ceccrc.h"

/* ---------------------------------------------------------------- addresses and frames ---------------------------------------------------------------- */
int cec_ax25_addr_parse(cec_ax25_addr_t *a, const char *t)
{
    memset(a, 0, sizeof *a);
    int n = 0;
    while (t[n] && t[n] != '-' && t[n] != '*') {
        char c = t[n] >= 'a' && t[n] <= 'z' ? (char)(t[n] - 32) : t[n];
        if (n >= 6 || !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'))) return 0;
        a->call[n++] = c;
    }
    if (!n) return 0;
    if (t[n] == '-') {
        int v = 0, k = ++n;
        while (t[n] >= '0' && t[n] <= '9') { v = v * 10 + (t[n] - '0'); n++; }
        if (k == n || v > 15) return 0;
        a->ssid = (uint8_t)v;
    }
    if (t[n] == '*') { a->repeated = 1; n++; }
    return t[n] == 0;
}
int cec_ax25_addr_text(const cec_ax25_addr_t *a, char *out, int cap)
{
    int k = 0;
    for (int i = 0; i < 6 && a->call[i]; i++) if (k < cap - 1) out[k++] = a->call[i];
    if (a->ssid) { if (k < cap - 1) out[k++] = '-'; if (a->ssid >= 10 && k < cap - 1) out[k++] = '1'; if (k < cap - 1) out[k++] = (char)('0' + a->ssid % 10); }
    if (a->repeated && k < cap - 1) out[k++] = '*';
    out[k] = 0;
    return k;
}
static void put_addr(uint8_t *o, const cec_ax25_addr_t *a, int last, int cmd_bit)
{
    for (int i = 0; i < 6; i++) o[i] = (uint8_t)((a->call[i] ? a->call[i] : ' ') << 1);
    o[6] = (uint8_t)(0x60 | (cmd_bit ? 0x80 : 0) | (a->repeated && !cmd_bit ? 0x80 : 0) | (a->ssid << 1) | (last ? 1 : 0));
}
int cec_ax25_ui(uint8_t *buf, int cap, const char *src, const char *dest, const char *digis, const uint8_t *info, int il)
{
    cec_ax25_addr_t s, d, dg[CEC_AX25_MAXDIGI]; int nd = 0;
    if (!cec_ax25_addr_parse(&s, src) || !cec_ax25_addr_parse(&d, dest)) return 0;
    if (digis && digis[0]) {
        char tmp[16]; int k = 0;
        for (const char *p = digis;; p++) {
            if (*p == ',' || !*p) {
                tmp[k] = 0;
                if (nd >= CEC_AX25_MAXDIGI || !cec_ax25_addr_parse(&dg[nd++], tmp)) return 0;
                k = 0;
                if (!*p) break;
            } else if (k < 15) tmp[k++] = *p;
        }
    }
    int n = 14 + 7 * nd + 2 + il;
    if (n > cap || n > CEC_AX25_MAXFRAME) return 0;
    put_addr(buf, &d, 0, 1);                                  /* destination: command bit */
    put_addr(buf + 7, &s, nd == 0, 0);
    for (int i = 0; i < nd; i++) put_addr(buf + 14 + 7 * i, &dg[i], i == nd - 1, 0);
    int p = 14 + 7 * nd;
    buf[p++] = 0x03; buf[p++] = 0xF0;
    memcpy(buf + p, info, (size_t)il);
    return n;
}
static void get_addr(cec_ax25_addr_t *a, const uint8_t *b)
{
    memset(a, 0, sizeof *a);
    int n = 0; for (int i = 0; i < 6; i++) { char c = (char)(b[i] >> 1); if (c != ' ') a->call[n++] = c; }
    a->ssid = (uint8_t)(b[6] >> 1 & 15u); a->repeated = (uint8_t)(b[6] >> 7);
}
int cec_ax25_parse(cec_ax25_t *f, const uint8_t *b, int n)
{
    if (n < 16) return 0;
    memset(f, 0, sizeof *f);
    get_addr(&f->dest, b); get_addr(&f->src, b + 7);
    f->dest.repeated = 0;
    int p = 14; int last = b[13] & 1;
    while (!last) {
        if (p + 7 > n || f->ndigi >= CEC_AX25_MAXDIGI) return 0;
        get_addr(&f->digi[f->ndigi++], b + p); last = b[p + 6] & 1; p += 7;
    }
    if (p + 2 > n) return 0;
    f->control = b[p]; f->pid = b[p + 1]; f->info = b + p + 2; f->info_len = n - p - 2;
    return 1;
}

/* ---------------------------------------------------------------- HDLC ---------------------------------------------------------------- */
typedef struct { uint8_t *o; int n, cap, ones, fail; } bw_t;
static void bw_put(bw_t *w, int bit) { if (w->n >= w->cap) { w->fail = 1; return; } w->o[w->n++] = (uint8_t)bit; }
static void bw_byte(bw_t *w, uint8_t v, int stuff)
{
    for (int i = 0; i < 8; i++) {
        int b = v >> i & 1;                                   /* least significant bit first */
        bw_put(w, b);
        if (stuff) { if (b) { if (++w->ones == 5) { bw_put(w, 0); w->ones = 0; } } else w->ones = 0; }
    }
}
int cec_hdlc_encode(uint8_t *bits, int cap, const uint8_t *frame, int n, int pre)
{
    bw_t w = { bits, 0, cap, 0, 0 };
    for (int i = 0; i < (pre < 1 ? 1 : pre); i++) bw_byte(&w, 0x7E, 0);
    for (int i = 0; i < n; i++) bw_byte(&w, frame[i], 1);
    uint16_t fcs = cec_crc16_x25(frame, (size_t)n);
    bw_byte(&w, (uint8_t)fcs, 1); bw_byte(&w, (uint8_t)(fcs >> 8), 1);
    bw_byte(&w, 0x7E, 0);
    return w.fail ? 0 : w.n;
}

int cec_afsk_mod(int16_t *pcm, int cap, const uint8_t *bits, int nbits, uint32_t fs, int amp, uint32_t baud)
{
    float ph = 0.0f, spb = (float)fs / (float)baud, acc = 0.0f;
    int n = 0, tone = 0;                                      /* 0 = mark 1200 Hz */
    for (int b = 0; b < nbits; b++) {
        if (!bits[b]) tone ^= 1;                              /* NRZI: a zero changes the tone */
        float w = 6.2831853f * (tone ? 2200.0f : 1200.0f) / (float)fs;
        acc += spb;
        while (acc >= 1.0f) {
            if (n >= cap) return 0;
            pcm[n++] = (int16_t)((float)amp * sinf(ph));
            ph += w; if (ph > 6.2831853f) ph -= 6.2831853f;
            acc -= 1.0f;
        }
    }
    return n;
}

/* ---------------------------------------------------------------- receiver ---------------------------------------------------------------- */
void cec_afsk_init(cec_afsk_t *d, uint32_t fs, uint32_t baud, cec_ax25_cb cb, void *user)
{
    memset(d, 0, sizeof *d);
    d->fs = fs; d->baud = baud; d->spb = (float)fs / (float)baud; d->n = (uint8_t)(d->spb + 0.5f); if (d->n > 48) d->n = 48; if (d->n < 2) d->n = 2;
    d->cb = cb; d->user = user; d->lastbit = 1;
}

void cec_hdlc_bit(cec_afsk_t *d, int bit)
{
    d->shift = (uint16_t)((d->shift >> 1) | (bit ? 0x80u : 0u));       /* newest bit in bit 7 of the low byte: a flag 01111110 sent LSB first reads 0x7E here */
    if (bit) { if (d->ones < 15) d->ones++; } 
    else {
        int k = d->ones; d->ones = 0;
        if (k >= 7) { d->inframe = 0; d->nbytes = 0; d->curbits = 0; return; }                   /* abort */
        if (k == 6) {                                                                              /* flag */
            if (d->inframe && d->nbytes >= 17 && d->curbits == 7) {            /* the closing flag's 7 bits (0 + six 1s) were collected as data: the frame was byte aligned */
                uint16_t fcs = cec_crc16_x25(d->buf, (size_t)d->nbytes - 2u);
                if ((uint16_t)(d->buf[d->nbytes - 2] | d->buf[d->nbytes - 1] << 8) == fcs) { d->frames++; if (d->cb) d->cb(d->buf, d->nbytes - 2, d->user); }
                else d->bad++;
            }
            d->inframe = 1; d->nbytes = 0; d->cur = 0; d->curbits = 0;
            return;
        }
        if (k == 5) return;                                                                        /* stuffed zero: drop it */
    }
    if (!d->inframe) return;
    d->cur = (uint8_t)((d->cur >> 1) | (bit ? 0x80u : 0u));
    if (++d->curbits == 8) {
        d->curbits = 0;
        if (d->nbytes < CEC_AX25_MAXFRAME + 2) d->buf[d->nbytes++] = d->cur; else d->inframe = 0;
    }
}

void cec_afsk_audio(cec_afsk_t *d, const int16_t *x, int n)
{
    const float f0 = 1200.0f, f1 = 2200.0f, w0 = 6.2831853f * f0 / (float)d->fs, w1 = 6.2831853f * f1 / (float)d->fs;
    for (int i = 0; i < n; i++) {
        float v = (float)x[i];
        d->phase1 += w0; if (d->phase1 > 6.2831853f) d->phase1 -= 6.2831853f;
        d->phase2 += w1; if (d->phase2 > 6.2831853f) d->phase2 -= 6.2831853f;
        float p[2][2] = { { v * cosf(d->phase1), v * sinf(d->phase1) }, { v * cosf(d->phase2), v * sinf(d->phase2) } };
        for (int t = 0; t < 2; t++) {                                    /* sliding sums over one bit time */
            d->si[t] += p[t][0] - d->ci[t][d->pos]; d->ci[t][d->pos] = p[t][0];
            d->sq[t] += p[t][1] - d->cq[t][d->pos]; d->cq[t][d->pos] = p[t][1];
        }
        d->pos = (uint8_t)((d->pos + 1) % d->n);
        float e0 = d->si[0] * d->si[0] + d->sq[0] * d->sq[0], e1 = d->si[1] * d->si[1] + d->sq[1] * d->sq[1];
        float dd = e0 - e1;                                              /* > 0: 1200 Hz (mark) */
        uint8_t sym = dd > 0.0f;
        d->ph += 1.0f;
        if (sym != d->lastsym) {                                          /* tone change = a bit border: pull the clock */
            float err = d->ph - d->spb * 0.5f;
            d->ph -= err * 0.25f;
            d->lastsym = sym;
        }
        if (d->ph >= d->spb) {
            d->ph -= d->spb;
            int bit = sym == d->lastbit;                                 /* NRZI: same tone as the previous bit = 1 */
            d->lastbit = sym;
            cec_hdlc_bit(d, bit);
        }
    }
}

/* ---------------------------------------------------------------- KISS ---------------------------------------------------------------- */
#define FEND 0xC0
#define FESC 0xDB
#define TFEND 0xDC
#define TFESC 0xDD
int cec_kiss_encode(uint8_t *o, int cap, const uint8_t *f, int n)
{
    int k = 0;
    if (cap < n + 4) return 0;
    o[k++] = FEND; o[k++] = 0x00;
    for (int i = 0; i < n; i++) {
        if (k + 3 > cap) return 0;
        if (f[i] == FEND) { o[k++] = FESC; o[k++] = TFEND; } else if (f[i] == FESC) { o[k++] = FESC; o[k++] = TFESC; } else o[k++] = f[i];
    }
    if (k + 1 > cap) return 0;
    o[k++] = FEND;
    return k;
}
int cec_kiss_feed(cec_kiss_t *k, uint8_t b, const uint8_t **frame)
{
    if (b == FEND) {
        int n = k->in && k->n > 1 && k->buf[0] == 0x00 ? k->n - 1 : 0;      /* the type byte 0x00 = data on port 0 */
        k->n = 0; k->in = 1; k->esc = 0;
        if (n) { *frame = k->buf + 1; return n; }
        return 0;
    }
    if (!k->in) return 0;
    if (k->esc) { k->esc = 0; b = b == TFEND ? FEND : b == TFESC ? FESC : b; }
    else if (b == FESC) { k->esc = 1; return 0; }
    if (k->n < CEC_AX25_MAXFRAME + 2) k->buf[k->n++] = b;
    return 0;
}

/* ---------------------------------------------------------------- APRS ---------------------------------------------------------------- */
static int fmt_deg(char *o, int32_t v, int lon)             /* DDMM.mm / DDDMM.mm without the hemisphere */
{
    if (v < 0) v = -v;
    int deg = v / 1000000; int32_t min100 = (int32_t)(((int64_t)(v % 1000000) * 6000 + 500000) / 1000000);       /* hundredths of a minute, rounded */
    if (min100 >= 6000) { min100 -= 6000; deg++; }
    int k = 0;
    if (lon) o[k++] = (char)('0' + deg / 100 % 10);
    o[k++] = (char)('0' + deg / 10 % 10); o[k++] = (char)('0' + deg % 10);
    o[k++] = (char)('0' + min100 / 1000); o[k++] = (char)('0' + min100 / 100 % 10); o[k++] = '.'; o[k++] = (char)('0' + min100 / 10 % 10); o[k++] = (char)('0' + min100 % 10);
    return k;
}
int cec_aprs_pos(char *o, int cap, int32_t lat, int32_t lon, char st, char sy, const char *cm)
{
    int cl = cm ? (int)strlen(cm) : 0;
    if (cap < 20 + cl) return 0;
    int k = 0;
    o[k++] = '!';
    k += fmt_deg(o + k, lat, 0); o[k++] = lat < 0 ? 'S' : 'N'; o[k++] = st;
    k += fmt_deg(o + k, lon, 1); o[k++] = lon < 0 ? 'W' : 'E'; o[k++] = sy;
    memcpy(o + k, cm ? cm : "", (size_t)cl); k += cl; o[k] = 0;
    return k;
}
int cec_aprs_msg(char *o, int cap, const char *to, const char *text, const char *id)
{
    int lt = (int)strlen(to), lx = (int)strlen(text), li = id ? (int)strlen(id) : 0;
    if (lt > 9 || lx > 67 || li > 5 || cap < 12 + lx + li + 1) return 0;
    int k = 0;
    o[k++] = ':';
    for (int i = 0; i < 9; i++) o[k++] = i < lt ? to[i] : ' ';
    o[k++] = ':'; memcpy(o + k, text, (size_t)lx); k += lx;
    if (li) { o[k++] = '{'; memcpy(o + k, id, (size_t)li); k += li; }
    o[k] = 0;
    return k;
}
int cec_aprs_ack(char *o, int cap, const char *to, const char *id)
{
    char t[16]; int li = (int)strlen(id);
    if (li > 5) return 0;
    t[0] = 'a'; t[1] = 'c'; t[2] = 'k'; memcpy(t + 3, id, (size_t)li); t[3 + li] = 0;
    return cec_aprs_msg(o, cap, to, t, 0);
}
static int num(const char *s, int n) { int v = 0; for (int i = 0; i < n; i++) { if (s[i] < '0' || s[i] > '9') return -1; v = v * 10 + (s[i] - '0'); } return v; }
static int pos_field(const char *s, int n, cec_aprs_pkt_t *p)              /* DDMM.mmN/DDDMM.mmE>... (uncompressed) */
{
    if (n < 19 || s[4] != '.' || s[14] != '.') return 0;
    int la = num(s, 2), lm = num(s + 2, 2), lh = num(s + 5, 2), lo = num(s + 9, 3), om = num(s + 12, 2), oh = num(s + 15, 2);
    if (la < 0 || lm < 0 || lh < 0 || lo < 0 || om < 0 || oh < 0) return 0;
    char ns = s[7], ew = s[17];
    if ((ns != 'N' && ns != 'S') || (ew != 'E' && ew != 'W')) return 0;
    int64_t lat = (int64_t)la * 1000000 + ((int64_t)lm * 100 + lh) * 10000 / 60, lon = (int64_t)lo * 1000000 + ((int64_t)om * 100 + oh) * 10000 / 60;
    p->lat = (int32_t)(ns == 'S' ? -lat : lat); p->lon = (int32_t)(ew == 'W' ? -lon : lon);
    p->symtab = s[8]; p->sym = s[18]; p->has_pos = 1;
    return 1;
}
int cec_aprs_parse(cec_aprs_pkt_t *p, const char *s, int n)
{
    memset(p, 0, sizeof *p);
    if (n < 1) return 0;
    p->type = s[0];
    switch (s[0]) {
    case '!': case '=':
        if (!pos_field(s + 1, n - 1, p)) { p->type = '?'; return 0; }
        { int c = n - 1 - 19; if (c > 63) c = 63; if (c > 0) memcpy(p->comment, s + 20, (size_t)c); }
        p->type = '!'; return 1;
    case '/': case '@':                                                   /* timestamped position: 7 characters of time first */
        if (n < 8 || !pos_field(s + 8, n - 8, p)) { p->type = '?'; return 0; }
        { int c = n - 8 - 19; if (c > 63) c = 63; if (c > 0) memcpy(p->comment, s + 27, (size_t)c); }
        p->type = '!'; return 1;
    case ':': {
        if (n < 11 || s[10] != ':') return 0;
        int k = 0; for (int i = 1; i < 10; i++) if (s[i] != ' ') k = i; else if (k) break;
        for (int i = 1, j = 0; i < 10 && s[i] != ' '; i++, j++) p->to[j] = s[i];
        (void)k;
        int tl = n - 11; const char *t = s + 11;
        for (int i = tl - 1; i >= 0; i--) if (t[i] == '{') { int il = tl - i - 1; if (il > 7) il = 7; memcpy(p->msgid, t + i + 1, (size_t)il); tl = i; break; }
        if (tl > 67) tl = 67;
        memcpy(p->text, t, (size_t)tl);
        if (tl >= 4 && !memcmp(p->text, "ack", 3)) { p->is_ack = 1; memcpy(p->msgid, p->text + 3, (size_t)(tl - 3 > 7 ? 7 : tl - 3)); }
        else if (tl >= 4 && !memcmp(p->text, "rej", 3)) { p->is_rej = 1; memcpy(p->msgid, p->text + 3, (size_t)(tl - 3 > 7 ? 7 : tl - 3)); }
        return 1;
    }
    case '>': { int c = n - 1 > 63 ? 63 : n - 1; memcpy(p->comment, s + 1, (size_t)c); return 1; }
    default: p->type = '?'; return 0;
    }
}
