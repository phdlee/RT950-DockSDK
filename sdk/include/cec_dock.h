/*
 * cec_dock.h - the CEC Dock ABI: what an app package sees of the RT-950 Pro "Dock" firmware (CECRT950ProBase).
 *
 * The Dock is a firmware whose only job is to run apps. It owns the hardware and the drivers, and it publishes
 * everything else as API MODULES: small, versioned function tables that an app asks for by a four character id:
 *
 *     const cec_gfx_t   *gfx   = dk->mod(CEC_MOD_GFX, 1);      // NULL = this Dock has no such module (or too old)
 *     const cec_radio_t *radio = dk->mod(CEC_MOD_RADIO, 1);
 *
 * Layers:   hardware -> drivers -> API modules (sdk/include/cec/<name>.h) -> apps.
 * An app may also use a lower layer directly (bk_write, si_cmd, lcd_push ...): the Dock has no access limits, the
 * permission flags of a package only tell the user what it does and guard transmitting / writing user data.
 *
 * This header is compiled into the Dock AND into every app. Rules (they keep old packages working):
 *   - cec_dock_t and every module table are APPEND ONLY. Never reorder or remove a member. New members go at the
 *     end, and the table's `ver` goes up. An app checks the version it needs when it asks for the module.
 *   - Package / component headers keep their offsets (CPK_HDR_VER / CCMP_HDR_VER change for a new layout).
 *
 * Package (one install = one pool entry in the SPI flash, see docs/PACKAGE_FORMAT.md):
 *   [cpk_hdr_t 256 B][tables: entries, settings, strings][component 0][component 1].. [icons][assets]
 *   behind it, in the same pool entry:  [settings sector(s): cfg_bytes][data area: data_kb KB]
 *   Deleting the package frees all of it: the app's settings and data go with it.
 *
 * Kinds of package (cpk_hdr_t.kind) and of component (cdk_comp_t.kind):
 *   CPK_KIND_APP       normal app: runs in the foreground in the 108 KB app slot, one at a time
 *   CPK_KIND_SKIN      skin: resident, draws the Dock's own screens (part hooks, FACE_* in cec/skin.h) and may bring
 *                      app components that replace whole Dock screens (screen ids 0..50) or add new ones (51..)
 *   CPK_KIND_RESIDENT  resident background app (service + optional audio processing), one at a time
 *   CPK_KIND_INPUT     keyboard / text input method: resident, runs when any app asks dk->text_input()
 *   CPK_KIND_POPUP     pop-up app: loaded on demand and drawn OVER the current screen (an app, or the main screen): opened
 *                      by an app (dk->popup), from its menu icon or by its hotkey on the main screen; shares the
 *                      keyboard's slot (the keyboard is put back when it closes)
 *
 * A package may have several launch ENTRIES (each with its own icon in the main menu and its own entry id passed to
 * start()). Entries can be in different components (e.g. a skin package with a skin component and an app component).
 */
#ifndef CEC_DOCK_H
#define CEC_DOCK_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdarg.h>

#define CEC_DOCK_VERSION  12u                /* cec_dock_t.version of this header (2: popup, 3: launcher API, 4: event bus, 5: standalone, 6: status text, Auto CQ, 7: say_digits, 8: host, 9: float watch apps, disk0 552 KB, 10: forecast_read (SWPC), disk0 548 KB, 11: forecast_score, apps' status bar kept up to date, 12: module PROBE (cec/probe.h)) */
enum { CEC_ACQ_STATE = 0, CEC_ACQ_START = 1, CEC_ACQ_STOP = 2, CEC_ACQ_INFO = 3 };   /* dk->auto_cq commands (Dock 6; INFO: Dock 2026-12-06) */
#define CEC_FOURCC(a, b, c, d) ((uint32_t)(uint8_t)(a) | ((uint32_t)(uint8_t)(b) << 8) | ((uint32_t)(uint8_t)(c) << 16) | ((uint32_t)(uint8_t)(d) << 24))

/* ===================================================================================================================
 * Memory map. Internal flash bank 2 holds the execution slots; components are linked to their slot address
 * (sdk/link/<kind>.ld) and copied there (unpacked) when they start. RAM windows are the SRAM the Dock lends.
 * =================================================================================================================== */
#define CDK_APP_BASE      0x080D0000u        /* normal app (and app components of skins), 108 KB */
#define CDK_APP_SIZE      0x0001B000u
#define CDK_RES_BASE      0x080EB000u        /* resident (service / audio), 20 KB */
#define CDK_RES_SIZE      0x00005000u
#define CDK_SKIN_BASE     0x080F0800u        /* skin, 48 KB (0x080F0000 page = OEM variant marker, never touched) */
#define CDK_SKIN_SIZE     0x0000C000u
#define CDK_INPUT_BASE    0x080FC800u        /* input method (keyboard), 12 KB */
#define CDK_INPUT_SIZE    0x00003000u
#define CDK_APP_RAM       0x20001E00u        /* normal app .data/.bss: the LCD canvas tail, lent while the app runs, 30 KB */
#define CDK_APP_RAM_SIZE  0x00007800u
#define CDK_SKIN_RAM      0x20016600u        /* 3 KB */
#define CDK_SKIN_RAM_SIZE 0x00000C00u
#define CDK_RES_RAM       0x20017200u        /* 2 KB */
#define CDK_RES_RAM_SIZE  0x00000800u
#define CDK_INPUT_RAM     0x20017A00u        /* 1 KB */
#define CDK_INPUT_RAM_SIZE 0x00000400u
#define CDK_SECTOR        0x1000u            /* SPI erase sector = pool allocation unit */

