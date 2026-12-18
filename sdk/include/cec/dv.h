/* cec/dv.h - module DV: digital voice signalling decoder as a Dock service (work9). What the voice codecs carry besides the
   voice: who calls whom, the colour code / time slot, talker alias, short messages - for DMR (Tier II, repeater and simplex),
   D-STAR (header, slow data text) and, detected by their frame sync, System Fusion (YSF / C4FM) and P25 Phase 1 (NAC).
   No voice: AMBE is not decoded.
   The receiver is the app's (radio->rx_tune RX_FM on the frequency); while the module runs the Dock reads the receiver audio
   at 24 kHz with the BK4829's audio filters off (the FM demodulator's output as it is: the "discriminator"), recovers the
   4800 symbol / bit clock, finds the frame syncs and decodes; the audio interrupt only copies each block into a 340 ms ring
   (8 bit) in the app's memory and the Dock decodes in its main loop - an app that holds the main loop longer than ~300 ms
   (one big redraw) loses audio: draw a part per tick. The results wait in the app's memory.
   One audio decoder at a time: not with the decode (FT8) or hfdec modules. */
#ifndef CEC_DV_H
#define CEC_DV_H
#include "../cec_dock.h"

#define CEC_MOD_DV CEC_FOURCC('D', 'V', 'S', 'C')
#define CEC_DV_VER 2u   /* 2 (2026-12-10): detect() - the Dock's own DV Detect; voice() - the D-STAR AMBE frames (the app decodes them) */

enum { CEC_DV_NONE = 0, CEC_DV_DMR = 1, CEC_DV_DSTAR = 2, CEC_DV_YSF = 3, CEC_DV_P25 = 4, CEC_DV_N };
/* what an event says */
enum {
    CEC_DVK_CALL = 1,      /* a call starts (DMR voice LC header / embedded LC, D-STAR header): src -> dst, from -> to */
    CEC_DVK_END = 2,       /* the call ended (terminator, D-STAR end, or no more frames) */
    CEC_DVK_ALIAS = 3,     /* DMR talker alias of the caller: text */
    CEC_DVK_TEXT = 4,      /* a message: D-STAR slow data text, DMR short data / SMS (text = the printable part) */
    CEC_DVK_DATA = 5,      /* DMR data header: src -> dst, op = the data format (DPF), text "n blocks" */
    CEC_DVK_CSBK = 6,      /* DMR control block: op = CSBKO, src / dst when it has them */
    CEC_DVK_SYNC = 7,      /* a protocol heard (YSF, P25 with nac, DMR idle / data the decoder did not read) */
    CEC_DVK_LOG = 8,       /* work30, only with set(CEC_DVP_LOG, 1): an analysis line in text. D-STAR: "HDR sync eN", "HDR ok|BAD fix N
                              fl XX [@-1] [eq2]" (the bits the Viterbi fixed, the start moved, equalised again; the calls it read, also
                              when bad, in from / to / via), "late entry", "SF n sync eN sd <block types>", "MSG n/4", "GPS <line>",
                              "SLOW HDR CRC ok" (the header in the slow data), "SD <hex>", "sync missed", "END (why), N frames".
                              D-STAR bits go through an equaliser trained on each sync (the RT-950's audio bends GMSK) */
};
enum { CEC_DVF_GROUP = 1, CEC_DVF_BS = 2, CEC_DVF_OK = 4, CEC_DVF_LATE = 8, CEC_DVF_DETECT = 16 };   /* talk group, repeater downlink, CRC good, joined late; DETECT (work29): only recognised by its repeating syncs, nothing decoded (DMR / D-STAR on this radio's audio) */

typedef struct {
    uint8_t proto, kind, slot, cc;     /* CEC_DV_*, CEC_DVK_*, DMR time slot 1 / 2 (0 = simplex / not known), DMR colour code */
    uint8_t flags, op;                 /* CEC_DVF_*, DMR FLCO / CSBKO / DPF, D-STAR flag byte 1, P25 DUID */
    uint16_t nac;                      /* P25 network access code */
    uint32_t src, dst;                 /* DMR radio IDs (dst = the talk group with CEC_DVF_GROUP) */
    uint32_t ms;                       /* millis() when heard */
    char from[14];                     /* D-STAR "MYCALL  /SUFX" */
    char to[10];                       /* D-STAR YOUR call ("CQCQCQ") */
    char via1[10], via2[10];           /* D-STAR RPT1, RPT2 */
    char text[32];                     /* alias / message / "3 blocks" */
} cec_dv_ev_t;                         /* 96 bytes */

typedef struct {
    uint8_t running, proto, sync, sig; /* on, the protocol heard now (CEC_DV_NONE = nothing), frame locked, eye quality 0..100 */
    uint8_t inv, cc, active, pad;      /* the audio is inverted, DMR colour code, calls on: bit 0 TS1 / simplex, 1 TS2, 2 D-STAR */
    int16_t offset_hz, level;          /* carrier offset (Hz, estimate from the DMR levels), the outer symbol level (ADC counts) */
    uint32_t frames, errors, events;   /* frames read, frames with a bad CRC, events since start */
    uint32_t src[2], dst[2];           /* DMR: the call on TS1 (or simplex) / TS2 now (0 = none) */
    uint8_t group[2], pad2[2];         /* DMR: the call is a talk group call */
    char my[14], ur[10];               /* D-STAR: the call now */
    char alias[2][12];                 /* DMR: the talker alias of the caller per slot ("" = none yet) */
} cec_dv_state_t;                      /* 92 bytes */

