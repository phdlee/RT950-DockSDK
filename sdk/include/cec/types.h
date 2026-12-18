/* cec/types.h - data types shared by the Dock API modules (taken over from the CEC App Store ABI v17, same layouts). */
#ifndef CEC_TYPES_H
#define CEC_TYPES_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
typedef struct {
    bool fix, time_valid;
    int32_t lat, lon;          /* 1e-6 degrees */
    int32_t alt_m;
    uint16_t speed_kn10, course;
    uint8_t hh, mm, ss, day, mon, year, sats;
    uint16_t msec;
} cec_gps_t;

/* ---- API version 2 types ---- */
/* one satellite in view (NMEA GSV) */
/* SW station list entry (api->sw_station, API 5) */
typedef struct {
    uint16_t start, end;             /* schedule, UTC hhmm */
    uint8_t on_air, pad;             /* on air now (UTC + weekday of the radio's clock) */
    char name[23];
    char lang[13];
} cec_sw_info_t;
/* a station of the shortwave list (bcast module v2): itu = the transmitter's country (EiBi ITU code, "" = unknown, lists from Manager 0.5) */
typedef struct {
    uint16_t khz, start, end;          /* kHz; schedule UTC hhmm */
    uint8_t days, power, flags, on_air;   /* days bit0 Monday (0 daily), power kW, flags bit0 DRM, on air now */
    char name[23];
    char lang[13];
    char itu[4];
} cec_sw_rec_t;
/* an FM broadcast station (bcast module v3, disk0 "fmlist.db" from the Manager's FM stations page) */
typedef struct { uint32_t khz; char name[21]; char info[9]; uint16_t pad; } cec_fm_rec_t;   /* khz 98100 = 98.1 MHz; info = language / city */
typedef struct {
    uint8_t prn;                     /* NMEA satellite id */
    uint8_t elev;                    /* elevation 0..90 degrees */
    uint16_t azim;                   /* azimuth 0..359 degrees */
    uint8_t snr;                     /* C/N0 dB-Hz, 0 = not tracked */
    uint8_t used;                    /* 1 = used in the position fix (GSA) */
    char sys;                        /* 'P' GPS, 'L' GLONASS, 'A' Galileo, 'B' BeiDou, 'Q' QZSS */
    uint8_t reserved;
} cec_gps_sat_t;
/* fix quality (NMEA GSA / GGA) */
typedef struct {
    uint8_t fix_mode;                /* 1 no fix, 2 = 2D, 3 = 3D, 0 = the module sends no GSA */
    uint8_t sats_used, sats_view;    /* GGA satellites used, satellites in the GSV table */
    uint8_t nused;                   /* entries in used_prn */
    uint16_t pdop, hdop, vdop;       /* x 100 (125 = 1.25), 0 = unknown */
    uint8_t used_prn[16];            /* PRNs of the fix */
    uint32_t nmea_lines;             /* sentences received since GPS power on */
} cec_gps_info_t;
/* ---- API version 3 types ---- */
#ifndef CEC_HOST
enum { FTX_FT8 = 0, FTX_FT4 = 1 };
#endif
typedef struct { char text[36]; int8_t snr; int8_t dt10; uint16_t freq; int16_t score; } cec_ftx_line_t;   /* = host ftx_line_t */
typedef struct { char text[24]; int8_t snr; int8_t dt10; uint16_t freq; } cec_wspr_line_t;                 /* = host wspr_line_t */
typedef struct { uint8_t hh, mm, ss, day, mon, year; uint16_t ms; uint32_t ms_of_day; } cec_utc_t;
enum { RXD_NORMAL = 0, RXD_LOW = 1, RXD_OFF = 2 };

/* skins (face apps): one draw event per part of a host screen. The host calls draw() instead of drawing the part
   itself; face->classic(e) draws the built-in OEM look of the same part.
   API 4: one skin can draw several host screens. The event carries the screen number (FACE_SCR_*); the skin declares
   the screens it draws (CEC_SKIN_SCREENS); the host draws the other screens itself (classic look). */
