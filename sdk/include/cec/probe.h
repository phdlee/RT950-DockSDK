/* cec/probe.h - module PROBE (Dock 12, work14): a measuring transmitter for research apps - a weak carrier (the PA drive /
   APC you choose, well under 0.5 W) on one BK4829 while the OTHER BK4829 listens to it a little off frequency (the DSB / USB
   product detector: the carrier is an |rx_ofs_hz| tone), and the battery sag the carrier causes (the DC draw: this board has no
   current sensor, the sag over the pack + wiring resistance is the only current reading there is).

   One point at a time: measure() starts it, the Dock runs it in its main loop (the app cannot leave a carrier on: the Dock ends
   each carrier after on_ms whatever the app does), poll() hands over the result. Per point:
     1. the receiving chip on f + rx_ofs_hz (a full set-up after a band change, else the frequency only), rx_settle_ms;
     2. the floor: RSSI samples with the carrier off, and the battery before (16 conversions per reading);
     3. the carrier: the sending chip, its TX path, REG_36 = r36, the APC; settle_ms; then RSSI and battery samples until on_ms;
        an optional trace keeps each sample with its time;
     4. carrier off (APC first), the next point may start at once.
   Guard: the carrier ends at once when the receiving chip reads PRB_GUARD or more (~-30 dBm: its front end). The APC is capped at
   PRB_APC_MAX, on_ms at 2000. Transmitting needs CEC_P_TX and f inside the radio's TX limits (radio->tx_allowed).
   While begun the radio's own receiver is held (as rx_tune); end() (also the app's end) puts both chips back and the VFO.

   RSSI: raw REG_67 bits 8..0, ~2 per dB: dBm ~= raw / 2 - 160. Which chip: 0 = PE8 (VHF path), 1 = PE15 (UHF / low band). */
#ifndef CEC_PROBE_H
#define CEC_PROBE_H
#include "../cec_dock.h"

#define CEC_MOD_PROBE  CEC_FOURCC('P', 'R', 'B', ' ')
#define CEC_PROBE_VER  1u

#define PRB_APC_MAX    200u     /* the APC cap (the user's bench: APC 58 ~6 dBm, 100 ~21 dBm, 105 ~23 dBm on 145 MHz) */
#define PRB_GUARD      260u     /* RSSI raw that ends the carrier (~-30 dBm into the receiving chip) */

enum { PRB_PATH_AUTO = 0, PRB_PATH_VHF = 1, PRB_PATH_UHF = 2, PRB_PATH_LB = 3, PRB_PATH_NONE = 4 };   /* tx_path / rx_path */
enum {
    PRB_F_FM     = 0x01,        /* the receiving chip demodulates FM (no offset tone; the RSSI is the same measurement) */
    PRB_F_NO_TX  = 0x02,        /* no carrier: the floor and the battery only (a reference point) */
    PRB_F_NO_RX  = 0x04,        /* no receiving chip (both asleep but the sender): the battery sag only */
    PRB_F_PA15   = 0x08,        /* PA15 low while sending (as the stock cross-band repeater; meaning unknown) */
    PRB_F_FULL   = 0x10,        /* the receiving chip from its OEM init state at this point (else only after a band change) */
};
enum { PRB_OK = 0, PRB_GUARDED = 1, PRB_ABORTED = 2, PRB_LOWBAT = 3 };   /* cec_probe_res_t.status */

typedef struct {
    uint16_t t_ms;              /* since the carrier came on */
    uint16_t rssi;              /* raw */
    uint16_t mv;                /* battery, mV */
    uint16_t pad;
} cec_probe_smp_t;

typedef struct {
    uint32_t f10;               /* the carrier, 10 Hz units */
    int32_t  rx_ofs_hz;         /* the receiving chip at f + this (DSB: an |ofs| Hz tone); 0 with PRB_F_FM */
    uint16_t r36;               /* the sending chip's REG_36 (PA gain / bias bits) during the carrier: the user's bench used 0 */
    uint8_t  apc;               /* PA drive 0..PRB_APC_MAX */
    uint8_t  flags;             /* PRB_F_* */
    uint8_t  tx_path, rx_path;  /* PRB_PATH_*: AUTO = the TX path of f (its PA; the sending chip follows the path: VHF -> chip 0,
                                   UHF / LB -> chip 1) / the receiving chip's own path for f + ofs */
    uint8_t  n_floor;           /* RSSI samples before the carrier (1..32, 0 = 8) */
    uint8_t  pad;
    uint16_t rx_settle_ms;      /* after retuning the receiving chip (0 = 15; a band change waits 3x) */
    uint16_t settle_ms;         /* carrier up -> first sample (0 = 20) */
    uint16_t on_ms;             /* the carrier, in all (0 = 120, max 2000) */
    uint16_t trace_n;           /* samples the trace can hold (0 = none) */
    cec_probe_smp_t *trace;     /* the app's RAM: each carrier sample (time, RSSI, battery) */
} cec_probe_cfg_t;

typedef struct {
    uint32_t f10;               /* the carrier */
    uint32_t rx_f10;            /* where the receiving chip listened */
    uint16_t floor10;           /* RSSI raw x 10 before the carrier (average) */
    uint16_t avg10;             /* RSSI raw x 10 during the carrier, after settle_ms (average) */
    uint16_t min, max;          /* RSSI raw during the carrier */
    uint16_t n;                 /* RSSI samples during the carrier */
    uint16_t raw67;             /* the last REG_67 word as read (all 16 bits) */
    uint16_t mv_pre;            /* battery before the carrier, mV */
    uint16_t mv_on;             /* battery during the carrier (after settle_ms, average), mV */
    int32_t  sag_uv;            /* mv_pre - mv_on with the full resolution, uV (+ = the carrier draws current) */
    uint16_t on_ms;             /* how long the carrier really lasted */
    uint16_t trace_used;        /* samples written into cfg.trace */
    uint8_t  tx_chip, rx_chip;  /* 0 / 1; rx_chip 255 = none */
    uint8_t  status;            /* PRB_OK, PRB_GUARDED (cut by the guard), PRB_ABORTED, PRB_LOWBAT (refused: battery < 6.4 V) */
    uint8_t  apc;
} cec_probe_res_t;

typedef struct {
    cec_mod_hdr_t h;
    int  (*begin)(void);                               /* hold the radio for measuring: 0 ok, -3 busy (TX / a CW carrier), -4 CEC_P_TX missing */
    int  (*measure)(const cec_probe_cfg_t *c);         /* start a point: 0 ok, -1 bad values / not begun, -2 f not a TX frequency,
                                                          -3 a point still runs, -5 battery low (< 6.4 V) */
    int  (*poll)(cec_probe_res_t *out);                /* 1 = the point is done (out filled), 0 = running, -1 nothing started */
    void (*abort)(void);                               /* carrier off now (the result says PRB_ABORTED) */
    void (*end)(void);                                 /* everything off, both chips and the VFO receiver back (also at the app's end) */
    uint32_t (*batt_uv)(void);                         /* the battery now, uV (16 conversions, ~0.4 ms): for the app's own timing */
    /* --- version 1 ends here --- */
} cec_probe_t;

#endif
