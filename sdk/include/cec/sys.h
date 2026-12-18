/* cec/sys.h - module SYS: the radio as a system: power / battery / theme, the radio's settings tree (System Settings),
   system information, the event log, the 224 KB SRAM window. */
#ifndef CEC_SYS_H
#define CEC_SYS_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_SYS  CEC_FOURCC('S', 'Y', 'S', ' ')
#define CEC_SYS_VER  5u

typedef struct {
    cec_mod_hdr_t h;
    void (*power_info)(cec_power_t *out);                               /* battery 0.1 V and %, theme, CPU MHz, TX / GPS / Bluetooth / APRS flags, uptime */
    uint8_t (*battery_pct)(void);                                       /* battery 0..100 % */
    int  (*theme_get)(void);                           /* 0 dark, 1 night, 2 day, 3 cyber */
    void (*theme_set)(int theme);                                       /* set the user theme 0..3 (saved; only when the user asked) */
    void (*sys_info)(cec_sys_t *out);                                   /* version, uptime, GPS / Bluetooth / APRS state, inbox, channels */
    /* the radio's settings tree: path = indices from the root; cfg_set needs CEC_P_RADIO */
    int  (*cfg_info)(const uint8_t *path, int depth, cec_cfg_t *out);
    int  (*cfg_label)(const uint8_t *path, int depth, int opt, char *out24); /* text of option opt of an option node (out24: 24 bytes) */
    int  (*cfg_set)(const uint8_t *path, int depth, int opt);           /* choose option opt of an option node (what the menu does; saved); 0 ok, -1 bad, -3 CEC_P_RADIO missing */
    int  (*cfg_meta)(const uint8_t *path, int depth, cec_cfgmeta_t *out); /* more about a node: number range / unit, text length, help text */
    /* event log (APRS stations / messages, scan hits) */
    int  (*evlog_count)(void);
    bool (*evlog_get)(int i, cec_evrec_t *out);                         /* event i (0 = newest): source, time, frequency, who, text */
    void (*evlog_clear)(void);                                          /* empty the event log */
    /* 224 KB SRAM mode: 128 KB for CEC_P_XRAM apps (NULL / 0 otherwise). The 96 KB mode is the default and radios ship with
       flash access protection on, which keeps them there: expect NULL and fall back (the decode service runs in 96 KB) */
    void *(*xram)(uint32_t *size);
    void (*spi_read)(uint32_t addr, void *buf, uint32_t len);   /* any SPI NOR address, read only */
    /* --- version 1 ends here --- */
    /* version 2 (Dock 2026-11-28): switch the 224 KB SRAM mode (CEC_P_XRAM apps, e.g. a decoder that needs XRAM). The radio
       restarts (the option is latched at reset) and starts the calling app again. App code (0x080D0000..) runs at the same
       speed in both modes; the Dock keeps its hot code in the first 128 KB of flash. -1 is the usual answer (radios ship
       with flash access protection on). Returns only when nothing happened:
       0 already so, -1 flash protection on, -2 flash error, -4 no permission (-5 = refused: Docks of 2026-11-28 .. 12-01) */
    int  (*xram_mode)(bool on);
    bool (*xram_mode_on)(void);                                         /* the 224 KB mode is active */
    /* --- version 2 ends here --- */
    /* version 3 (work31, Dock 2026-12-07): the power monitor (estimates - see cec_pwrmon_t). A TX meter in a skin should take its
       level from the Dock's FACE_METER event (kind 1): it follows Power & System > Power > TX Meter */
    void (*pwr_mon)(cec_pwrmon_t *out);
    /* --- version 3 ends here --- */
    /* version 4 (work4, Dock 1.2): no new function - pwr_mon fills cec_pwrmon_t.soc / chg_why / ext (pad bytes before); the charge
       detection is new (several algorithms, the PTT recovery never reads as charging) and battery_pct() is the state of charge */
    /* version 5 (work34, Dock 1.4): every item of the settings tree in a skin's own setup - no radio screen of the whole group.
       An editor (CEC_CFG_EDIT: Offset, VFO Scan Range, CH-Edit Name, Callsign ...) is read and written as text: show it in your list,
       edit it with dk->text_input (cfg_meta: edit 1 number + unit, 2 text up to maxlen), store it with cfg_edit.
       Items with cfg_meta flag CEC_CFGF_RUN (actions: Zone Select, Scan SubCode, Sure to Reset?, About ...; options whose choice
       opens a second list: CH-Memory / CH-Delete) run with cfg_run: the calling app ends, the item opens by itself as the Dock's
       sheet over its screen, and when it closes the settings screen (CEC_SCR_MENU: the skin's setup) starts again with
       dk->launch_arg() = CEC_MENU_NODE | the item's path (cec_dock.h CEC_MENU_NODE_DEPTH / _PATH) - go back to that row.
       A sub-menu inside Channel / VFO and Zone & Scan follow the current VFO (channel mode lists MDF-A.., CH-Edit Name; frequency mode Step, Offset ..). */
    int  (*cfg_text)(const uint8_t *path, int depth, char *out24);      /* an editor's value as text ("0.6000" MHz, "136-174", "37 33 12"); -1 = not an editor */
    int  (*cfg_edit)(const uint8_t *path, int depth, const char *val);  /* store it (saved): 0 ok, -1 not an editor, -2 bad value, -3 CEC_P_RADIO missing */
    int  (*cfg_run)(const uint8_t *path, int depth);                    /* run one item by itself (see above): 0 started, -1 bad path / a sub-menu, -2 transmitting, -3 not the foreground app / no CEC_P_RADIO */
    /* --- version 5 ends here --- */
} cec_sysmod_t;

#endif