/* Dock: the screen numbers are the Dock screen ids (CEC_SCR_* in cec_dock.h) */
enum {
    FACE_SCR_MAIN = 0,   /* = CEC_SCR_MAIN: main (VFO) screen */
    FACE_SCR_RADIO = 2,  /* = CEC_SCR_RADIO: broadcast receiver (Si4732: FM / AM LW MW SW / SSB / CW) */
};
#define FACE_SCR_BIT(n)  ((uint64_t)1u << (n))
enum {
    FACE_ALL = 0,        /* whole screen. Main: then the parts follow as separate events (status, vfo x3, bottom).
                            Radio: y 28..319 (status bar is a separate event) */
    FACE_STATUS = 1,     /* status bar y 0..27 (battery, GPS time, icons) */
    FACE_BATTERY = 2,    /* battery icon only (own canvas) */
    FACE_LOCK = 3,       /* key lock icon in the bottom bar */
    FACE_BOTTOM = 4,     /* bottom bar y 294..319 */
    FACE_VFO = 5,        /* VFO block vfo (flags + panel + meter) */
    FACE_FLAGS = 6,      /* VFO flag row (power, tones, narrow, shift ...) */
    FACE_PANEL = 7,      /* VFO frequency / name panel */
    FACE_METER = 8,      /* RSSI / TX bar: kind 0 RSSI, 1 TX, 2 = RSSI level change; level 0..10; full */
    FACE_PLUS = 9,       /* "+NN" over S9 next to the meter: level = NN (0 = clear) */
    FACE_PANELS = 10,    /* the three VFO blocks (after a repeat / scan) */
    FACE_REPEAT = 11,    /* cross band repeat screen: vfo = source */
    FACE_N,
    /* broadcast receiver screen (FACE_SCR_RADIO); FACE_ALL / FACE_STATUS / FACE_LOCK / FACE_BOTTOM also come here */
    FACE_R_FRAME = 16,   /* frequency + name + parameter row (band, mode, memory mode changed) */
    FACE_R_FREQ = 17,    /* frequency (tuned, seek done, entry finished / cancelled) */
    FACE_R_NAME = 18,    /* memory name / SW station bar */
    FACE_R_PARAMS = 19,  /* STEP / BW / LNA / BFO row: kind = selected item (0 none, 1 STEP, 2 BW, 3 LNA, 4 BFO) */
    FACE_R_METER = 20,   /* signal: level = meter level (0..9 S, 10.. = S9+10 dB ...), full = level changed
                            (sent every ~180 ms with fresh RSSI / SNR; classic redraws only when full) */
    FACE_R_ENTRY = 21,   /* digits being typed: kind 0 frequency, 1 memory number */
    FACE_R_SEEK = 22,    /* seek started (the frequency follows when it stops) */
    FACE_R_N
};
struct cec_face_ev {
    uint8_t part;        /* FACE_* */
    uint8_t vfo;         /* 0..2 */
    uint8_t kind;        /* FACE_METER: 0 RSSI, 1 TX, 2 RSSI update */
    uint8_t full;        /* FACE_METER: whole bar (else only the level changed) */
    uint16_t level;
    uint8_t ui_mode;     /* host UI mode: 0 = main (VFO) screen; on FACE_SCR_MAIN other values = a host screen (menu,
                            scan ...) uses this part at its classic place - call face->classic(e) when unsure */
    uint8_t screen;      /* Dock screen id (CEC_SCR_MAIN / CEC_SCR_RADIO) */
};
#ifndef CEC_FACE_EV_T_DEFINED
#define CEC_FACE_EV_T_DEFINED
typedef struct cec_face_ev cec_face_ev_t;
#endif
typedef struct {
    uint32_t rx_f10, tx_f10;         /* 10 Hz units */
    char name[13];                   /* channel name ("" = none) */
    uint8_t ch_mode;                 /* 1 = memory channel */
    uint16_t ch;                     /* channel index (0 based) */
    uint8_t power;                   /* 0 high 1 mid 2 low */
    uint8_t narrow, mod, dir, rev, enc, scramble;
    uint8_t rx_tone_type, tx_tone_type;   /* 0 none, 1 CTCSS, 2+ DCS */
    uint8_t disp;                    /* channel display: 0 name, 1 frequency, 2 number, 3 VFO mode */
    uint8_t selected;                /* the current VFO (shown highlighted) */
    uint8_t sb;                      /* Dock 2026-12-02 (was padding): with Radio > Fake Mode on, mod 2 (DSB) is shown as 1 USB / 2 LSB;
                                        0 = plain DSB (Fake Mode off). Fake Mode also sends AM like USB. Show "USB" / "LSB" for it */
    uint16_t zone;
} cec_vfo_info_t;
typedef struct {
    uint8_t cur, rx_vfo, tx_vfo;     /* VFO indexes */
    uint8_t tx, sq_open;             /* transmitting, receiver squelch open */
    uint8_t rssi_raw, s_level;       /* S-meter: raw and 0..10 bars as the classic meter */
    uint8_t plus;                    /* dB over S9 (0, 10, 20 ...) */
    uint8_t dual_watch, single, locked, monitor, scanning;
    uint8_t batt_level;              /* classic icon index 0..4: 3 = full, 2, 1, 0 = low, 4 = empty (cec_batt_gauge() makes 0..4 with 4 = full) */
    uint16_t batt_dv;                /* battery 0.1 V */
    uint8_t bluetooth, vox, aprs, xband, battery_save;
    uint8_t gps_fix, gps_time, gps_hh, gps_mm;   /* status bar clock (local time) */
    uint8_t ui_mode;
} cec_radio_info_t;
/* broadcast receiver state (face->bcast, API 4) */
enum { BC_FM = 0, BC_AM = 1, BC_LSB = 2, BC_USB = 3, BC_CW = 4 };
typedef struct {
    uint8_t mode;                    /* BC_* */
    uint8_t am_band;                 /* AM: 0 LW 153-279, 1 MW 520-1710, 2 SW 2300-30000 kHz */
    uint8_t mem_mode, mem;           /* memory channel mode, memory index 0..14 */
    uint32_t khz;                    /* frequency in kHz (FM 88000 = 88.00 MHz, 10 kHz steps) */
    uint16_t step_khz;               /* UP / DOWN step (FM 100; LEFT / RIGHT = 1 kHz fine) */
    uint16_t mem_bits;               /* memories in use for this mode (bit i = memory i) */
    char bw[6];                      /* receive bandwidth text: "100K" FM, "10K" AM, "0.5K".."4.0K" SSB */
    uint8_t bw_idx;                  /* SSB bandwidth index 0..5 */
    uint8_t lna;                     /* 0 = AGC, n = attenuation n-1 dB */
    int16_t bfo;                     /* SSB / CW BFO offset Hz */
    uint8_t rssi, snr;               /* dBuV, dB (Si4732 RSQ status, every ~180 ms) */
    uint8_t level;                   /* classic meter level: 0..9 = S0..S9, 10.. = S9+10 dB ... */
    uint8_t cursor;                  /* parameter cursor (key *): 0 none, 1 STEP, 2 BW, 3 LNA, 4 BFO */
    uint8_t tuned, seeking;          /* receiving (tune complete) / seek running */
    uint8_t entry_kind, entry_len, entry_need;   /* digits being typed: 0 frequency 1 memory; typed; needed */
    char entry[8];                   /* the typed digits */
    char mem_name[13];               /* memory channel name ("" = none) */
    uint8_t station, on_air;         /* SW list station on this AM frequency (not in memory mode); on air now */
    uint16_t st_start, st_end;       /* its schedule, UTC hhmm */
    char st_name[23];
    char st_lang[13];
} cec_bcast_info_t;

