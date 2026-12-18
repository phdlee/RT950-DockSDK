/* cec/decode.h - module DECODE: FT8 / FT4 / WSPR reception as a Dock service. The app lends the memory and says start; the Dock
   takes the receiver audio, keeps the slot clock (GPS UTC; without GPS a time station heard by module hfdec, else the start of a
   strong signal after a quiet gap, or the user's mark), feeds the engine, decodes between the slots and keeps the lines - the strongest first when they do not all fit
   (a hand radio answers only the stations it hears well). It can draw the engine's own waterfall while it decodes.
   The app only shows the lines. Needs USB audio of the dial frequency (the Si4732 in USB, or radio->rx_tune RX_DSB). */
#ifndef CEC_DECODE_H
#define CEC_DECODE_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_DECODE CEC_FOURCC('D', 'E', 'C', 'O')
#define CEC_DECODE_VER 3u

enum { CEC_DEC_FT8 = 0, CEC_DEC_FT4 = 1, CEC_DEC_WSPR = 2 };
enum { CEC_DCLK_FREE = 0, CEC_DCLK_AF = 1, CEC_DCLK_MANUAL = 2, CEC_DCLK_GPS = 3,   /* where the slot clock comes from */
       CEC_DCLK_TIME = 4 };     /* a time signal station heard in the last 2 hours (module hfdec, CEC_HF_TIME) */

typedef struct {
    char text[36];                   /* "CQ HL1ABC PM37" */
    int8_t snr, dt10;                /* dB (2500 Hz), time offset 0.1 s */
    uint16_t hz;                     /* audio frequency */
    uint8_t hh, mm, ss, proto;       /* slot start UTC (slot clock), CEC_DEC_* */
    uint32_t slot;                   /* slot number (ms of day / slot length): newer slots are larger */
} cec_dec_line_t;                    /* 48 bytes */
typedef struct {
    uint8_t proto, running, decoding, clock;   /* CEC_DEC_*, engine on, decoding now, CEC_DCLK_* */
    uint16_t slot_pos_ms, slot_len_ms10;       /* position in the slot (ms), slot length in 10 ms units */
    uint32_t slot, total;                      /* current slot number, lines decoded since start */
    uint16_t kept, keep;                       /* lines held now / room */
    uint16_t last_n, cand;                     /* lines of the last decoded slot, candidates of the last decode */
    int8_t level_db, pad[3];                   /* receiver audio level dBFS */
} cec_dec_state_t;

/* the QSO service (version 2): the WSJT-X standard exchange run by the Dock */
enum { CEC_QS_IDLE = 0, CEC_QS_CQ, CEC_QS_CALL, CEC_QS_RPT, CEC_QS_RRPT, CEC_QS_RR73, CEC_QS_73, CEC_QS_DONE };
typedef struct {
    uint8_t on, state, tx_on, tx_now;          /* service on, CEC_QS_*, the sequencer wants to transmit, a transmission runs now */
    uint8_t tx_n, tries, max_tries, progress;  /* WSJT-X message number 1..6 of tx_msg, tries of it, the limit, TX progress % */
    int8_t rpt_sent, rpt_rcvd;                 /* the reports (sent = their signal here) */
    uint8_t tx_ok, autoseq;                    /* tx_ok: dial in a band the Dock transmits FT8 / FT4 on (18 / 21 / 24 / 28 MHz) */
    uint16_t audio, dx_hz;                     /* our TX audio offset, the station's audio offset */
    uint8_t parity, pad;                       /* our TX slot parity */
    char my[12], grid[5], dx[12], dxgrid[5];
    char tx_msg[36];
    uint32_t dial_f10, logged, next_slot;      /* dial (10 Hz), QSOs logged since qso_begin, the slot the next TX is in */
} cec_qso_state_t;

typedef struct {
    cec_mod_hdr_t h;
    uint32_t (*mem_bytes)(int proto, int keep);                       /* memory start() needs for keep lines (FT8: 29920 + keep * 48) */
    int  (*start)(int proto, uint8_t *mem, uint32_t len, int keep);   /* 0 ok, -1 bad / busy, -2 memory too small (app RAM / XRAM); keep 1..200 (more = 200 since 2026-12-03, before: -1) */
    void (*stop)(void);                                   /* end it and give the app's memory back (also done when the app ends) */
    void (*state)(cec_dec_state_t *out);                    /* what it is doing now: copied into *out */
    /* the kept lines, newest slot first, the strongest first within a slot; returns the count */
    int  (*lines)(cec_dec_line_t *out, int max);
    void (*clock_mark)(int32_t lead_ms);         /* the user's mark: a slot started lead_ms ago (0 = now) */
    void (*clock_trim)(int32_t ms);              /* move the slot clock (+ later) */
    /* the engine's waterfall of the running slot, newest row on top, w x h at (y, x) straight to the LCD; 0 = drawn,
       -1 = nothing yet. style = CEC_PAL_* (cec/scope.h) */
    int  (*wf_draw)(int y, int x, int w, int h, int style);
    /* --- version 1 ends here --- */
    /* QSO service (FT8 / FT4, perms "tx"): every decode goes to the WSJT-X sequencer; in our slots the Dock transmits its
       message 0.5 s into the slot (the BK4829, carrier dial + audio, module ftx), and logs a finished QSO in the radio's QSO
       log (the Manager reads it). Transmits only with a slot clock (GPS / time station / the user's mark) and only on
       18.068-18.168, 21.000-21.450, 24.890-24.990, 28.000-29.700, 50-54, 144-148, 430-450 MHz (and the radio's TX limits).
       The slot clock is never moved by the Dock (no DT / AF edge correction since 2026-11-28): only clock_mark / clock_trim. My call and grid: the radio's (gps->my_call / my_grid).
       qso_begin: 0 ok, -1 no FT8 / FT4 decoder running, -4 no "tx" permission, -5 no call sign set */
    int  (*qso_begin)(uint32_t dial_f10, uint16_t audio_hz, bool autoseq, int retries);
    void (*qso_end)(void);                               /* leave the QSO service: stops a transmission, decoding goes on */
    void (*qso_cq)(void);                              /* call CQ: this slot if it began < 2 s ago, else the next one; again = stop */
    bool (*qso_answer)(const cec_dec_line_t *l);       /* work the sender of a decoded line (a CQ or a call to us) */
    void (*qso_send)(int n);                           /* send TX n (1..6, WSJT-X numbers) once in our next slot */
    void (*qso_halt)(void);                            /* stop transmitting, the running transmission too */
    void (*qso_state)(cec_qso_state_t *out);                  /* the sequencer: state (CEC_QS_*), the DX call, the message on the air, progress */
    bool (*qso_for_me)(const char *text);              /* the message is addressed to my call */
    void (*qso_dial)(uint32_t dial_f10, uint16_t audio_hz);   /* band / TX audio changed */
    /* --- version 2 ends here --- */
    /* a live waterfall at (y, 0), 240 x h, that never restarts: every new engine row (FT8 every 160 ms, FT4 48 ms) comes in on top
       and the picture moves down - the LCD's own vertical scrolling, no memory; the call sign of every decode is written at its
       audio frequency (250 .. 2450 Hz across the width) and moves down with it. The Dock draws it from its task while it is on;
       the app draws nothing in the band. h = 0 stops it (the band is then the app's again: redraw it); a full screen clear and
       the end of the app stop it too. 0 = on, -1 = no decoder running / bad band. style = CEC_PAL_* (cec/scope.h) */
    int  (*wf_live)(int y, int h, int style);
    /* --- version 3 ends here --- */
} cec_decode_t;

#endif