/* ===================================================================================================================
 * Package header (first 256 bytes of a pool entry; made by sdk/tools/mkcpk.py from package.json)
 * =================================================================================================================== */
#define CPK_MAGIC         0x314B5043u        /* "CPK1" (0 = deleted package) */
#define CPK_HDR_VER       1u
#define CPK_HDR_SIZE      256u
#define CPK_MAX_COMP      7                  /* components of a package (4 until Dock 2: the header kept 3 more in its reserved bytes) */
#define CPK_SKIN_APP_MAX  0xC000u            /* an APP component of a SKIN package: at most 48 KB (unpacked) - skins bring screens, not big apps */
#define CPK_MAX_ENTRY     16
#define CPK_MAX_SET       32
#define CPK_CFG_MAX       4096u              /* settings value block (one sector) */
#define CPK_DATA_KB_MAX   64

enum { CPK_KIND_APP = 0, CPK_KIND_SKIN = 1, CPK_KIND_RESIDENT = 2, CPK_KIND_INPUT = 3, CPK_KIND_N };
#define CPK_KIND_POPUP    4                  /* component / package kind; runs in the input slot (not counted in CPK_KIND_N) */

/* permissions (cpk_hdr_t.perms): shown before install; modules check the ones that guard something */
#define CEC_P_TX          0x0001u            /* transmits (tx module, ftx TX, dtmf, aprs send) */
#define CEC_P_RADIO       0x0002u            /* changes the radio's VFO / selection / settings tree */
#define CEC_P_CHWRITE     0x0004u            /* writes memory channels, satellites, waypoints */
#define CEC_P_GPS         0x0008u            /* switches the GPS on while it runs */
#define CEC_P_UART        0x0010u            /* opens the cable / Bluetooth serial port */
#define CEC_P_XRAM        0x0020u            /* needs the 224 KB SRAM mode */
#define CEC_P_BCAST       0x0040u            /* uses the Si4732 broadcast receiver */
#define CEC_P_AUDIO       0x0080u            /* receiver audio in / DAC out */
#define CEC_P_PKG         0x0100u            /* work41 (Dock 1.8): installs / removes / moves packages, empties data areas (module PKG) */

typedef struct {
    uint32_t off, size;                      /* component image: offset from the package start, stored bytes */
    uint8_t  kind, pad[3];                   /* CPK_KIND_* = which slot it runs in */
} cpk_comp_ref_t;

typedef struct {
    uint32_t magic;                          /*   0 CPK_MAGIC */
    uint16_t hdr_ver, dock_api;              /*   4 CPK_HDR_VER, lowest cec_dock_t.version it needs */
    uint32_t pkg_size;                       /*   8 bytes from this header to the end of the package (4 aligned) */
    uint32_t crc32;                          /*  12 CRC-32 (IEEE) of pkg_size bytes with this field 0 */
    char     name[16];                       /*  16 unique package name (the user sees it; Dock keys config by it) */
    char     version[8];                     /*  32 */
    char     author[16];                     /*  40 */
    char     desc[64];                       /*  56 */
    uint16_t kind, role;                     /* 120 CPK_KIND_* (main kind), role (0 none; see CPK_ROLE_*) */
    uint16_t cfg_bytes, data_kb;             /* 124 settings value block size (0..CPK_CFG_MAX), own data area KB */
    uint32_t perms;                          /* 128 CEC_P_* */
    uint8_t  ncomp, nentry, nset, flags;     /* 132 counts; flags CPK_F_* */
    uint16_t icon_fg, icon_bg;               /* 136 package icon colours (RGB565) */
    uint32_t icon_off;                       /* 140 package icon: glyph (40 x 40, 4 bit coverage, 800 B) or, with CPK_F_ICON_RGB, 58 x 58 RGB565; 0 = none */
    uint32_t asset_off, asset_size;          /* 144 read-only asset blob (dk->asset_read), 0 = none */
    uint32_t entry_off, set_off;             /* 152 cpk_entry_t[nentry], cpk_set_t[nset] */
    uint32_t str_off, str_size;              /* 160 string pool (enum option labels "Off|On|Auto") */
    cpk_comp_ref_t comp[CPK_MAX_COMP];       /* 168 .. 251 */
    uint16_t categories;                     /* 252 CPK_CAT_* bits (1..3 set; mkcpk requires them) */
    uint16_t about_off;                      /* 254 offset in the string pool of "yyyy-mm-dd\0<long description>\0" (0 = none) */
} cpk_hdr_t;