/* more main screen state (face->main_ex, API 5) that a skin needs to draw every part of the screen itself */
enum { FACE_UI_MAIN = 0, FACE_UI_SCAN = 3 };      /* cec_face_ev_t.ui_mode / cec_radio_info_t.ui_mode values the classic drawing tells apart */
typedef struct {
    uint8_t rpt_spk;                 /* cross band repeat: the speaker plays (the repeat icon in the status bar is hidden) */
    uint8_t lowband_c;               /* VFO C is the low band (stock "A44A == 0xA5") */
    uint8_t dtmf_entry;              /* DTMF digits are being typed */
    uint8_t aprs_vfo;                /* VFO that APRS runs on, 0xFF = none */
    uint8_t aprs_busy;               /* APRS activity marker in the flag row */
    uint8_t gps_on;                  /* GPS enabled: the status bar shows the fix icon and the clock */
    uint8_t zone_or_ch;              /* 1 = the panel shows no zone name */
    uint8_t cur_vfo;                 /* the VFO selected with A/B (cec_radio_info_t.cur follows the transmitting VFO while sending) */
    uint8_t entry_len;               /* Dock 3: digits typed on the main screen (frequency / channel entry), 0 = none */
    char entry[7];                   /* the first 7 of them (the entry is for the current VFO) */
} cec_main_ex_t;

/* more per-VFO detail (face->vfo_ex, API 5): for skins that show tone / offset / step / squelch */
typedef struct {
    uint32_t offset_f10;             /* repeater offset, 10 Hz units (direction: cec_vfo_info_t.dir) */
    uint32_t rx_tone, tx_tone;       /* CTCSS in 0.1 Hz (type 1), DCS index (type 2+), see cec_vfo_info_t.rx_tone_type */
    uint32_t step_f10;               /* tuning step, 10 Hz units (1250 = 12.5 kHz) */
    uint8_t  sql;                    /* squelch level 0..9 */
    uint8_t  busy_lock, scan_add, pad;
    uint16_t cw_tone_hz;             /* Dock 4: the CW tone (CW mode receives this much higher; 0 = older Dock) */
    uint16_t pad2;
    uint32_t reserved[1];
} cec_vfo_ex_t;

