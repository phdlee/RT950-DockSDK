/* cec/hfdec.h - module HFDEC: HF text / picture / time decoders as a Dock service - CW (Morse), RTTY (Baudot), WEFAX (weather
   fax pictures) and time signal stations (WWV / WWVH / BPM / RWM / HLA: second ticks, minute mark, the WWV time code).
   The app lends the memory and says start; the Dock takes the receiver audio in its interrupt (no sample is lost while the app
   draws), demodulates and keeps the result: characters for text(), picture rows it draws itself (draw()), the station's time.
   A time lock also sets the Dock's slot clock for FT8 / FT4 / WSPR (module decode) when there is no GPS.
   CWM (version 2): up to 4 CW signals at once, each on its own tone (found by itself, 300..2300 Hz), each with its own text.
   CW (work25, Dock 2026-12-06): the noise is measured beside the tone in the same filter (a true SNR, noise alone stays
   silent), a text gate in both modes (3 valid letters open it; E / T alone are held, 3 in a row = noise), the speed from
   the dit / dah clusters of the last marks.
   One decoder at a time; the receiver mode is the app's (CW / USB / LSB for CW and RTTY, USB 1.9 kHz below the WEFAX
   carrier, AM for the time stations). Decoders of the decode module (FT8 ...) and this one do not run together. */
#ifndef CEC_HFDEC_H
#define CEC_HFDEC_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_HFDEC CEC_FOURCC('H', 'F', 'D', 'C')
#define CEC_HFDEC_VER 2u

enum { CEC_HF_CW = 0, CEC_HF_RTTY = 1, CEC_HF_WEFAX = 2, CEC_HF_TIME = 3, CEC_HF_CWM = 4, CEC_HF_N };   /* CWM: version 2 */

/* set() parameters (value; 0 = automatic where it says so) */
enum {
    CEC_HFP_TONE = 0,      /* CW tone / RTTY centre / WEFAX centre Hz (0 = find it; WEFAX default 1900) */
    CEC_HFP_WPM = 1,       /* CW speed WPM (0 = follow the sender) */
    CEC_HFP_BAUD = 2,      /* RTTY baud x 100 (4545 default, 5000, 7500, 10000) */
    CEC_HFP_SHIFT = 3,     /* RTTY shift Hz (170 default, 425, 450, 850) */
    CEC_HFP_REVERSE = 4,   /* RTTY: 1 = mark / space swapped (LSB, some stations) */
    CEC_HFP_LPM = 5,       /* WEFAX lines per minute (120 default, 60, 90, 240) */
    CEC_HFP_SLANT = 6,     /* WEFAX: clock error in ppm (+ = the picture leans right; the radio's crystal), -2000..2000 */
    CEC_HFP_PHASE = 7,     /* WEFAX: move the picture left by n pixels (0..w-1); the phasing lines set it by themselves */
    CEC_HFP_AUTO = 8,      /* WEFAX: 1 = the start tone (300 Hz APT) clears the picture, the stop tone (450 Hz) pauses (default 1) */
    CEC_HFP_CLEAR = 9,     /* clear the text / the picture now */
    CEC_HFP_SQUELCH = 10,  /* CW / RTTY: signal over the noise before characters come out, dB (default 8 CW - work25: the peak SNR
                              in the CW filter against the noise measured beside the tone; 4 RTTY) */
    CEC_HFP_ASPECT = 11,   /* WEFAX (Dock 2026-12-02): scan lines per picture row x 100 (100 = every line a row, the old look);
                              0 = square pixels for the width (default: 1810 pixels a line / w, 754 for w = 240) */
};