enum { CPK_ROLE_NONE = 0, CPK_ROLE_MAIN = 1, CPK_ROLE_RADIO = 2, CPK_ROLE_RECORDER = 3 };
/* categories (package.json "categories": 1..3 of these names) - the app store, the Manager and its AI assistant use them */
enum { CPK_CAT_RADIO = 1u << 0,      /* "radio": receivers, scanners, repeaters, band plans */
       CPK_CAT_DIGITAL = 1u << 1,    /* "digital": FT8 / FT4 / WSPR / SSTV / packet / pager */
       CPK_CAT_APRS = 1u << 2,       /* "aprs" */
       CPK_CAT_SATELLITE = 1u << 3,  /* "satellite" */
       CPK_CAT_GPS = 1u << 4,        /* "gps": maps, navigation, places */
       CPK_CAT_TOOLS = 1u << 5,      /* "tools": measurement, calculators, test */
       CPK_CAT_UTILITY = 1u << 6,    /* "utility": notes, clocks, files */
       CPK_CAT_GAME = 1u << 7,       /* "game" */
       CPK_CAT_EMULATOR = 1u << 8,   /* "emulator": Game Boy, MSX ... */
       CPK_CAT_SKIN = 1u << 9,       /* "skin": looks, themes, screen sets */
       CPK_CAT_INPUT = 1u << 10,     /* "input": keyboards, popups for text */
       CPK_CAT_AUDIO = 1u << 11,     /* "audio": recorders, filters, players */
       CPK_CAT_LOGGING = 1u << 12,   /* "logging": QSO logs, contests */
       CPK_CAT_EMERGENCY = 1u << 13, /* "emergency": alerts, weather, SOS */
       CPK_CAT_LEARNING = 1u << 14,  /* "learning": CW trainer, exams */
       CPK_CAT_SYSTEM = 1u << 15 };  /* "system": Dock add-ons, settings, services */
#define CPK_CAT_MAX       3                  /* categories per package */
#define CPK_ABOUT_MAX     1000               /* bytes of the long description (package.json "description", required) */
#define CPK_F_AUTOSTART   0x01u              /* resident / skin / input: activate it when installed (if nothing of its kind is active) */
#define CPK_F_ICON_RGB    0x02u              /* the package icon (icon_off) is a full colour picture: 58 x 58 RGB565 LE, row by row (6728 B) */
#define CPK_ICON_RGB_SIZE (58u * 58u * 2u)

/* launch entry: one icon in the main menu (or a screen of a skin) */
#define CPK_SCR_NONE      0xFFu
typedef struct {
    char     name[16];                       /* label under the icon */
    uint8_t  comp;                           /* component index (an app component; skins: the skin component for "activate") */
    uint8_t  id;                             /* entry id given to start(dk, id) */
    uint8_t  screen;                         /* CPK_SCR_NONE, or a Dock screen id 0..50 this entry REPLACES (only while its skin is
                                                the active skin), or 51..254 = a new screen id this package provides */
    uint8_t  flags;                          /* CPK_EF_* */
    uint16_t icon_fg, icon_bg;               /* 0, 0 = the package icon colours */
    uint32_t icon_off;                       /* glyph of this entry (offset from the package start), 0 = the package icon */
} cpk_entry_t;                               /* 28 bytes */
#define CPK_EF_MENU       0x01u              /* show an icon in the main menu */
#define CPK_EF_ADVANCED   0x02u              /* ... in "Advanced" instead of the first page */
#define CPK_EF_ICON_RGB   0x04u              /* this entry's icon_off is a full colour 58 x 58 RGB565 picture (CPK_ICON_RGB_SIZE) */
#define CPK_EF_HOTKEY     0x08u
#define CPK_EF_SIZE_STD   0x10u              /* app entry "size": "standard": the Dock keeps its 20 px status bar on top, the app has y 20..319 */
#define CPK_EF_SIZE_FULL  0x20u              /* "full": the app owns the whole 240 x 320 screen (no status bar, no resident tray mark); neither = "custom" (as before) */
#define CPK_EF_RADIO      0x40u              /* work10: package.json "radio_app": true - may be started from the broadcast receiver (MENU held
                                                there; the receiver keeps playing): it only listens (decoders), never tunes / transmits then */
#define CPK_EF_FLOAT_WATCH 0x80u           /* Dock 9 (work11): package.json "float_watch": true - the radio keeps receiving behind the app (like
                                                a radio's FM broadcast app): the squelch opening (or PTT) ends the app and shows the main screen,
                                                5 s after the squelch closed the Dock starts the app again (dk->host() = CEC_HOST_RETURN);
                                                EXIT in the app ends it for good. For apps without QSO functions (no TX, no tuning) */
#define CEC_STATUS_H      20                 /* height of the Dock's standard status bar (gfx->std_status_bar) */              /* popup entry: `screen` holds a K_* key; holding it on the main screen opens the popup */

/* a setting of the package: kept in the settings sector behind the package, edited by the app itself (dk->cfg_*)
   and / or by the Dock's System Settings > Apps screen (CPK_SF_SYSTEM). Values are int32 (bool / int / enum) or text. */
enum { CPK_ST_BOOL = 0, CPK_ST_INT = 1, CPK_ST_ENUM = 2, CPK_ST_TEXT = 3, CPK_ST_FREQ = 4,   /* FREQ: int32 in 10 Hz */
       CPK_ST_GROUP = 5 };           /* a group header (no value): `size` = how many settings follow it as its members (one level: "FT8 Setup" > Call sign, Area ...) */
typedef struct {
    char     key[12];                        /* name the app uses (dk->cfg_find) */
    char     label[20];                      /* what System Settings shows */
    uint8_t  type, flags;                    /* CPK_ST_*, CPK_SF_* */
    uint16_t off;                            /* byte offset in the value block (4 aligned for numbers) */
    int32_t  def, min, max;                  /* numbers: default and range; TEXT: def = 0 */
    uint16_t opts;                           /* ENUM: offset in the string pool of "A|B|C"; INT: unit text ("" = none) */
    uint8_t  size;                           /* TEXT: bytes incl. the NUL (2..64); numbers 4 */
    uint8_t  step;                           /* INT / FREQ: UP / DOWN step (0 = 1) */
} cpk_set_t;                                 /* 52 bytes */
#define CPK_SF_SYSTEM     0x01u              /* editable in System Settings > Apps */
#define CPK_SF_APP        0x02u              /* the app has its own editor for it (informational) */
#define CPK_SF_READONLY   0x04u              /* System Settings shows it but does not change it */
#define CPK_VAL_MAGIC     0x4C415643u        /* "CVAL": first word of the value block; [4..5] = size, [6..7] = generation */
#define CPK_VAL_HDR       8u                 /* values start 8 bytes into the sector: cpk_set_t.off is relative to this */