/* classic icons for face->icon() */
enum { FI_VFO_A = 0, FI_VFO_B, FI_VFO_C, FI_VFO_A_SEL, FI_VFO_B_SEL, FI_VFO_C_SEL, FI_BATT0, FI_BATT1, FI_BATT2, FI_BATT3,
       FI_BATT4, FI_GPS, FI_BT, FI_LOCK, FI_UNLOCK, FI_VOX_ON, FI_VOX_OFF, FI_APRS_ON, FI_APRS_OFF, FI_MON_ON,
       FI_MON_OFF, FI_PWR_H, FI_PWR_M, FI_PWR_L, FI_N };
/* API 6 */
typedef struct { uint8_t b[64] __attribute__((aligned(4))); } cec_g726_t;     /* G.726 codec state (the host checks sizeof(g726_t) <= 64) */
enum { CEC_TMP_VOICE = 1, CEC_TMP_DATA = 2, CEC_TMP_MUSIC = 3, CEC_TMP_FONT = 4, CEC_TMP_TLE = 5, CEC_TMP_SWLIST = 6, CEC_TMP_DIRS = 7, CEC_TMP_SATINFO = 8, CEC_TMP_REPEATERS = 9, CEC_TMP_POI = 10, CEC_TMP_CW = 11, CEC_TMP_FREQDB = 12, CEC_TMP_FMLIST = 13, CEC_TMP_APP = 16 };   /* FMLIST: the FM broadcast list "fmlist.db" (bcast->fm_get) */   /* FREQDB: the frequency database "freq.fdb" (radio->freq_info) */   /* CW: the CW messages "<name>.cw", text lines "key|title|text" (key 0..9) */   /* TLE: satellite catalogue (sat module), SWLIST: shortwave schedule (bcast module) */   /* TEMP file types; 16.. free for apps */
typedef struct {
    uint16_t id; uint8_t type, param; uint16_t rate_hz; uint8_t app; uint8_t utc[6];
    uint32_t size;                   /* bytes an app reads (the original size of a compressed file) */
    uint8_t sectors; char name[29];
    uint8_t flags;                   /* CEC_TMP_LZ4 ...; |0x80 = a compressed file that was not finished (size 0) */
    uint32_t stored;                 /* bytes the file occupies in disk0 (payload); differs from size for compressed files */
} cec_tmp_info_t;
enum { CEC_TMP_LZ4 = 1 };            /* file flag: stored LZ4 compressed in 2048 byte chunks, read back as the original (tmp_create_ex) */                                                              /* = host tmp_info_t */
/* ---- API 9: radio control and events ---- */
enum { CEC_VF_FREQ = 1, CEC_VF_OFFSET = 2, CEC_VF_DIR = 4, CEC_VF_MOD = 8, CEC_VF_NARROW = 16, CEC_VF_POWER = 32, CEC_VF_STEP = 64,
       CEC_VF_RX_TONE = 128, CEC_VF_TX_TONE = 256, CEC_VF_CH = 512, CEC_VF_VFOMODE = 1024, CEC_VF_SQL = 2048, CEC_VF_ZONE = 4096 };      /* vfo_set field mask */
