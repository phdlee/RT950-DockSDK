/* cec/sstv.h - module SSTV: slow-scan TV receive (line by line to the app) and transmit. docs/SSTV.md.
   Receive starts the receiver audio input (declare "audio" in package.json); transmit needs CEC_P_TX ("tx"). */
#ifndef CEC_SSTV_H
#define CEC_SSTV_H
#include "../cec_dock.h"

#define CEC_MOD_SSTV  CEC_FOURCC('S', 'S', 'T', 'V')
#define CEC_SSTV_VER  3u

/* modes (mode_info gives the name, size and length of each; version 1 had 1..5) */
#define CEC_SSTV_AUTO      0          /* RX: hunt for the VIS header (or, v2, a picture's line syncs) and decode that mode */
#define CEC_SSTV_ROBOT36   1          /* 320 x 240, 36 s */
#define CEC_SSTV_MARTIN1   2          /* 320 x 256, 114 s */
#define CEC_SSTV_MARTIN2   3          /* 320 x 256, 58 s */
#define CEC_SSTV_SCOTTIE1  4          /* 320 x 256, 110 s */
#define CEC_SSTV_SCOTTIE2  5          /* 320 x 256, 71 s */
/* version 2 */
#define CEC_SSTV_ROBOT72   6
#define CEC_SSTV_ROBOT24   7          /* 320 x 120 */
#define CEC_SSTV_MARTIN3   8          /* 320 x 128 */
#define CEC_SSTV_MARTIN4   9
#define CEC_SSTV_SCOTTIE3  10
#define CEC_SSTV_SCOTTIE4  11
#define CEC_SSTV_SCOTTIEDX 12
#define CEC_SSTV_PD50      13
#define CEC_SSTV_PD90      14
#define CEC_SSTV_PD120     15         /* 640 x 496 sent: handed out 320 x 248 (the ISS) */
#define CEC_SSTV_PD160     16
#define CEC_SSTV_PD180     17
#define CEC_SSTV_PD240     18
#define CEC_SSTV_PD290     19         /* 800 x 616 sent: 320 x 308 */
#define CEC_SSTV_P3        20         /* Pasokon, 640 x 496 sent: 320 x 248 */
#define CEC_SSTV_P5        21
#define CEC_SSTV_P7        22
#define CEC_SSTV_SC2_180   23         /* Wraase SC2 */
#define CEC_SSTV_SC2_120   24
#define CEC_SSTV_SC2_60    25
#define CEC_SSTV_AVT24     26         /* AVT: no line syncs, timed from the VIS alone */
#define CEC_SSTV_AVT90     27
#define CEC_SSTV_AVT94     28
#define CEC_SSTV_BW8       29         /* black and white */
#define CEC_SSTV_BW12      30
#define CEC_SSTV_BW24      31
#define CEC_SSTV_BW36      32
#define CEC_SSTV_FAX480    33         /* 512 x 480 sent: 320 x 240 */
#define CEC_SSTV_NMODES    34         /* modes 1 .. CEC_SSTV_NMODES - 1 (version 1 Docks: 6) */

/* rx_begin flags (OR into mode) */
#define CEC_SSTV_PUSH      0x100      /* the app feeds the audio with rx_push (no receiver audio input) */
#define CEC_SSTV_NOAFC     0x200      /* v2: no tuning correction (AFC follows the VIS leader and the syncs, +-350 Hz) */
#define CEC_SSTV_VISONLY   0x400      /* v2, AUTO: a picture starts only with its VIS (not from line syncs alone) */
#define CEC_SSTV_HOLD      0x800      /* v2: hold the squelch open while a picture comes in (monitor), so a weak moment
                                         does not cut it; back as it was when the picture ends */

#define CEC_SSTV_W         320        /* line width of every mode */
#define CEC_SSTV_SET       960u       /* one line set */
#define CEC_SSTV_RX_MEM    1920u      /* rx_begin memory, the least: 2 line sets (bytes, app RAM) */
#define CEC_SSTV_RX_MEM2   7680u      /* v2: 8 line sets - the fast modes (B/W 8, Robot 24) finish several lines in one 213 ms
                                         audio block: with 2 sets the app loses lines (len / 960 sets are used, 2..8) */
