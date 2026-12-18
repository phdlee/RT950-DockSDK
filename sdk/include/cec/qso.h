/* cec/qso.h - module QSO: the radio's contact log (work16, Dock 2026-12-02+). One log for everything: FT8 / FT4 contacts of the
   decode module, CW contacts found in the operator's own keying ("<their call> [DE] <my call>"), the QSO Log key (the operator
   types the call, the rest is filled: the last received signal, the time, the frequency, the mode) and apps.
   SPI 0x061000.. 32-byte records, append only, up to CW & Digital > QSO Log > Max Records (100 .. 1900; no space is reserved for it).
   The CEC RT-950 Manager reads it (page QSO log), writes an ADIF file and clears the radio's log. */
#ifndef CEC_QSO_H
#define CEC_QSO_H
#include "../cec_dock.h"

#define CEC_MOD_QSO CEC_FOURCC('Q', 'S', 'O', 'L')
#define CEC_QSO_VER 1u

enum { CEC_QM_FT8 = 0, CEC_QM_FT4, CEC_QM_CW, CEC_QM_FM, CEC_QM_AM, CEC_QM_DSB, CEC_QM_FCW, CEC_QM_OTHER, CEC_QM_NOW = 0xFF };
enum { CEC_QS_FT8 = 0, CEC_QS_CW = 1, CEC_QS_KEY = 2, CEC_QS_APP = 3 };      /* who logged it */
#define CEC_QSO_NO_TIME 0xFFFFFFFFu
#define CEC_QSO_NO_SIG  127

typedef struct {
    uint32_t f10;                      /* frequency, 10 Hz units (FT8 / FT4: the dial) */
    uint32_t utc_s;                    /* UTC seconds of the day, CEC_QSO_NO_TIME = unknown */
    uint8_t mode, src;                 /* CEC_QM_*, CEC_QS_* */
    char call[12];                     /* their call sign ("" = not known) */
    char grid[4];                      /* FT8 / FT4: their locator (not NUL terminated when 4 characters) */
    uint8_t day, mon, year;            /* UTC date (year 26 = 2026), 0 = unknown */
    int8_t sent, rcvd;                 /* FT8 / FT4: the reports in dB. Others: rcvd = the signal received in dBm (CEC_QSO_NO_SIG unknown) */
    uint8_t pad;
} cec_qso_t;                           /* 32 bytes */

typedef struct {
    cec_mod_hdr_t h;
    int  (*count)(void);                                 /* contacts in the log */
    int  (*max)(void);                                   /* the setting Max Records */
    bool (*get)(int i, cec_qso_t *out);                  /* i = 0 the oldest */
    /* add a contact: utc_s CEC_QSO_NO_TIME -> now when the time is known (GPS / the slot clock); f10 0 -> the slot's frequency;
       mode CEC_QM_NOW -> the slot's mode; rcvd CEC_QSO_NO_SIG -> the last signal received (if within 10 minutes).
       0 ok, -1 the log is full (Max Records), -2 bad record (no call sign) */
    int  (*add)(const cec_qso_t *q);
    /* the last received signal: the peak of the last time the squelch was open (dBm); false = none yet */
    bool (*last_signal)(int8_t *dbm, uint32_t *age_ms);
    /* --- version 1 ends here --- */
} cec_qsolog_t;

#endif