typedef struct {
    uint32_t rx_f10, tx_f10, offset_f10;   /* 10 Hz units */
    uint32_t rx_tone, tx_tone;             /* CTCSS in 0.1 Hz (type 1), 0 = none; DCS (Dock 2026-12-03+ also writable): type 2 = the index
                                              1..105 of the DCS code list (D023 = 1 ... D754 = 105), type 3 (inverted) = index + 105 */
    uint16_t ch;                           /* channel number of the current zone (ch_mode 1) */
    uint8_t mod, narrow, power, step, dir; /* mod 0 FM 1 AM 2 DSB 3 CW (carrier) 4 FCW (FM, the CW keyer sends a tone on FM; firmware 2026-11-27+); narrow 0/1; power 0 high 1 mid 2 low; step index 0..14 (host table: 2.5 5 6.25 8.33 10 12.5 20 25 50 100 kHz, 10 50 100 500 Hz, 1 kHz); dir 0 none 1 plus 2 minus */
    uint8_t ch_mode;                       /* 1 = memory channel, 0 = VFO */
    uint8_t rx_tone_type, tx_tone_type;    /* 0 none, 1 CTCSS, 2 DCS normal, 3 DCS inverted */
    uint8_t sql;                           /* squelch level 0..9 (global) */
    uint8_t cur;                           /* 1 = this slot is the selected one (A/B/C) */
    uint8_t zone;                          /* zone of this slot (work26: 0 when zones are off - a channel's absolute index is zone * 99 + ch) */
    char name[13];
    uint8_t sb;                            /* Dock 2026-12-02: mod 2 with Fake Mode on: 1 USB, 2 LSB (0 = plain DSB). vfo_set with
                                              CEC_VF_MOD and mod 2: sb 1 / 2 picks the sideband, 0 keeps it */
    uint8_t pad;
} cec_vfo_cfg_t;
typedef struct {                           /* a memory channel, the host's 32 byte record with decoded frequencies */
    uint32_t rx_f10, tx_f10;
    uint16_t rx_tone, tx_tone;             /* raw: CTCSS 0.1 Hz, or DCS index (see r15 bit 7) */
    uint8_t r12, r13, r14, r15;            /* r14 low nibble power (0 H 1 M 2 L), high nibble scramble; r15: bit 7 DCS, bit 6 narrow, bits 5..4 enc, bit 3 busy lock */
    uint32_t code;                         /* DCS word */
    char name[13];
    uint8_t pad[3];
} cec_ch_t;
typedef struct { uint8_t type, a; uint16_t b; uint32_t c; } cec_event_t;
enum { CEC_EV_NONE = 0,
       CEC_EV_SQUELCH = 1,     /* a = slot, b = 1 open / 0 closed, c = rssi raw */
       CEC_EV_TX = 2,          /* a = slot, b = 1 transmission started / 0 ended */
       CEC_EV_VFO = 3,         /* a = slot, b = CEC_VF_* fields changed (by anyone, also the keys), c = rx_f10 */
       CEC_EV_SELECT = 4,      /* a = the new selected slot */
       CEC_EV_LOST = 5,        /* c = events dropped because the queue was full */
       CEC_EV_APRS_STATION = 6,/* a = index in the heard list (aprs_heard) of a station that was just heard / updated */
       CEC_EV_APRS_MSG = 7 };  /* a = index of the new message (aprs_msg) */
/* ---- API 11: sweep and APRS data ---- */
#define CEC_SWEEP_MAX 256
typedef struct { uint32_t start_f10, step_f10; uint16_t count, settle_us; uint8_t mod, pad[3]; } cec_sweep_t;   /* mod 0 FM 1 AM; settle_us 0 = 4500.
   The BK4829 RSSI (REG_67) needs milliseconds after a retune: the stock scope waits ~10 ms, 4.5 ms reads a little low but shows
   signals; under ~1 ms it reads the floor */
typedef struct { uint32_t start_f10, step_f10; uint16_t npts, settle_us; uint8_t burst, pad[3]; } cec_rscope_t;   /* work22: radio->scope */
enum { CEC_APRS_ON = 1, CEC_APRS_BUSY = 2, CEC_APRS_GPS_FIX = 4 };
typedef struct {
    char call[12]; int32_t lat, lon;       /* 1e-6 degrees when has_pos */
    char symtab, sym; uint8_t has_pos; char type;   /* type 'P' plain, 'p' compressed, 'E' MIC-E */
    uint16_t course; uint16_t speed;       /* course 0xFFFF = unknown; speed as the host shows it (km/h) */
    int16_t alt; uint16_t pad;             /* metres */
    uint32_t age_s;                        /* seconds since it was heard */
    char comment[64];
} cec_aprs_st_t;
typedef struct { char from[12]; char text[68]; } cec_aprs_msg_t;
/* ---- API 15: settings tree, system / slot / scan / transmit state, event log, zones (shellapi.c) ---- */
enum { CEC_CFG_SUB = 0, CEC_CFG_OPT = 1, CEC_CFG_ACT = 2, CEC_CFG_EDIT = 3 };
typedef struct { char name[24]; uint8_t type, n, cur, icon; char label[24]; } cec_cfg_t;     /* n: children (SUB) or options (OPT); cur / label: the current option of an OPT */
typedef struct {
    char version[12], hw[8];
    uint32_t uptime_s;
    uint16_t cpu_mhz, battery_dv;
    uint8_t tx_ready;                /* the current VFO's TX frequency is allowed (band plan / mode) */
    uint8_t gps_state, gps_used, gps_seen;   /* 0 off, 1 searching, 2 fix */
    uint8_t clock_gps, bt_on, aprs_on, beacon_on;
    uint8_t inbox;                   /* unread APRS messages */
    uint8_t watch;                   /* 0 none, 2 dual watch */
    uint8_t scan_on, zones;
    uint16_t channels, pad;
} cec_sys_t;
typedef struct {
    uint8_t squelch, step_idx, power, monitor;
    uint32_t step_f10;               /* the step in 10 Hz units */
    uint16_t rssi_raw; uint8_t open, dual;
    uint32_t activity;               /* bit 0 = the last 1.2 s bucket (squelch was open), bit 1 the one before ... 32 buckets (about 38 s) */
} cec_slot_t;
typedef struct { uint8_t scanning, slot; uint16_t hits, skips, pad; uint32_t hit_f10[4]; uint16_t hit_age_s[4]; } cec_scaninfo_t;
typedef struct { uint8_t keyed, slot, refused, allowed; uint16_t tot_s, left_s; } cec_txinfo_t;   /* refused: why the last PTT was refused: 0 none, 1 out of band, 2 AM / receive only, 3 busy lockout */
enum { CEC_EVSRC_APRS = 1, CEC_EVSRC_APRSMSG = 2, CEC_EVSRC_SCAN = 3 };
typedef struct { uint32_t uptime_s, f10; uint8_t src, unread, pad[2]; char who[12], text[24]; } cec_evrec_t;
typedef struct { uint8_t on, timing, gps_needed, gps_fix, busy, digipeat, tnc_mode, pad; uint16_t interval_s; int32_t next_in_s; uint16_t heard, unread; } cec_aprsinfo_t;   /* API 16: on = APRS mode on; timing = automatic beacons; next_in_s: seconds to the next one (-1 none); tnc_mode: the radio's TNC setting (0..2) */

