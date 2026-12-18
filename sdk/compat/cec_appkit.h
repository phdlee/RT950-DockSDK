/*
 * cec_appkit.h - (CEC App Store compatibility kit for the Dock) what an OLD app includes. Brings cec_app.h (the ABI), the global `api` pointer, the CEC_APP() macro,
 * small helpers, and the C library subset provided by sdk/lib/libapp.c (string functions, snprintf and float math
 * forwarded to the host - no newlib/libm is linked into apps).
 *
 *   #include "cec_appkit.h"
 *   static void init(void) { ... }                       // draw the first screen
 *   static void key(uint8_t type, uint8_t k) { ... }     // EV_PRESS / EV_LONG / EV_REPEAT / EV_RELEASE / EV_ENC
 *   static void tick(void) { ... }                       // called from the host main loop, keep it short
 *   static void stop(void) { ... }                       // before the host takes the screen back
 *   CEC_APP(init, key, tick, stop);
 */
#ifndef CEC_APPKIT_H
#define CEC_APPKIT_H
#include "cec_app.h"

extern const cec_api_t *api;

/* the app's entry points (any may be NULL except init) */
extern const void *const cec_app_cbptr;
extern void (*const cec_app_init)(void);
#define CEC_APP(init_fn, key_fn, tick_fn, exit_fn) \
    const cec_app_cb_t cec_app_callbacks = { (key_fn), (tick_fn), (exit_fn) }; \
    const void *const cec_app_cbptr = &cec_app_callbacks; \
    void (*const cec_app_init)(void) = (init_fn)
/* skin (face) app: KIND := skin in the Makefile, "type": "skin" in app.json (see SKIN_SDK.md) */
#define CEC_SKIN(init_fn, draw_fn, tick_fn, exit_fn)     const cec_skin_cb_t cec_skin_callbacks = { (draw_fn), (tick_fn), (exit_fn), (uint64_t)1u << CEC_SCR_MAIN };     const void *const cec_app_cbptr = &cec_skin_callbacks;     void (*const cec_app_init)(void) = (init_fn)
/* API 4: a skin that draws several Dock screens: screens = FACE_SCR_BIT(FACE_SCR_MAIN) | FACE_SCR_BIT(FACE_SCR_RADIO) */
#define CEC_SKIN_SCREENS(init_fn, draw_fn, tick_fn, exit_fn, screens_mask)     const cec_skin_cb_t cec_skin_callbacks = { (draw_fn), (tick_fn), (exit_fn), (screens_mask) };     const void *const cec_app_cbptr = &cec_skin_callbacks;     void (*const cec_app_init)(void) = (init_fn)
/* old services and audio apps are both a Dock "resident" (KIND := service / audio -> resident) */
#define CEC_SERVICE(init_fn, process_fn, tick_fn, key_fn, ctl_fn, exit_fn)     static const cec_res_cb_t cec_svc_callbacks = { 0, (process_fn), (tick_fn), (key_fn), (ctl_fn), (exit_fn) };     const void *const cec_app_cbptr = &cec_svc_callbacks;     void (*const cec_app_init)(void) = (init_fn)
#define CEC_AUDIO(init_fn, process_fn, tick_fn, exit_fn)     const cec_res_cb_t cec_audio_callbacks = { (process_fn), 0, (tick_fn), 0, 0, (exit_fn) };     const void *const cec_app_cbptr = &cec_audio_callbacks;     void (*const cec_app_init)(void) = (init_fn)