/* ===================================================================================================================
 * Component image header (first 64 bytes of a component; linked at its slot base, CCMP_F_LZ4 = stored packed)
 * =================================================================================================================== */
#define CCMP_MAGIC        0x504D4343u        /* "CCMP" */
#define CCMP_HDR_VER      1u
#define CCMP_HDR_SIZE     64u
#define CCMP_F_LZ4        0x0001u            /* stored as: 64 byte header (plain) + one LZ4 block of the rest */
struct cec_dock;
typedef struct {
    uint32_t magic;                          /*  0 CCMP_MAGIC */
    uint16_t hdr_ver, dock_api;              /*  4 */
    uint32_t image_size;                     /*  8 stored size incl. this header */
    uint32_t crc32;                          /* 12 CRC-32 of the stored image with this field 0 */
    uint32_t exec_base;                      /* 16 slot base it is linked for */
    const void *(*start)(const struct cec_dock *dk, int entry);   /* 20 returns the callbacks of its kind */
    uint32_t ram_base, ram_size;             /* 24 .data + .bss (inside the RAM window of its kind) */
    uint16_t kind, flags;                    /* 32 CPK_KIND_*, CCMP_F_* */
    uint32_t raw_size, raw_crc32;            /* 36 LZ4: size / CRC of the unpacked image (the header of the unpacked
                                                image has image_size = raw_size, crc32 = raw_crc32, flags 0, raw_* 0) */
    uint32_t reserved[5];                    /* 44 .. 63 */
} cdk_comp_t;

/* ===================================================================================================================
 * Callbacks a component's start() returns (by its kind)
 * =================================================================================================================== */
/* app events (cec_app_cb_t.event) */
enum {
    CEC_AE_INPUT_DONE = 1,                   /* dk->text_input finished: arg 1 = OK (buffer filled), 0 = cancelled; redraw your screen */
    CEC_AE_RESUME     = 2,                   /* the Dock drew over the app (popup, input) and gave the screen back: redraw */
    CEC_AE_POPUP_DONE = 4,                   /* dk->popup finished: arg 1 = done (req->result / buf filled), 0 = cancelled; redraw */
    CEC_AE_CFG        = 3,                   /* a setting changed (System Settings while the app runs): arg = setting index */
    CEC_AE_BUS        = 5,                   /* Dock 4: an event was posted on the event bus: arg = its CEC_BUS_* id; read it with dk->bus_poll */
};

/* ---- Dock 4: the event bus (docs/EVENTS.md) ----
   The Dock's always-running services (GPS, clock, alerts, battery, packages, modes) and resident packages broadcast events.
   Every component (app, skin, resident, keyboard / popup) reads the ones it wants with dk->bus_poll() - from its tick, or
   (apps) when event(CEC_AE_BUS, id) arrives - and skips the others. dk->bus_last(id) gives the newest event of one id
   (the current state: "which repeater is near"). Only the Dock and resident packages post (dk->bus_post, ids CEC_BUS_USER..). */
enum {
    CEC_BUS_GPS_FIX    = 1,                  /* a = 1 fix / 0 lost, b = satellites in use */
    CEC_BUS_MINUTE     = 2,                  /* every new minute once the time is known (GPS): a = unix time (UTC), b = hh * 100 + mm (UTC) */
    CEC_BUS_BATTERY    = 3,                  /* the battery level changed: a = 0..4 (4 = full), b = raw ADC value */
    CEC_BUS_ALERT      = 4,                  /* the status bar alert text changed: data = text ("" = cleared), a = RGB565 colour, b = 1 sounding */
    CEC_BUS_SAT_PASS   = 5,                  /* satellite pass alert: a = 0 coming (before AOS) / 1 in the sky / 2 passed / 3 over, b = max elevation (deg),
                                                data = cec_bus_sat_t */
    CEC_BUS_RPT_AREA   = 6,                  /* the nearest repeater in range changed (GPS, repeaters.db): a = repeaters.db index (-1 = none in range),
                                                b = distance in m, data = cec_bus_rpt_t (name, frequencies, tone) */
    CEC_BUS_STATION    = 7,                  /* an APRS station came near: a = distance in m, b = index in aprs heard list, data = call (text) */
    CEC_BUS_PLACE      = 8,                  /* a place of places.db is near: a = places.db index, b = distance in m, data = name (text) */
    CEC_BUS_PKG        = 9,                  /* a package changed: a = 0 installed / rescanned, 1 deleted, 2 activated, 3 switched off; data = name */
    CEC_BUS_MODE       = 10,                 /* the main mode changed: a = 0 FM / 1 AM / 2 DSB / 3 CW, b = slot */
    CEC_BUS_TX         = 11,                 /* the radio started (a = 1) / ended (a = 0) a transmission: b = slot */
    CEC_BUS_BAND       = 12,                 /* work5: Band Up / Band Down changed a slot's band: a = band index, b = slot, data = the band's name ("20m", "Air", "2m") */
    CEC_BUS_BAND_PICK  = 13,                 /* work9: PF1 held + dial: the band picked so far (not tuned yet; PF1 released = Band to it): a = band index
                                                (-1 = the pick ended), b = slot, data = the band's name */
    CEC_BUS_DOCK_LAST  = 0xFF,
    CEC_BUS_USER       = 0x100,              /* 0x100 .. 0xFFFF: events of resident packages (dk->bus_post); pick ids from a hash of your package name */
};
typedef struct {
    uint32_t seq;                            /* running number of the event (gaps = events you missed: the ring keeps 8) */
    uint16_t id;                             /* CEC_BUS_* */
    uint8_t  len;                            /* bytes of data used */
    uint8_t  src;                            /* 0 = the Dock, 1 = a resident package (from = its name) */
    int32_t  a, b;
    uint32_t ms;                             /* dk->millis() when it was posted */
    char     from[16];                       /* posting package, "" = the Dock */
    uint8_t  data[28];                       /* text (NUL terminated) or a struct (cec_bus_*_t) */
} cec_bus_ev_t;                              /* 64 bytes */
typedef struct { char name[16]; uint32_t rx_f10, tx_f10; uint16_t rx_tone, tx_tone; } cec_bus_rpt_t;   /* CEC_BUS_RPT_AREA data (tones as cec_rpt_t) */
typedef struct { char name[16]; uint32_t norad, aos, los; } cec_bus_sat_t;                              /* CEC_BUS_SAT_PASS data (unix times) */
typedef struct {
    void (*key)(uint8_t type, uint8_t key);  /* every key event (cec/key.h); EXIT held = forced quit, not delivered */
    void (*tick)(void);                      /* main loop, often; keep < 50 ms */
    void (*exit)(void);                      /* before the Dock cleans up what the app started */
    void (*event)(uint32_t ev, uint32_t arg);/* CEC_AE_*; may be NULL */
} cec_app_cb_t;

