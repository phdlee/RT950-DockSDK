/*
 * cecpocsag.h - POCSAG (pager) receiver and encoder for CEC apps. Clean-room implementation of the public ITU-R M.584 / CCIR Rec. 584 format.
 * Plain C99, no heap, no libc beyond memcpy / memset, runs on the radio and on a PC (sdk/libs/tests). Part of the open source SDK.
 *
 *   Receive: feed demodulated audio (cec_pocsag_audio) or bits (cec_pocsag_bit); a callback gets every finished message.
 *   Send:    cec_pocsag_enc_* build the codewords of a transmission (preamble, batches), cec_pocsag_modulate makes the baseband audio.
 *
 * A POCSAG transmission: preamble (>= 576 alternating bits), then batches of 17 codewords of 32 bits: a sync word and 8 frames of 2 codewords.
 * Codeword = flag (0 address / 1 message), 20 data bits, 10 BCH(31,21) check bits, 1 even parity bit. Idle codeword 0x7A89C197, sync 0x7CD215D8.
 * Address codeword: 18 address bits + 2 function bits; the 3 low bits of the pager number (RIC) are the frame the codeword sits in.
 * Message codewords carry 20 bits each, sent most significant bit first, after the address until the next address / idle codeword:
 *   alphanumeric: 7 bit ASCII, least significant bit first, packed over the codeword borders;  numeric: 4 bit digits "0123456789*U -][", least significant bit first.
 * The function bits (0..3) say how the sender meant the message (numeric 0, alphanumeric 3 are the usual); the receiver gives both readings.
 */
#ifndef CECPOCSAG_H
#define CECPOCSAG_H
#include <stdint.h>
#include <stddef.h>

#define CEC_POCSAG_SYNC  0x7CD215D8u
#define CEC_POCSAG_IDLE  0x7A89C197u
#define CEC_POCSAG_MAXMSG 80            /* characters kept of one message (longer ones are cut) */

/* ---- codeword helpers ---- */
uint32_t cec_pocsag_bch_encode(uint32_t data21);                      /* 21 data bits (flag + 20) -> the full 32 bit codeword with check bits and parity */
int      cec_pocsag_check(uint32_t cw, uint32_t *fixed);              /* 0 = good, 1 / 2 = corrected 1 / 2 bit errors (*fixed = the corrected word), -1 = damaged */

/* ---- receiver ---- */
typedef struct {
    uint32_t ric;                       /* pager number (21 bits: 18 address bits + frame) */
    uint8_t  func;                      /* function bits 0..3 */
    char     numeric[CEC_POCSAG_MAXMSG + 1];   /* the message read as 4 bit digits */
    char     text[CEC_POCSAG_MAXMSG + 1];      /* the message read as 7 bit ASCII (non printable characters become '.') */
    uint8_t  nbits;                     /* message bits received */
    uint8_t  errors;                    /* codewords of this message that needed error correction */
    uint8_t  lost;                      /* codewords of this message that were lost (damaged beyond repair) */
} cec_pocsag_msg_t;

typedef struct cec_pocsag cec_pocsag_t;
typedef void (*cec_pocsag_cb)(const cec_pocsag_msg_t *m, void *user);
struct cec_pocsag {
    /* bit level */
    uint32_t sr;                        /* last 32 bits */
    uint8_t  state;                     /* 0 searching for sync, 1 in a batch */
    uint8_t  inv;                       /* the bits are inverted (found by the sync word) */
    uint8_t  cw_bits, cw_idx;           /* bits of the codeword being collected, codewords of the batch done (0..16) */
    uint32_t cw;
    /* message under construction */
    cec_pocsag_msg_t cur;
    uint8_t  have;                      /* a message is being collected */
    uint16_t acc, acc_n;                /* bit accumulator for the 7 bit characters */
    uint8_t  nlen, tlen, nacc, nn;
    /* audio level */
    uint32_t baud;
    float    spb;                       /* samples per bit */
    float    lp, mean, phase;
    float    last;
    uint8_t  neg;
    uint32_t bits_seen, batches, msgs_out;
    cec_pocsag_cb cb; void *user;
};

void cec_pocsag_init(cec_pocsag_t *d, uint32_t baud, uint32_t sample_rate, cec_pocsag_cb cb, void *user);   /* baud 512 / 1200 / 2400 */
void cec_pocsag_bit(cec_pocsag_t *d, int bit);                        /* one demodulated bit (1 = the higher frequency) */
void cec_pocsag_audio(cec_pocsag_t *d, const int16_t *x, int n);      /* baseband audio of the FM demodulator, any amplitude (the sign is the bit): slicer + clock recovery */
void cec_pocsag_flush(cec_pocsag_t *d);                               /* end of the signal: deliver a message still open */

/* ---- encoder ---- */
/* Build a transmission into `cw` (codewords, preamble not included): one message to RIC `ric` with function `func` (0 numeric, 3 alphanumeric), text as
   given (alphanumeric: ASCII, numeric: "0123456789*U -][" characters). Returns the codewords written (a multiple of 17: whole batches), 0 if it does not fit. */
int cec_pocsag_enc_message(uint32_t *cw, int max_cw, uint32_t ric, int func, const char *text);
/* baseband audio of a codeword list: `preamble_bits` alternating bits first, then the codewords (most significant bit first), NRZ, amplitude `amp`.
   Returns the samples written (0 if dst is too small). sample_rate / baud may be fractional per bit (the phase carries on). */
int cec_pocsag_modulate(int16_t *dst, int max, const uint32_t *cw, int ncw, int preamble_bits, uint32_t baud, uint32_t sample_rate, int amp);
#endif
