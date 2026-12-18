/* dklib.c - small runtime of every Dock component: module pointers, setting helpers, the libc bits gcc may call. */
#include "cec_sdk.h"

const cec_gfx_t *gfx;
const cec_key_t *keys;
const cec_radio_t *radio;
const cec_tx_t *tx;
const cec_bcast_t *bcast;
const cec_audio_t *audio;
const cec_gps_mod_t *gps;
const cec_uart_t *uart;
const cec_ftx_t *ftx;
const cec_wspr_t *wspr;
const cec_aprs_t *aprs;
const cec_sweep_mod_t *sweep;
const cec_disk_t *disk;
const cec_codec_t *codec;
const cec_font_mod_t *font;
const cec_sat_mod_t *sat;
const cec_math_t *mathf;
const cec_sysmod_t *sys;
const cec_skin_t *skin;
const cec_scope_t *scope;
const cec_decode_t *decode;
const cec_map_mod_t *wmap;
const cec_hfdec_t *hfdec;
const cec_dv_t *dv;
const cec_tlm_t *tlm;
const cec_qsolog_t *qsolog;
const cec_rfdec_t *rfdec;

void dk_modules(void)
{
    gfx = dk->mod(CEC_MOD_GFX, 1);     keys = dk->mod(CEC_MOD_KEY, 1);     radio = dk->mod(CEC_MOD_RADIO, 1);
    tx = dk->mod(CEC_MOD_TX, 1);       bcast = dk->mod(CEC_MOD_BCAST, 1);  audio = dk->mod(CEC_MOD_AUDIO, 1);
    gps = dk->mod(CEC_MOD_GPS, 1);     uart = dk->mod(CEC_MOD_UART, 1);    ftx = dk->mod(CEC_MOD_FTX, 1);
    wspr = dk->mod(CEC_MOD_WSPR, 1);   aprs = dk->mod(CEC_MOD_APRS, 1);    sweep = dk->mod(CEC_MOD_SWEEP, 1);
    disk = dk->mod(CEC_MOD_DISK, 1);   codec = dk->mod(CEC_MOD_CODEC, 1);  font = dk->mod(CEC_MOD_FONT, 1);
    sat = dk->mod(CEC_MOD_SAT, 1);     mathf = dk->mod(CEC_MOD_MATH, 1);   sys = dk->mod(CEC_MOD_SYS, 1);
    skin = dk->mod(CEC_MOD_SKIN, 1);
    scope = dk->mod(CEC_MOD_SCOPE, 1); decode = dk->mod(CEC_MOD_DECODE, 1); wmap = dk->mod(CEC_MOD_MAP, 1); hfdec = dk->mod(CEC_MOD_HFDEC, 1); dv = dk->mod(CEC_MOD_DV, 1);
    tlm = dk->mod(CEC_MOD_TLM, 1);
    qsolog = dk->mod(CEC_MOD_QSO, 1);
    rfdec = dk->mod(CEC_MOD_RFDEC, 1);
}

int dk_cfg(const char *key, int32_t def) { int i = dk->cfg_find(key); return i < 0 ? def : (int)dk->cfg_get(i); }
const char *dk_cfg_str(const char *key, char *buf, int n)
{
    int i = dk->cfg_find(key);
    if (n > 0) buf[0] = 0;
    if (i >= 0) dk->cfg_text(i, buf, n);
    return buf;
}

int dk_sprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap; va_start(ap, fmt);
    int r = dk->vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return r;
}

/* freestanding libc pieces (gcc emits calls to them for struct copies / clears) */
void *memset(void *d, int c, size_t n) { uint8_t *p = d; while (n--) *p++ = (uint8_t)c; return d; }
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *memmove(void *d, const void *s, size_t n)
{
    uint8_t *a = d; const uint8_t *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else { a += n; b += n; while (n--) *--a = *--b; }
    return d;
}
int memcmp(const void *x, const void *y, size_t n) { const uint8_t *a = x, *b = y; for (; n; n--, a++, b++) if (*a != *b) return *a - *b; return 0; }
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a - (uint8_t)*b; }
int strncmp(const char *a, const char *b, size_t n) { for (; n; n--, a++, b++) { if (*a != *b) return (uint8_t)*a - (uint8_t)*b; if (!*a) break; } return 0; }
__attribute__((weak)) char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)) { } return r; }
__attribute__((weak)) char *strcat(char *d, const char *s) { strcpy(d + strlen(d), s); return d; }
__attribute__((weak)) char *strchr(const char *s, int c) { for (; *s; s++) if (*s == (char)c) return (char *)s; return c ? 0 : (char *)s; }
char *strncpy(char *d, const char *s, size_t n) { size_t i = 0; for (; i < n && s[i]; i++) d[i] = s[i]; for (; i < n; i++) d[i] = 0; return d; }