#ifndef CEC_FACE_EV_T_DEFINED
#define CEC_FACE_EV_T_DEFINED
typedef struct cec_face_ev cec_face_ev_t;    /* cec/types.h, used by cec/skin.h */
#endif
typedef struct {
    void (*draw)(const cec_face_ev_t *e);    /* draw one part of a Dock screen (< 20 ms) */
    void (*tick)(void);                      /* idle on a screen the skin draws; < 2 ms */
    void (*exit)(void);
    uint64_t screens;                        /* bit n = the skin draws the parts of Dock screen n (CEC_SCR_*); | CEC_SKIN_HAS_KEY: `key` below is there */
    bool (*key)(uint8_t key, uint8_t type);  /* Dock 3: main screen keys first (EV_PRESS at release, EV_LONG); true = taken. Only with CEC_SKIN_HAS_KEY */
} cec_skin_cb_t;
#define CEC_SKIN_HAS_KEY  (1ull << 63)       /* in cec_skin_cb_t.screens: the skin has the key callback (older skins end before it) */
#define CEC_SKIN_MAIN_PTT    (1ull << 61)    /* Dock 4, in screens: every PTT key transmits on the selected (main) slot */
#define CEC_SKIN_DRAWS_ENTRY (1ull << 62)    /* Dock 4, in screens: the skin shows the main screen digit entry itself (skin->main_ex entry_len /
                                                entry); the Dock then sends FACE_PANEL of the current slot on every digit instead of drawing it */

typedef struct {
    void (*audio)(int16_t *x, int n);        /* receiver audio filter, in place, 9600 Hz, +-2048, IRQ context (NULL = none) */
    void (*tap)(const uint16_t *s, int n);   /* receiver audio, read only, raw 12 bit, IRQ context (NULL = none) */
    void (*tick)(void);                      /* main loop; < 50 ms; flash writes fine */
    bool (*key)(uint8_t key, uint8_t type);  /* keys of the main / radio screen first; true = consumed (NULL = none) */
    uint32_t (*ctl)(uint32_t cmd, uint32_t arg);   /* dk->res_ctl from apps; cmd 0 returns the four character id */
    void (*exit)(void);
} cec_res_cb_t;

/* text input (keyboard) */
#define CEC_TI_UPPER      0x01u              /* upper case letters only (call signs) */
#define CEC_TI_DIGITS     0x02u              /* digits only */
#define CEC_TI_NOSPACE    0x04u
typedef struct {
    const char *title;                       /* prompt */
    char *buf;                               /* in: initial text, out: the result (NUL terminated) */
    uint16_t max;                            /* buffer size incl. NUL */
    uint16_t flags;                          /* CEC_TI_* */
} cec_input_req_t;
typedef struct {
    void (*begin)(const cec_input_req_t *r); /* draw the keyboard (over the app screen, y 28..319) */
    int  (*key)(uint8_t type, uint8_t key);  /* 0 = go on, 1 = done (buf filled), -1 = cancelled */
    void (*tick)(void);                      /* cursor blink etc. */
    void (*exit)(void);
} cec_input_cb_t;

#define CEC_MENU_BACK_SETTINGS 0x100u        /* screen_open(CEC_SCR_MENU, CEC_MENU_BACK_SETTINGS | (item + 1)) */
/* Dock 1.4 (work34, SYS v5): after sys->cfg_run the settings screen (the skin's setup, CEC_SCR_MENU) starts again with
   dk->launch_arg() = CEC_MENU_NODE | the item's path: depth in bits 28..30, path[d] (0..127) in bits 7*d .. 7*d+6 */