enum { CEC_HFT_SECOND = 1, CEC_HFT_MINUTE = 2, CEC_HFT_TOD = 4, CEC_HFT_DAY = 8 };   /* time: what is known */
typedef struct {
    uint8_t mode, running, sync, sig;  /* CEC_HF_*, on, locked (CW tone / RTTY frame / WEFAX phased + receiving / time second), signal 0..100 */
    uint16_t tone_hz;                  /* the tone it listens to (CW tone, RTTY centre, WEFAX: the measured mean tone) */
    uint16_t speed;                    /* CW WPM x 10, RTTY baud x 100, WEFAX LPM */
    int8_t level_db, snr_db;           /* audio level dBFS, signal over noise dB */
    uint16_t rows;                     /* WEFAX: picture rows received since the last clear */
    uint32_t chars;                    /* characters out since start */
    uint8_t t_valid;                   /* TIME: CEC_HFT_* known */
    uint8_t t_hh, t_mm, t_ss;          /* TIME: the station's UTC now (hh:mm only with CEC_HFT_TOD) */
    uint16_t t_doy, t_ms;              /* TIME: day of the year (CEC_HFT_DAY), ms into the second now */
    uint16_t t_ticks;                  /* TIME: second ticks heard */
    char station[6];                   /* TIME: "WWV" "WWVH" "BPM" "RWM" "HLA" or "" ; WEFAX "APT" while a start / stop tone sounds */
    uint8_t phase, pad[3];             /* WEFAX: the picture shift now (px) */
} cec_hf_state_t;                      /* 36 bytes */

typedef struct {                       /* a CWM channel (chans) */
    uint8_t id;                        /* 0 = free; a new number for every new signal (wraps, never 0) */
    uint8_t sync, sig; int8_t snr;     /* hearing Morse, signal 0..100, over the noise dB */
    uint16_t tone_hz, speed;           /* its tone, WPM x 10 */
    uint32_t chars;                    /* characters so far */
    uint16_t quiet_ds, pad;            /* 0.1 s since its last mark (it is let go after 8 s of nothing) */
} cec_hf_chan_t;                       /* 16 bytes */

typedef struct {
    cec_mod_hdr_t h;
    /* memory start() needs: CW ~0.9 KB, CWM ~5 KB (4 channels), RTTY ~2 KB, TIME ~0.6 KB, WEFAX the w x h picture of 16 grey levels (w * h / 2) + ~0.7 KB */
    uint32_t (*mem_bytes)(int mode, int w, int h);
    /* start a decoder: 0 ok, -1 bad mode / size, -2 memory too small (app RAM), -3 busy (the decode module runs).
       w x h = the WEFAX picture (w 64..240 pixels per row, h rows kept); CWM: w = channels 1..4 (0 = 4); the others ignore them */
    int  (*start)(int mode, uint8_t *mem, uint32_t len, int w, int h);
    void (*stop)(void);                                   /* end it and give the app's memory back (also done when the app ends) */
    void (*state)(cec_hf_state_t *out);                    /* what it is doing now: copied into *out */
    /* the characters decoded since the last call ('\n' new line; CW prosigns as <AR> <SK> <BT> <KN>; TIME a line per minute:
       "12:34 UTC WWV"); returns the count */
    int  (*text)(char *out, int max);
    int  (*set)(int param, int value);           /* CEC_HFP_*: 0 ok, -1 bad */
    /* WEFAX: the picture at (y, x), w x h straight to the LCD (h <= the rows kept; newest row at the bottom once full, then it
       scrolls up). full = 0 draws only the rows that came since the last call (unless it scrolled), 1 everything. 0 = drawn,
       -1 nothing to draw */
    int  (*draw)(int y, int x, int w, int h, int full);
    bool (*utc)(cec_utc_t *out);                 /* TIME: the station's clock (ms_of_day valid with CEC_HFT_TOD), false = none */
    /* --- version 1 ends here --- */
    /* version 2 (Dock 2026-11-30+): CWM */
    int  (*chans)(cec_hf_chan_t *out, int max);  /* the channels (free ones have id 0); returns how many slots were filled */
    int  (*chan_text)(int i, char *out, int max);/* the characters of channel slot i since the last call (as text()) */
    /* --- version 2 ends here --- */
} cec_hfdec_t;

#endif