/* ---- API 17: settings metadata, satellites, waypoints and navigation ---- */
enum { CEC_CFGF_RESTART = 1, CEC_CFGF_MODAL = 2, CEC_CFGF_RUN = 4 };   /* cfg_meta flags: the setter restarts the radio / opens a host dialog over the app /
                                                                  (SYS v5) only sys->cfg_run can do it: an action, or an option whose choice opens a
                                                                  second list (CH-Memory: the zone, then the slot) - cfg_set refuses it */
typedef struct { uint8_t flags, edit, maxlen, pad; int32_t min, max; char unit[6]; char help[90]; } cec_cfgmeta_t;   /* edit: 0 none (option / submenu / action), 1 number min..max unit, 2 text up to maxlen characters; help may be empty */
typedef struct { char name[16], l1[70], l2[70]; uint32_t epoch_unix; } cec_sat_t;
/* a radio channel of a satellite (disk0 "satinfo.db", SAT module v3): frequencies in 10 Hz units, 0 = none */
typedef struct {
    uint32_t norad;
    uint32_t up_lo, up_hi;           /* uplink (what you transmit on), a range for a linear transponder */
    uint32_t down_lo, down_hi;       /* downlink (what you hear) */
    char mode[8];                    /* "FM", "CW", "USB", "LSB", "BPSK1200", "AFSK" ... */
    uint8_t kind;                    /* CEC_SATK_*; | CEC_SATK_BEACON */
    uint8_t invert;                  /* linear transponder: the downlink moves down when the uplink moves up */
    uint16_t baud;                   /* data modes, 0 = none */
    char desc[24];                   /* "Mode V/V FM", "CW beacon" ... */
} cec_satinfo_t;                     /* 56 bytes */
/* a repeater (disk0 "repeaters.db", the Manager's Repeaters page): header 16 B { "RPTR", u16 1, u16 52, u32 count, u32 0 } + records */
typedef struct {
    char name[16];
    uint32_t rx_f10, tx_f10;         /* what the radio receives (the repeater's output) / transmits (its input), 10 Hz units */
    int32_t lat_e6, lon_e6;          /* position, 1e-6 degrees; CEC_NO_POS = unknown */
    uint16_t tx_tone, rx_tone;       /* CTCSS in 0.1 Hz (0 = none); DCS: 0x8000 | code (octal digits as decimal: 0x8000 | 23) */
    uint8_t mode;                    /* 0 FM, 1 NFM, 2 AM */
    uint8_t power;                   /* 0 high, 1 mid, 2 low */
    uint16_t range_km;               /* coverage radius for the "repeater in range" alert, 0 = 30 km */
    char note[12];                   /* city, owner ... */
} cec_rpt_t;                         /* 52 bytes */
/* a place (disk0 "places.db", Manager): header 16 B { "PLAC", u16 1, u16 44, u32 count, u32 0 } + records */
typedef struct {
    char name[20];
    int32_t lat_e6, lon_e6;
    uint16_t radius_m;               /* alert distance, 0 = 500 m */
    uint8_t kind;                    /* CEC_PLACE_* */
    uint8_t flags;                   /* bit 0: no alert for this place */
    char ref[12];                    /* "HL/GN-001", "K-0001", club ... */
} cec_place_t;                       /* 44 bytes */
enum { CEC_PLACE_OTHER = 0, CEC_PLACE_SOTA = 1, CEC_PLACE_POTA = 2, CEC_PLACE_CLUB = 3, CEC_PLACE_REPEATER = 4, CEC_PLACE_EVENT = 5 };
#define CEC_NO_POS 0x7FFFFFFF
/* the watch list (radio module v2, the Basic Skin's watch layout): frequencies the receiver looks at besides the current slot */
typedef struct { uint32_t f10; uint16_t tone; uint8_t mod, sql; } cec_watch_t;          /* tone: CTCSS 0.1 Hz (0 none); mod 0 FM 1 NFM 2 AM (firmware 2026-11-26+); sql 0 = the radio's */
typedef struct { uint8_t n, cur, open, pad; uint16_t rssi, pad2; } cec_watch_state_t;  /* cur 0 = the current slot, 1..n = list entry; open = squelch open */
/* the frequency database (radio module v3, disk0 "freq.fdb" from the Manager): what a frequency is used for - band plan segments
   (CW, FT8, FT4, JT65, WSPR ...), time signals, weather fax. kHz resolution; span 0 = a spot (a dial frequency: it matches
   1 kHz below to 3 kHz above). name: the category name ("FT8", "Weather fax", "CW" ...) */