#define CEC_SSTV_TX_MEM    1280u      /* tx_begin memory (bytes, app RAM); PD 50 / PD 90 need CEC_SSTV_TX_MEM2 */
#define CEC_SSTV_TX_MEM2   2560u
#define CEC_SSTV_HIST      24         /* rx_hist bins: 1000 .. 2500 Hz, 62.5 Hz each */

/* rx states */
#define CEC_SSTV_IDLE      0
#define CEC_SSTV_HUNT      1          /* waiting for a VIS header (AUTO) or the first line sync (fixed mode) */
#define CEC_SSTV_IMAGE     2          /* receiving a picture */

typedef struct {
    uint8_t  state;                   /* CEC_SSTV_IDLE / HUNT / IMAGE */
    uint8_t  mode;                    /* mode of the current / last picture (0 none yet) */
    uint16_t line;                    /* line being received */
    uint16_t lines;                   /* lines of the mode */
    uint16_t tone_hz;                 /* last measured audio tone (tuning aid) */
    uint16_t dropped;                 /* finished lines the app did not read in time */
    uint8_t  vis;                     /* last VIS code read (0 none) */
    uint8_t  tx_on;                   /* 1 while a transmission runs */
    uint16_t tx_line;                 /* line being sent */
    uint16_t pictures;                /* pictures started since rx_begin */
} cec_sstv_status_t;                  /* 16 bytes */

/* mode_info flags (v2) */
#define CEC_SSTV_MF_BW      0x01      /* black and white */
#define CEC_SSTV_MF_NOSYNC  0x02      /* no line syncs (AVT): received only with its VIS, slants with a clock error */
#define CEC_SSTV_MF_VISONLY 0x04      /* found only by its VIS (another mode has the same line timing) */
#define CEC_SSTV_MF_TXMEM2  0x08      /* transmitting needs CEC_SSTV_TX_MEM2 */

typedef struct {
    char     name[12];                /* "Martin M1" */
    uint16_t width, lines;            /* the picture handed out / asked for (width 320) */
    uint32_t ms;                      /* picture length without the VIS header */
    uint8_t  vis;
    uint8_t  flags;                   /* v2: CEC_SSTV_MF_* (0 on version 1 Docks) */
    uint8_t  pad[2];
} cec_sstv_mode_info_t;               /* 24 bytes */

/* v2: rx_status2. how the picture was found / how the last one ended */
#define CEC_SSTV_HOW_VIS    1
#define CEC_SSTV_HOW_SYNC   2         /* AUTO without its VIS: four line syncs at a mode's rhythm (the picture starts there) */
#define CEC_SSTV_HOW_FORCED 3         /* the mode the app set */
#define CEC_SSTV_END_DONE   1         /* every line */
#define CEC_SSTV_END_LOST   2         /* no line sync for ~6 s */
#define CEC_SSTV_END_CUT    3         /* a new VIS header started another picture */
#define CEC_SSTV_END_RESET  4         /* rx_reset / rx_begin */

typedef struct {
    uint8_t  state, mode, vis, how;   /* CEC_SSTV_IDLE / HUNT / IMAGE, mode, VIS, CEC_SSTV_HOW_* */
    uint16_t line, lines;             /* output line being received / of the picture */
    uint16_t tone_hz, pictures;       /* the audio tone now (smoothed); pictures started since rx_begin */
    uint16_t dropped, nosync;         /* lines the app read too late; periods since the last line sync */
    int16_t  afc_hz;                  /* the signal's offset (the receiver's mistuning, + = high) */
    int16_t  slant_ppm;               /* the sender's clock error the decoder follows */
    uint8_t  quality;                 /* 0..100 from the line syncs' noise (100 clean) */
    uint8_t  end;                     /* CEC_SSTV_END_*: how the last picture ended (0 none yet) */
    uint8_t  tx_on, hold;             /* a transmission runs; the squelch is held open for the picture */
    uint16_t tx_line, tx_lines;       /* line being sent, lines of the transmission */
    uint16_t tx_late;                 /* periods that started before the app's callback had filled their line */
    uint8_t  fsk_on, pad;             /* listening for the FSK ID after a picture (up to 4 s; fskid fills meanwhile) */
    char     fskid[12];               /* the last FSK ID heard after a picture ("" none) */
} cec_sstv_status2_t;                 /* 44 bytes */