/* version 2 (2026-12-10): the Dock's DV Detect (CW & Digital > DV Detect: On). On the main screen, with no app running, the Dock looks at
   the receiver's audio spectrum; when it looks like a digital voice modem it runs this decoder itself (in the 224 KB SRAM) while the
   squelch is open and keeps what it found. A skin shows it with detect(); nothing to start or stop. */
enum { CEC_DVD_IDLE = 0,      /* nothing to show */
       CEC_DVD_LISTEN = 1,    /* the spectrum looked digital, the decoder looks for a frame sync (proto 0) */
       CEC_DVD_LIVE = 2,      /* proto heard now (sync locked or recently) */
       CEC_DVD_HELD = 3,      /* the signal ended: the last result, kept until 5 s after the squelch closed */
       CEC_DVD_GUESS = 4 };   /* digital by the spectrum only (no 224 KB SRAM mode: the decoder cannot run) */
typedef struct {
    uint8_t state, proto, sync, sig;   /* CEC_DVD_*, CEC_DV_* (now or last), frame locked now, eye quality 0..100 */
    uint8_t has_call, group, slot, cc; /* a call was decoded (DMR src / dst or D-STAR from / to), DMR talk group, time slot, colour code */
    uint16_t calls;                    /* calls decoded during this signal */
    uint16_t canvas_rows;              /* rows of a 240 px canvas usable now, 0 = no limit: while the decoder runs without the 224 KB SRAM
                                          mode it borrows the canvas tail (as an app does) - a skin draws in bands of at most this */
    uint32_t src, dst;                 /* DMR radio IDs (dst = talk group with group) */
    uint32_t age_ms;                   /* since proto was last heard */
    uint32_t seq;                      /* changes whenever something here changes (redraw) */
    uint32_t f10;                      /* the frequency it was heard on */
    char from[14], to[10];             /* D-STAR MY ("CALL    /SUFX"), UR */
    char via1[10], via2[10];           /* D-STAR RPT1, RPT2 */
    char text[24];                     /* DMR talker alias / D-STAR slow data message ("" = none) */
} cec_dv_detect_t;                     /* 116 bytes */

/* voice() records (v2): 10 bytes each - [0] flags, [1..9] the 72 AMBE bits of one 20 ms D-STAR voice frame, bit i (0..71) of the
   frame in byte 1 + i / 8, bit i % 8, in the order they came off the air (the decoder's own interleave table orders them) */
enum { CEC_DVVF_START = 1,     /* the first frame of a call (after a header or a late entry) */
       CEC_DVVF_END = 2 };     /* the call ended: no bits in this record */

/* set() */
enum {
    CEC_DVP_MONITOR = 0,   /* 1 = the speaker plays the receiver (the data noise), 0 = muted (default) */
    CEC_DVP_POLARITY = 1,  /* 0 = find it (default), 1 = normal, 2 = inverted */
    CEC_DVP_CLEAR = 2,     /* forget the calls and the events */
    CEC_DVP_LOG = 3,       /* work30: 1 = also CEC_DVK_LOG events (read events() every tick: 16 are kept), 0 = off (default); -1 on an
                              older Dock */
    CEC_DVP_VOICE = 4,     /* 1 = keep the D-STAR voice frames for voice() (v2); 0 = not (default). Version 1 Docks decoded AMBE
                              themselves here; since 2026-12-10 the AMBE decoder is the app's (licence: DV Scanner carries mbelib) */
    CEC_DVP_R43TEST = 5,   /* 2026-12-10 field test: 1 = the BK4829 RF filter (REG_43) cycles 4 widths, 15 s each; the DMR sync quality and the
                              decodes of each step as CEC_DVK_LOG lines ("R43 4828 rr812 ok3 bad41") and in the Dock log; 0 = off */
};

typedef struct {
    cec_mod_hdr_t h;
    uint32_t (*mem_bytes)(void);                        /* ~18 KB: the decoder ~10 KB + the audio ring 8 KB */
    /* 0 ok, -1 bad memory (not the app's, not 8 aligned), -2 too small, -3 busy (decode / hfdec runs) */
    int  (*start)(uint8_t *mem, uint32_t len);
    void (*stop)(void);                                   /* end it and give the app's memory back (also done when the app ends) */
    void (*state)(cec_dv_state_t *out);                    /* what it is doing now: copied into *out */
    int  (*events)(cec_dv_ev_t *out, int max);          /* the events since the last call, oldest first; returns the count. out in the
                                                           app's RAM (a static array: the stack is not; 0 otherwise); 16 are kept (12 before work30) */
    /* the last n (<= 128) symbol values for a symbol scope: -127..127 (the outer levels at about +-96, the inner +-32), 0 = none */
    int  (*scope)(int8_t *out, int n);                  /* out in the app's RAM (static) */
    int  (*set)(int param, int value);                  /* CEC_DVP_*: 0 ok, -1 bad */
    /* --- version 1 ends here --- */
    int  (*detect)(cec_dv_detect_t *out);            /* v2: the Dock's DV Detect now (above); returns out->state. Any context, no perms */
    int  (*voice)(uint8_t *out, int max);            /* v2: up to max voice records (10 bytes each, CEC_DVVF_*) since the last call, oldest
                                                        first; out in the app's RAM. Needs set(CEC_DVP_VOICE, 1); 32 are kept (640 ms) */
    /* --- version 2 ends here --- */
} cec_dv_t;

#endif