enum { CEC_FDB_AM = 0, CEC_FDB_FM = 1, CEC_FDB_LSB = 2, CEC_FDB_USB = 3, CEC_FDB_CW = 4, CEC_FDB_ANY = 255 };
typedef struct { uint32_t lo_khz; uint16_t span_khz; uint8_t cat, mode; char name[12]; } cec_freq_info_t;   /* name NUL terminated (11 max) */
enum { CEC_SATK_TX = 0, CEC_SATK_FM = 1, CEC_SATK_LINEAR = 2, CEC_SATK_BEACON = 0x80 };   /* downlink only / FM repeater (up + down) / linear transponder; beacon flag */                 /* a stored satellite: its name and the two TLE lines */
typedef struct { int32_t lat_e6, lon_e6; int16_t alt_m, pad; } cec_obs_t;
/* GPS v2 (work4, Dock 1.2): the radio's own clock and position - not only the GPS (cec/gps.h clock / where) */
enum { CEC_CLK_NONE = 0, CEC_CLK_GPS = 1, CEC_CLK_MANAGER = 2, CEC_CLK_BT = 3, CEC_CLK_RF = 4, CEC_CLK_SLEEP = 5, CEC_CLK_APP = 6,
       CEC_CLK_GPSRTC = 7 };   /* work39: the GPS module's own clock without a fix (lowest rank: only an empty clock) */
typedef struct { uint32_t unix_s; uint16_t ms; uint8_t src, valid; uint32_t age_s; } cec_clock_t;   /* UTC; src = who set it (CEC_CLK_*), age = seconds since */
enum { CEC_WH_NONE = 0, CEC_WH_GPS = 1, CEC_WH_LAST_GPS = 2, CEC_WH_MANAGER = 3, CEC_WH_APRS = 4, CEC_WH_APP = 5, CEC_WH_LOCATOR = 6 };
typedef struct { int32_t lat_e6, lon_e6; int16_t alt_m; uint8_t src, saved; uint32_t unix_s; } cec_where_t;   /* src CEC_WH_*; saved = in SPI; unix_s = when obtained (0 unknown) */                          /* an observer / position: degrees x 1e6, metres */
typedef struct { int16_t az_d10, el_d10; int32_t range_m, rate_cms; } cec_look_t;                  /* degrees x 10, metres, cm/s (positive: moving away: the downlink shifts down) */
typedef struct { uint32_t aos, los, tmax; uint8_t max_el, aos_az2, los_az2, pad; } cec_pass_t;      /* unix seconds; max elevation in degrees; azimuth in units of 2 degrees */
typedef struct { char name[16]; int32_t lat_e6, lon_e6; int16_t alt_m; uint8_t src, pad; } cec_wp_t;  /* a waypoint (64 slots) */
typedef struct { uint32_t dist_m; uint16_t bearing_d10, pad; } cec_nav_t;                          /* distance, true bearing x 10 */
/* ---- API 12: system ---- */
typedef struct {
    uint16_t batt_dv;          /* battery in 0.1 V (2 cell Li-ion 6.6 .. 8.4 V) */
    uint8_t  batt_pct;         /* 0..100 as the host's gauge shows it */
    uint8_t  theme;            /* 0 dark, 1 night, 2 day, 3 cyber */
    uint16_t cpu_mhz;          /* 120 / 240 */
    uint16_t flags;            /* bit 0: transmitting, bit 1: GPS on, bit 2: GPS fix, bit 3: Bluetooth on, bit 4: APRS on */
    uint32_t uptime_s;
} cec_power_t;
/* SYS v3 (work31): the Dock's power monitor - from the battery voltage alone (no current sensor), so the figures are estimates:
   the current's sign is solid, its size rough (x2); the TX watts come from the voltage sag, mapped to watt meter readings of one
   radio (18 / 21 / 27..29 / 145 / 438 MHz); the SWR compares the TX draw with the draw into a matched load there (no coupler) */
