/*
 * cecax25.h - AX.25 / APRS / KISS / AFSK 1200 for CEC apps: frames, HDLC, APRS packets, a Bell 202 modulator and demodulator. Open source SDK, C99, no heap, written from the
 * public specifications (AX.25 v2.2 UI frames, APRS 1.0.1 chapters on positions and messages, KISS, Bell 202), own implementation. Pure logic: runs on a PC for tests.
 *
 *   build:  n = cec_ax25_ui(buf, sizeof buf, "KD8CEC-7", "APRS", digis, 2, info);     // addresses + control 0x03 + PID 0xF0 + info (no FCS)
 *           n = cec_hdlc_encode(bits, max, buf, n);                                    // flags, bit stuffing, FCS -> one byte per bit (0 / 1), NRZI not applied
 *           n = cec_afsk_mod(pcm, max, bits, nbits, 9600, 1000, 8000);                 // Bell 202: 1200 Hz mark / 2200 Hz space, NRZI, continuous phase
 *   receive: cec_afsk_init(&d, 9600, cb, user);  cec_afsk_audio(&d, samples, n);       // cb(frame, len, user) for every frame with a good FCS
 *   APRS:   cec_aprs_pos(info, n, lat, lon, '/', '>', "comment"), cec_aprs_msg(...), cec_aprs_parse(info, n, &out)
 */
#ifndef CECAX25_H
#define CECAX25_H
#include <stdint.h>
#include <stddef.h>

#define CEC_AX25_MAXFRAME 330
#define CEC_AX25_MAXDIGI 8

typedef struct { char call[7]; uint8_t ssid; uint8_t repeated; } cec_ax25_addr_t;      /* repeated: the H bit of a digipeater address ("*") */
typedef struct {
    cec_ax25_addr_t dest, src, digi[CEC_AX25_MAXDIGI]; uint8_t ndigi;
    uint8_t control, pid;
    const uint8_t *info; int info_len;                       /* points into the frame you gave to cec_ax25_parse */
} cec_ax25_t;

/* "CALL-7" text <-> address; returns 0 on a bad call (1..6 letters / digits, ssid 0..15) */
int  cec_ax25_addr_parse(cec_ax25_addr_t *a, const char *text);
int  cec_ax25_addr_text(const cec_ax25_addr_t *a, char *out, int n);                  /* "CALL-7*" */
/* a UI frame (no FCS) into buf: returns the length, 0 if it does not fit / bad call. digis: "WIDE1-1,WIDE2-1" style comma list or NULL */
int  cec_ax25_ui(uint8_t *buf, int cap, const char *src, const char *dest, const char *digis, const uint8_t *info, int info_len);
int  cec_ax25_parse(cec_ax25_t *f, const uint8_t *buf, int n);                         /* 0 = not a valid frame */

/* HDLC: frame bytes (without FCS) -> bit stream with FCS, bit stuffing and `preamble` flags before / 1 flag after; one byte per bit. Returns bits, 0 if it does not fit. */
int  cec_hdlc_encode(uint8_t *bits, int cap, const uint8_t *frame, int n, int preamble_flags);

/* AFSK 1200 baud Bell 202 (1200 Hz mark = 1, 2200 Hz space = 0; NRZI: a 0 bit changes the tone): bits -> samples. Returns samples (0 if no room). */
int  cec_afsk_mod(int16_t *pcm, int cap, const uint8_t *bits, int nbits, uint32_t fs, int amp, uint32_t baud);

typedef void (*cec_ax25_cb)(const uint8_t *frame, int len, void *user);               /* frame without FCS */
typedef struct {
    uint32_t fs, baud; float spb;
    float ci[2][48], cq[2][48], si[2], sq[2];                 /* correlator rings and sums: tone 0 = 1200, tone 1 = 2200 */
    float phase1, phase2, ph, lastd; uint8_t pos, n, lastbit, lastsym, ones, inframe;
    uint16_t shift, nbytes; uint8_t cur, curbits;
    uint8_t buf[CEC_AX25_MAXFRAME + 2];
    uint32_t frames, bad;
    cec_ax25_cb cb; void *user;
} cec_afsk_t;
void cec_afsk_init(cec_afsk_t *d, uint32_t fs, uint32_t baud, cec_ax25_cb cb, void *user);   /* fs 9600 (8 samples per bit) up to 57600 */
void cec_afsk_audio(cec_afsk_t *d, const int16_t *x, int n);
void cec_hdlc_bit(cec_afsk_t *d, int bit);                    /* feed bits of an NRZI-decoded stream (also usable without audio) */

/* KISS framing (TNC protocol over a serial port): port 0 data frame */
int  cec_kiss_encode(uint8_t *out, int cap, const uint8_t *frame, int n);
typedef struct { uint8_t buf[CEC_AX25_MAXFRAME + 2]; int n; uint8_t esc, in; } cec_kiss_t;
int  cec_kiss_feed(cec_kiss_t *k, uint8_t byte, const uint8_t **frame);                 /* returns the frame length when a data frame is complete, else 0 */

/* APRS information fields */
typedef struct { char type; int32_t lat, lon; char symtab, sym; char comment[64]; char to[10]; char text[68]; char msgid[8]; uint8_t is_ack, is_rej, has_pos; } cec_aprs_pkt_t;   /* lat / lon in 1e-6 degrees; type: '!' position, ':' message, '>' status, '?' unknown */
int  cec_aprs_pos(char *out, int cap, int32_t lat_e6, int32_t lon_e6, char symtab, char sym, const char *comment);     /* "!DDMM.mmN/DDDMM.mmE>comment" */
int  cec_aprs_msg(char *out, int cap, const char *to, const char *text, const char *id);                          /* ":ADDRESSEE:text{id" (id may be NULL) */
int  cec_aprs_ack(char *out, int cap, const char *to, const char *id);                                            /* ":ADDRESSEE:ackID" */
int  cec_aprs_parse(cec_aprs_pkt_t *p, const char *info, int n);                       /* 0 = not understood */
#endif