/* ---- C library subset (sdk/lib/libapp.c) ---- */
void  *memcpy(void *d, const void *s, size_t n);
void  *memmove(void *d, const void *s, size_t n);
void  *memset(void *d, int c, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strcpy(char *d, const char *s);
char  *strncpy(char *d, const char *s, size_t n);
extern int cec_entry;                         /* Dock entry id (package.json "entries" id) */
char  *strchr(const char *s, int c);
int    atoi(const char *s);
int    snprintf(char *buf, size_t n, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
int    vsnprintf(char *buf, size_t n, const char *fmt, va_list ap);
float  sinf(float), cosf(float), sqrtf(float), log10f(float), atan2f(float, float), expf(float), powf(float, float), floorf(float);
static inline float fabsf_(float x) { return x < 0 ? -x : x; }

/* ---- helpers ---- */
/* formatted text at (y, x); returns the end x */
int cec_printf(int y, int x, int font, uint16_t bg, uint16_t fg, const char *fmt, ...) __attribute__((format(printf, 6, 7)));
/* debug / test log: a line into the host's 512 B log ring (CECProg, emulator MCP app_log, apptest.py expect_log) */
void cec_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
/* simple pseudo random numbers (xorshift32) */
uint32_t cec_rand(void);

/* ---- host API version (v2 members: GPS details, serial ports, transmit audio) ----
   An app that needs v2 sets "api": 2 in app.json (older hosts refuse to start it). An app that only *prefers* v2
   keeps "api": 1 and checks at run time: */
#define CEC_HAS_V2() (api->version >= 2 && api->size >= (uint16_t)(offsetof(cec_api_t, vox_level) + sizeof(void *)))
/* API version 3: face (skins), rx_direct (audio apps), digital modes library (FT8 / FT4 / WSPR), utc() */
#define CEC_HAS_V3() (api->version >= 3 && api->size >= (uint16_t)(offsetof(cec_api_t, utc) + sizeof(void *)))
/* API version 4: skins for several host screens (event screen, face->screen(), face->bcast(), CEC_SKIN_SCREENS) */
#define CEC_HAS_V4() (api->version >= 4)
#define CEC_HAS_V5() (api->version >= 5 && api->size >= (uint16_t)(offsetof(cec_api_t, face_part) + sizeof(void *)))
/* API version 6: G.726 codec, TEMP area files (api->tmp_*), voice recorder / player (api->rec_*, api->play_*) */
#define CEC_HAS_V6() (api->version >= 6 && api->size >= (uint16_t)(offsetof(cec_api_t, play_pos_ms) + sizeof(void *)))
/* API version 7: services (api->tray_set, api->svc_ctl, api->svc_info) */
#define CEC_HAS_V7() (api->version >= 7 && api->size >= (uint16_t)(offsetof(cec_api_t, svc_info) + sizeof(void *)))
/* API version 8: fonts (api->font_open_asset / font_open_file / font_text / font_width, FONT_SDK.md), cpu_clock */
#define CEC_HAS_V8() (api->version >= 8 && api->size >= (uint16_t)(offsetof(cec_api_t, font_width) + sizeof(void *)))
/* API version 9: radio control and events (vfo_get / vfo_set / vfo_select, ch_*, ev_poll) */
#define CEC_HAS_V9() (api->version >= 9 && api->size >= (uint16_t)(offsetof(cec_api_t, ev_poll) + sizeof(void *)))
/* API version 10: DTMF transmission (api->dtmf_send / dtmf_busy / dtmf_abort) */
#define CEC_HAS_V10() (api->version >= 10 && api->size >= (uint16_t)(offsetof(cec_api_t, dtmf_abort) + sizeof(void *)))
/* API version 11: sweep and APRS data (api->sweep_*, api->aprs_*) */
#define CEC_HAS_V11() (api->version >= 11 && api->size >= (uint16_t)(offsetof(cec_api_t, aprs_beacon_now) + sizeof(void *)))
/* API version 13: shell (api->app_launch; services get every main screen key) */
#define CEC_HAS_V13() (api->version >= 13 && api->size >= (uint16_t)(offsetof(cec_api_t, app_launch) + sizeof(void *)))
/* LZ4: unpack a block made with sdk/tools/lz4pack.py (needs CEC_HAS_V5()); returns the bytes written or -1 */
static inline int cec_lz4(const void *src, int n, void *dst, int cap) { return api->lz4_decode(src, n, dst, cap); }

#endif