enum { CEC_PM_NORMAL = 0, CEC_PM_CHARGING = 1, CEC_PM_TX = 2 };
typedef struct {
    uint8_t  state;            /* CEC_PM_*: CHARGING = a current goes into the pack (work4: never from the recovery after PTT), also when
                                  the charger holds it full and on an external supply */
    uint8_t  full;             /* 1 = >= 8.33 V and not falling under the radio's own load for 4 minutes: the charger holds it */
    uint16_t mv;               /* battery, mV (12 bit, averaged) */
    int16_t  ma10;             /* the current from the voltage slope, 0.1 mA: + charging, - drain; valid when ma_valid */
    uint8_t  ma_valid;         /* 0 = still collecting (about 2 minutes after a change) */
    uint8_t  tx_valid;         /* 1 = the TX figures are from a TX (live, or the last one) */
    uint16_t tx_w100;          /* the estimated RF output, 0.01 W */
    uint16_t tx_ma;            /* the extra current during TX, mA */
    uint8_t  swr10;            /* rough SWR x 10 (10 = 1.0); 0 unknown (no reference there / a bench supply); 255 = 31..64 MHz (the 30 MHz LPF) */
    uint8_t  swr_warn;         /* 1 = High SWR (Power & System > Power > SWR Warning) */
    uint8_t  meter_watt;       /* 1 = Power & System > Power > TX Meter is "Watt": TX meter levels are watts (1 a bar) */
    /* work4 (Dock 1.2, SYS v4): these were pad bytes (0 on older Docks) */
    uint8_t  soc;              /* state of charge 0..100 % (2S Li-ion OCV table, current-corrected, smoothed, monotonic per direction) */
    uint8_t  chg_why;          /* what decided the last change: 1 plug step, 2 above the rest ceiling, 3 rising slope, 4 CV hold, 5 external
                                  supply / 6 unplug step, 7 fell under its charging peak, 8 falling slope, 9 no rise for 15 min, 10 supply gone */
    uint8_t  ext;              /* 1 = an external supply (>= 8.65 V: no pack, or a supply on the battery contacts) - state is CHARGING then */
} cec_pwrmon_t;

/* ---- fonts (cec/font.h) ---- */
#define CEC_BG_CANVAS 0x0001u   /* font_text background: blend with what is in the open canvas; no canvas open = black */
typedef struct { uint8_t src, height, ascent, gap; uint16_t nrange, nglyph; uint32_t base; uint16_t id, flags; } cec_font_t;
/* ---- serial ports (cec/uart.h) ---- */
enum { CEC_UART_CABLE = 0,           /* programming cable UART4 (K-plug, external USB-UART), CAT/CPS paused */
       CEC_UART_BT = 1 };            /* Bluetooth module USART1 (SPP), CAT on Bluetooth paused */
/* ---- audio counters since power on (cec/audio.h) ---- */
typedef struct {
    uint32_t in_blocks;              /* audio_in blocks (2048 samples) */
    uint32_t out_halves;             /* audio_out half buffers (256 samples) asked from fill() */
    uint32_t out_short;              /* ... of them where fill() returned fewer samples */
    uint32_t tx_ms;                  /* time keyed by tx_audio_begin (current or last transmission) */
} cec_audio_stats_t;
/* ---- the running resident (dk / sys module) ---- */
typedef struct {
    bool active; uint32_t id;
    uint16_t tray_color, tray_blink_ms;
    char name[17];
} cec_res_info_t;

/* battery gauge 0 (empty) .. 4 (full) from cec_radio_info_t.batt_level (the classic icon index, not in order) */
static inline int cec_batt_gauge(int icon) { return icon == 3 ? 4 : icon == 2 ? 3 : icon == 1 ? 2 : icon == 0 ? 1 : 0; }
#endif
