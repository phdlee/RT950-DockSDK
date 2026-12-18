/*
 * cec_sdk.h - everything an app package needs: the Dock ABI, every module header, and small helpers.
 *
 *   #include "cec_sdk.h"
 *   static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .exit = on_exit };
 *   const void *dock_main(int entry) { dk_modules(); draw(); return &CB; }
 *
 * dk_modules() fills the module pointers below (NULL = the Dock has no such module / too old); an app that wants to
 * save RAM can instead ask for the few tables it uses with DK_MOD(type, id, ver).
 */
#ifndef CEC_SDK_H
#define CEC_SDK_H
#include "cec_dock.h"
#include "cec/types.h"
#include "cec/gfx.h"
#include "cec/key.h"
#include "cec/radio.h"
#include "cec/tx.h"
#include "cec/bcast.h"
#include "cec/audio.h"
#include "cec/gps.h"
#include "cec/uart.h"
#include "cec/ftx.h"
#include "cec/wspr.h"
#include "cec/aprs.h"
#include "cec/sweep.h"
#include "cec/probe.h"
#include "cec/disk.h"
#include "cec/codec.h"
#include "cec/font.h"
#include "cec/sat.h"
#include "cec/math.h"
#include "cec/sys.h"
#include "cec/skin.h"
#include "cec/sstv.h"
#include "cec/scope.h"
#include "cec/decode.h"
#include "cec/map.h"
#include "cec/hfdec.h"
#include "cec/dv.h"
#include "cec/tlm.h"
#include "cec/qso.h"
#include "cec/rfdec.h"
#include "cec/pkg.h"                     /* work41 (Dock 1.8): the package pool for app managers - DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1), not in dk_modules() */

#ifndef CEC_HOST
/* the component's entry: called once from start() with the entry id of the launch entry (package.json "entries" id);
   returns the callbacks of its kind */
const void *dock_main(int entry);

/* module pointers, filled by dk_modules() (sdk/lib/dklib.c). Not declared for old apps built with the compatibility kit
   (CEC_COMPAT, sdk/compat): their own variables may have these names */
#ifndef CEC_COMPAT
extern const cec_gfx_t *gfx;
extern const cec_key_t *keys;
extern const cec_radio_t *radio;
extern const cec_tx_t *tx;
extern const cec_bcast_t *bcast;
extern const cec_audio_t *audio;
extern const cec_gps_mod_t *gps;
extern const cec_uart_t *uart;
extern const cec_ftx_t *ftx;
extern const cec_wspr_t *wspr;
extern const cec_aprs_t *aprs;
extern const cec_sweep_mod_t *sweep;
extern const cec_disk_t *disk;
extern const cec_codec_t *codec;
extern const cec_font_mod_t *font;
extern const cec_sat_mod_t *sat;
extern const cec_math_t *mathf;
extern const cec_sysmod_t *sys;
extern const cec_skin_t *skin;
extern const cec_scope_t *scope;      /* spectrum / waterfall (Dock 2026-11-28+) */
extern const cec_decode_t *decode;    /* FT8 / FT4 / WSPR service */
extern const cec_map_mod_t *wmap;     /* world map */
extern const cec_hfdec_t *hfdec;      /* CW / RTTY / WEFAX / time stations (Dock 2026-11-28+) */
extern const cec_dv_t *dv;            /* DMR / D-STAR / YSF / P25 signalling (Dock 2026-11-29+, 0 on older) */
extern const cec_qsolog_t *qsolog;    /* the contact log (Dock 2026-12-02+, 0 on older) */
extern const cec_rfdec_t *rfdec;      /* RF Hack decoders: POCSAG, ACARS, SAME, DTMF, Selcall, tones, OOK / FSK (Dock 2026-12-02+) */
extern const cec_tlm_t *tlm;          /* satellite telemetry, AX.25 1200 (Dock 2026-11-30+, 0 on older) */
#include "cec/fentry.h"                  /* work20: the common frequency entry (digits, * = MHz done, # = done) */
#endif
void dk_modules(void);

/* helpers */
#define dk_log(...) dk->log(__VA_ARGS__)
int  dk_cfg(const char *key, int32_t def);                 /* a number setting by key (def when the package has no such key) */
const char *dk_cfg_str(const char *key, char *buf, int n); /* a text setting by key ("" when none) */
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int   memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int   strcmp(const char *a, const char *b);
int   strncmp(const char *a, const char *b, size_t n);
char *strncpy(char *d, const char *s, size_t n);
char *strcpy(char *d, const char *s);
char *strcat(char *d, const char *s);
char *strchr(const char *s, int c);
int   dk_sprintf(char *buf, size_t n, const char *fmt, ...);   /* = dk->vsnprintf: %d %u %x %s %c %ld - not %f (restarts the radio on Docks up to 1.8) */
#endif
#endif