#define CEC_MENU_NODE          0x80000000u
#define CEC_MENU_NODE_DEPTH(a) ((int)(((a) >> 28) & 7u))
#define CEC_MENU_NODE_PATH(a, d) ((uint8_t)(((a) >> (7 * (d))) & 0x7Fu))
/* a launchable entry (dk->entry_info, Dock version 3) */
typedef struct {
    char name[16];                           /* the label under its icon */
    char pkg[17];                            /* its package */
    uint8_t entry;                           /* entry index in the package */
    uint8_t kind;                            /* the component kind: CPK_KIND_APP / CPK_KIND_POPUP */
    uint8_t where;                           /* 1 = main page, 2 = Advanced (the user's choice in Apps) */
    uint16_t categories;                     /* CPK_CAT_* of the package */
    uint8_t pad[2];
} cec_launch_t;

/* pop-up app (CPK_KIND_POPUP): the request a caller passes to dk->popup (it must stay valid until CEC_AE_POPUP_DONE) */
typedef struct {
    uint32_t arg;                            /* in: what the caller asks for (popup defined); 0 from the menu / hotkey */
    void    *buf;                            /* in / out: a buffer of the caller (NULL = none) */
    uint16_t max;                            /* bytes in buf */
    uint16_t flags;                          /* popup defined */
    int32_t  result;                         /* out: the answer of the popup */
    uint8_t  standalone;                     /* set by the Dock: 1 = opened from the menu / hotkey over a Dock screen (no caller) */
    uint8_t  pad[3];
} cec_popup_req_t;
typedef struct {
    void (*begin)(cec_popup_req_t *r);       /* draw the popup over the screen (keep what is outside your box) */
    int  (*key)(uint8_t type, uint8_t key);  /* 0 = go on, 1 = done (fill r->result / r->buf), -1 = cancelled */
    void (*tick)(void);
    void (*exit)(void);
} cec_popup_cb_t;

/* ===================================================================================================================
 * Dock screens (ids 0..50 are the Dock's own; a skin package may replace them with an entry of its own, CPK_SCR_*)
 * =================================================================================================================== */
enum {
    CEC_SCR_MAIN     = 0,                    /* VFO screen (skin part hooks FACE_*) */
    CEC_SCR_MENU     = 1,                    /* System Settings (the radio's menu tree) */
    CEC_SCR_RADIO    = 2,                    /* broadcast receiver (Si4732; skin part hooks FACE_R_*); screen_open arg 150..30000 = AM kHz */
    CEC_SCR_SPECTRUM = 3,                    /* spectrum scope */
    CEC_SCR_LAUNCHER = 4,                    /* main menu (icons of the built-in functions and the package entries) */
    CEC_SCR_APPS     = 5,                    /* package manager (list, info, activate, delete) */
    CEC_SCR_APPSET   = 6,                    /* System Settings > Apps (settings of the installed packages) */
    CEC_SCR_SEARCH   = 7,                    /* frequency counter */
    CEC_SCR_NOAA     = 8,                    /* weather channels */
    CEC_SCR_APRS     = 9,                    /* APRS stations / messages */
    CEC_SCR_SCANQT   = 10,                   /* CTCSS / DCS detector */
    CEC_SCR_INFO     = 11,                   /* about / system information */
    CEC_SCR_REPEATER = 12,                   /* Dock 3: repeater mode (arg = repeaters.db index + 1, 0 = the last used) */
    CEC_SCR_ABOUT    = 13,                   /* Dock 3: About (firmware, installed packages) */
    CEC_SCR_DOCK_LAST = 50,
    CEC_SCR_USER     = 51,                   /* first id a skin package may define */
};

/* the package that is calling (dk->self) */
typedef struct {
    char name[17], version[9];
    uint8_t kind, entry;                     /* package kind, the entry this component was started with */
    uint16_t role;
    uint32_t perms;
    uint32_t data_size, asset_size;
    uint16_t nset, cfg_bytes;
} cec_self_t;

/* a setting as the Dock sees it (dk->cfg_item) */
typedef struct {
    char key[13], label[21];
    uint8_t type, flags, size, step;
    int32_t min, max, def;
    char opts[48];                           /* ENUM: "A|B|C" (truncated); INT: unit */
} cec_cfg_item_t;

/* module table header: the first member of every module table */
typedef struct { uint32_t id; uint16_t ver, size; } cec_mod_hdr_t;
typedef struct { uint32_t id; uint16_t ver, size; char name[12]; } cec_mod_info_t;

/* ===================================================================================================================
 * The Dock table (given to start()). Everything else lives in modules (dk->mod).
 * =================================================================================================================== */