/* v2: tx_begin2 */
#define CEC_SSTV_TX_PRE     0x01      /* 800 ms of 1900 / 1500 / 2300 Hz before the VIS (wakes squelches, VOX, repeaters) */
#define CEC_SSTV_TX_FSKID   0x02      /* fskid as an FSK ID after the picture (22 ms bits, 1900 / 2100 Hz) */
#define CEC_SSTV_TX_CWID    0x04      /* v3 (work11): fskid in CW after the picture (and the FSK ID): 1 s quiet, then 13 WPM at 800 Hz
                                         in the same transmission (the PTT is released after it, as MMSSTV); tx_ms counts it */
typedef struct {
    uint8_t  mode;                    /* 1 .. CEC_SSTV_NMODES - 1 */
    uint8_t  flags;                   /* CEC_SSTV_TX_* */
    uint8_t  power;                   /* PWR_HIGH / MID / LOW */
    uint8_t  level;                   /* audio level 1..100 % of full scale, 0 = the default (44 %) */
    uint32_t f10;                     /* TX frequency (10 Hz) */
    uint8_t *mem;                     /* app RAM: CEC_SSTV_TX_MEM, or CEC_SSTV_TX_MEM2 (mode_info CEC_SSTV_MF_TXMEM2) */
    uint32_t len;
    int    (*line)(int y, uint16_t *px);   /* as tx_begin: 320 RGB565 pixels of output line y (0 .. lines - 1) */
    char     fskid[12];               /* call sign for CEC_SSTV_TX_FSKID: A-Z 0-9 / - (10 characters) */
} cec_sstv_tx_t;                      /* 36 bytes */

typedef struct {
    cec_mod_hdr_t h;
    /* receive. mode = CEC_SSTV_AUTO or a mode, | CEC_SSTV_PUSH (v2: | NOAFC | VISONLY | HOLD).
       0 ok, -1 memory, -2 mode (AVT cannot be forced: it has no syncs), -3 busy (TX on) */
    int  (*rx_begin)(int mode, uint8_t *mem, size_t len);
    void (*rx_end)(void);                                               /* stop receiving */
    void (*rx_reset)(void);                               /* drop the picture, hunt again */
    void (*rx_push)(const uint16_t *s, int n);            /* CEC_SSTV_PUSH: 12-bit samples (0..4095) at 9600 Hz */
    /* the oldest finished line as RGB565, scaled to w pixels (1..320): its line number, -1 none. Call from the tick. */
    int  (*rx_line)(uint16_t *dst, int w);
    void (*rx_status)(cec_sstv_status_t *out);                          /* receive state: mode found, line, signal */
    int  (*mode_info)(int mode, cec_sstv_mode_info_t *out);   /* 0 ok, -2 no such mode */
    /* transmit (CEC_P_TX). line(y, px) fills 320 RGB565 pixels of line y; it runs in the main loop one line ahead
       (may read SPI / disk0); return < 0 to stop. 0 started, -1 memory, -2 mode, -3 busy, -4 not allowed */
    int  (*tx_begin)(int mode, uint8_t *mem, size_t len, int (*line)(int y, uint16_t *px), uint32_t f10, uint8_t power);
    bool (*tx_busy)(void);                                              /* a transmission is running */
    void (*tx_abort)(void);                                             /* stop the transmission now */
    /* --- version 1 ends here --- */
    /* version 2 (Dock 1.2, work9): 33 modes, AFC, pictures found from their line syncs, FSK ID, squelch hold */
    void (*rx_status2)(cec_sstv_status2_t *out);
    void (*rx_hist)(uint16_t out[CEC_SSTV_HIST]);         /* the tone histogram since the last call (a tuning scope), then cleared */
    int  (*tx_begin2)(const cec_sstv_tx_t *c);            /* the same codes as tx_begin */
    uint32_t (*tx_ms)(int mode, uint32_t flags, const char *fskid);   /* the whole transmission (ms), 0 = no such mode */
    /* --- version 2 ends here --- */
} cec_sstv_t;

#endif