typedef struct cec_dock {
    uint16_t version, size;                  /* CEC_DOCK_VERSION of the firmware, sizeof(cec_dock_t) */
    /* modules */
    const void *(*mod)(uint32_t id, uint16_t min_ver);            /* table of module id with ver >= min_ver, NULL = none */
    int  (*mod_count)(void);                                            /* number of modules in this Dock (with mod_info: list them) */
    bool (*mod_info)(int i, cec_mod_info_t *out);                 /* enumerate (an "about" screen, a test app) */
    /* basics */
    uint32_t (*millis)(void);
    void (*delay_ms)(uint32_t ms);                                /* busy wait, keep it short */
    void (*quit)(void);                                           /* leave after the current callback (apps) */
    void (*log)(const char *fmt, ...);                            /* test / debug log (CAT 0x2800 ring, emulator app_log) */
    void (*vlog)(const char *fmt, va_list ap);                          /* dk->log with a va_list */
    int  (*vsnprintf)(char *buf, size_t n, const char *fmt, va_list ap); /* the Dock's vsnprintf (newlib-nano: %d %u %x %s %c %ld; NOT %f: it restarts the radio on Docks up to 1.8, print scaled integers) */
    int  (*snprintf)(char *buf, size_t n, const char *fmt, ...);        /* the same with ... arguments (dk_sprintf() in cec_sdk.h) */
    void (*beep)(uint16_t hz, uint16_t ms);                             /* a tone on the speaker: hz, ms (blocking for ms) */
    void (*backlight_wake)(void);                                       /* switch the backlight on / restart its timer (the user did something) */
    int  (*cpu_clock)(int mhz);                                   /* 240 / 120 while this app runs (apps only); other values read */
    /* who am I */
    void (*self)(cec_self_t *out);
    uint32_t (*launch_arg)(void);                                 /* the arg of dk->launch / screen_open (read once) */
    /* own data area (behind the package, deleted with it) */
    uint32_t (*data_size)(void);
    bool (*data_read)(uint32_t off, void *buf, uint32_t len);     /* 0xFF where never written */
    bool (*data_write)(uint32_t off, const void *buf, uint32_t len);   /* read-modify-write of 4 KB sectors: keep it rare */
    /* read-only assets of the package (images, fonts, tables: mkassets.py) */
    uint32_t (*asset_size)(void);
    void (*asset_read)(uint32_t off, void *buf, uint32_t len);          /* copy len bytes from offset off of the package assets (0xFF beyond the end) */
    uint32_t (*asset_addr)(void);                                 /* SPI address of the blob (for gfx->asset_img / font) */
    /* settings (declared in package.json "settings"; kept in the settings sector) */
    int  (*cfg_count)(void);
    int  (*cfg_find)(const char *key);                            /* index, -1 = none */
    bool (*cfg_item)(int i, cec_cfg_item_t *out);                       /* description of setting i (key, label, type, range, options); false = no such setting */
    int32_t (*cfg_get)(int i);                                    /* number (bool / int / enum / freq); default when unset */
    int  (*cfg_set)(int i, int32_t v);                            /* 0 ok, -1 bad index / type, -2 out of range */
    int  (*cfg_text)(int i, char *out, int n);                    /* text setting -> out, returns the length */
    int  (*cfg_set_text)(int i, const char *s);                         /* store a text setting: 0 ok, -1 not a text setting, -2 too long */
    void (*cfg_reset)(void);                                      /* all back to the defaults */
    /* screens and other packages */
    int  (*screen_open)(int id, uint32_t arg);                    /* open a Dock screen (0..50, maybe replaced by the skin) or a
                                                                     skin screen (51..). Apps: the app ends first. 0 ok, -1 none */
    int  (*screen_now)(void);                                     /* CEC_SCR_* on display, -1 = an app */
    int  (*launch)(const char *pkg, int entry, uint32_t arg);     /* start an entry of an installed package (queued). 0 ok, -1 none,
                                                                     -3 an app runs and the caller is not it */
    uint32_t (*res_ctl)(uint32_t cmd, uint32_t arg);              /* talk to the running resident (cec_res_cb_t.ctl); 0xFFFFFFFF none */
    /* text input: the active keyboard package (CPK_KIND_INPUT) or the Dock's built-in multi-tap editor takes the keys
       and the screen until it is done; then the app gets event(CEC_AE_INPUT_DONE, ok). The request must stay valid. */
    int  (*text_input)(const cec_input_req_t *req);               /* 0 started, -1 another input runs */
    /* tray mark of a resident (a coloured line along the top edge; 0 = off) */
    void (*tray_set)(uint16_t color, uint16_t blink_ms);
    /* --- CEC_DOCK_VERSION 1 ends here --- */
    /* open the pop-up entry `entry` of package `pkg` over the calling app; the app's key / tick pause until it is done, then
       event(CEC_AE_POPUP_DONE, 1 done / 0 cancelled). 0 started, -1 no such popup / load failed, -2 another popup or text input runs */
    int  (*popup)(const char *pkg, int entry, cec_popup_req_t *req);
    /* --- CEC_DOCK_VERSION 2 ends here --- */
    /* version 3: the launcher API - what a skin's own main menu needs (the entries the user can start, their icons, the radio's
       own menu items). The radio's menu items are the top level of the settings tree (sys->cfg_info with depth 1; .icon = its
       icon for menu_icon); open one with screen_open(CEC_SCR_MENU, top index + 1): back goes to the main menu (launcher);
       with CEC_MENU_BACK_SETTINGS | (top index + 1) back goes to the settings screen (a skin's own setup). */
    int  (*entry_count)(void);                                    /* launchable entries of the installed packages (menu entries, popups, the active skin's apps) */
    bool (*entry_info)(int i, cec_launch_t *out);                 /* entry i (0 .. entry_count - 1): name, package, flags; false = no such entry */
    void (*entry_tile)(int i, int y, int x, int size, bool sel);  /* its icon as the Dock draws it (size <= 58) */
    int  (*entry_start)(int i, uint32_t arg);                     /* start it (as dk->launch: the calling app ends first); 0 ok */
    void (*menu_icon)(int icon, int y, int x, bool sel);          /* a 58 x 58 tile of the radio's own menu item (cec_cfg_t.icon); work21: the Dock's own tile, no factory icons */
    /* --- CEC_DOCK_VERSION 3 ends here --- */
    /* Dock 4: the event bus (CEC_BUS_*, docs/EVENTS.md) */
    bool (*bus_poll)(cec_bus_ev_t *e);                            /* the next event for the calling component (posted after it started); false = none */
    bool (*bus_last)(uint16_t id, cec_bus_ev_t *e);               /* the newest event with this id (also before the caller started; data only while it
                                                                     is among the last 8 - always for ALERT / SAT_PASS / RPT_AREA); false = none yet */
    int  (*bus_post)(uint16_t id, int32_t a, int32_t b, const void *data, int len);   /* resident packages only, id >= CEC_BUS_USER, len <= 28:
                                                                     0 ok, -1 bad id / length, -4 not a resident */
    /* --- CEC_DOCK_VERSION 4 ends here --- */
    /* Dock 5: StandAlone - the processor for the calling app only. While on, the Dock's loop runs just the keys, PTT, this app,
       the power switch and a battery check every 10 s (low battery turns it off); it leaves the BK4829 receive task, the
       Si4732, CAT / the cable (no PC tools, no log reading), GPS, the module tasks (decode, ...), residents and the status bar
       alone. Interrupts keep running (audio in / out, the 1 ms tick). It ends with the app. For games, emulators, tight timing.
       on: true / false; returns 1 if it was on, 0 if not, -1 not the foreground app. Check dk->version >= 5 first. */
    int  (*standalone)(bool on);
    /* --- CEC_DOCK_VERSION 5 ends here --- */
    /* Dock 6 (2026-12-02): a short text of the foreground app in the middle of the Dock's status bar ("standard" size apps):
       up to 23 characters, color RGB565 (0 = white); "" or NULL clears it; it goes when the app ends; a Dock alert has the
       place first. Change it only when the text changes (each change redraws the bar). */
    void (*status_text)(const char *text, uint16_t color);
    /* Dock 6: Auto CQ - plays the sound file the user chose in Radio > Auto CQ on the air (PTT on the current slot, 400 ms,
       the file, 400 ms, PTT released). CEC_ACQ_START: 0 started, -1 no sound file chosen (nothing happens), -2 busy (TX, audio),
       -3 TX refused, -4 no "tx" permission (apps). CEC_ACQ_STOP: stop now. CEC_ACQ_STATE: 0 idle, 1 keyed, 2 playing, 3 the end, 4 waiting between calls.
       CEC_ACQ_INFO (work25): the state | calls left << 8 | seconds to the next call << 16 | 1 << 24 while the next call waits
       for the squelch to shut (FM: never over a station answering; 2 s quiet first) (the Dock no longer writes it in the status
       bar: a skin shows it; an older Dock returns the plain state).
       A PTT press or the time-out also ends it. Skins and residents may call it (a key the user pressed). */
    int  (*auto_cq)(int cmd);
    /* --- CEC_DOCK_VERSION 6 ends here --- */
    /* Dock 7 (work9): say the digits of a text ('0'..'9'; the rest is skipped) with the radio's own number clips in the menu language,
       whatever the Voice setting is (the caller's own setting decides). Replaces a prompt playing. */
    void (*say_digits)(const char *text);
    /* --- CEC_DOCK_VERSION 7 ends here --- */
    /* Dock 8 (work10): how the calling app was started. CEC_HOST_RADIO = from the broadcast receiver (MENU held in the receiver app,
       the "radio host"): the receiver keeps playing and its audio is what the app hears (audio / scope / decoders); the app must
       not tune, change the mode or transmit (hide its TX), and when it ends the receiver app comes back. Only entries marked
       "radio_app": true in package.json (CPK_EF_RADIO) are offered there. The skin's menu gets CEC_HOST_RADIO too (show only the
       entries dk->entry_count lists - the Dock lists only the radio apps then - and say so in its title). */
    int  (*host)(void);
    /* --- CEC_DOCK_VERSION 8 ends here (9: float watch apps, no new member) --- */
    /* Dock 10 (work12): the NOAA SWPC 27-day HF forecast (CPF1, docs DATA_FILES.md 4b5) in its own SPI sector (written by the
       Manager; a "propmap.cpf" CECBridge puts in disk0 is moved there). Reads n bytes at offset off of the file; returns the bytes
       read, 0 = no valid forecast / past its end. The HF Forecast app reads it; the status bar shows the score of the frequency. */
    int  (*forecast_read)(uint32_t off, void *buf, uint32_t n);
    /* --- CEC_DOCK_VERSION 10 ends here --- */
    /* Dock 11 (work13): the forecast's score of hz for now: 0 closed .. 5 excellent, -1 = none (no forecast, no clock, past
       its days, below 3.4 MHz or above 30 MHz). Called by an app it is also the frequency the status bar's score shows while
       the app runs (an app with its own receiver: CEC Radio, CEC Digital). Cheap (a few SPI bytes): call it when drawing. */
    int  (*forecast_score)(uint32_t hz);
    /* --- CEC_DOCK_VERSION 11 ends here; append below --- */
} cec_dock_t;

enum { CEC_HOST_NONE = 0, CEC_HOST_RADIO = 1,     /* dk->host() (Dock 8) */
       CEC_HOST_RETURN = 2 };                     /* Dock 9: a "float_watch" app started again by the Dock after a reception */

/* the app's own copy of the Dock pointer (sdk/lib/crt0.c keeps it): dk_log() etc. use it */
#ifndef CEC_HOST
extern const cec_dock_t *dk;
#define DK_MOD(type, id, ver) ((const type *)dk->mod((id), (ver)))
#endif

#endif
