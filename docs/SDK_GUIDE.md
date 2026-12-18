# CEC Dock SDK guide

Everything you need to write a package for the RT-950 Pro running the **Dock** firmware (CECRT950ProBase). Read this
first, then `API_REFERENCE.md` (every function) and `COOKBOOK.md` (complete snippets). The SDK is complete without the firmware's source: what
the headers and these documents do not promise is not part of the API. Names like CEC Digital, CEC Radio or Basic Skin are published apps (the
App Store, PUBLISHING.md): you can run them to see an idea at work, their source is not in the SDK.

## 1. The model

* The Dock owns the radio (two BK4829 transceivers, the Si4732 broadcast receiver, the 240 x 320 display, keypad and
  encoder, GPS, Bluetooth, 4 MB SPI flash). It publishes everything as **API modules**: versioned tables of functions.
* A **package** (`.cpk`) is what the user installs. It has 1..7 **components** (compiled code), 1..16 **entries** (icons in
  the radio's main menu, or screens), 0..32 **settings** and an optional **data area** and read-only **assets**.
* Your component gets one pointer, `dk` (`cec_dock_t`), and returns its callbacks from `dock_main(entry)`.

```c
#include "cec_sdk.h"                        /* the Dock ABI + every module header + helpers */

static void on_key(uint8_t type, uint8_t key)
{
    if (type == EV_PRESS && key == K_EXIT) dk->quit();
}
static const cec_app_cb_t CB = { .key = on_key };

const void *dock_main(int entry)           /* entry = "id" of the icon the user picked (package.json) */
{
    dk_modules();                           /* fills gfx, radio, audio ... (NULL = not in this Dock) */
    gfx->fill(20, 0, 240, 300, C_BLACK);    /* "size": "standard" (4c): rows 0..19 are the Dock's status bar */
    gfx->text_c(150, "Hello", FONT24, C_BLACK, C_WHITE);
    return &CB;
}
```

## 2. Kinds of component (and of package)

| kind | `dock_main` returns | runs | slot / RAM | sample |
|---|---|---|---|---|
| `app` | `cec_app_cb_t { key, tick, exit, event }` | in the foreground, one at a time; started from its menu icon | 108 KB code / 30 KB RAM | `samples/hello` |
| `skin` | `cec_skin_cb_t { draw, tick, exit, screens }` | resident; draws parts of the Dock's main / radio screens | 48 KB / 3 KB | `samples/skindemo` |
| `resident` | `cec_res_cb_t { audio, tap, tick, key, ctl, exit }` | background service; receiver audio filter / tap; hotkeys | 20 KB / 2 KB | `samples/beacon` |
| `input` | `cec_input_cb_t { begin, key, tick, exit }` | a keyboard: runs when any app calls `dk->text_input` | 12 KB / 1 KB | `samples/keypadkbd` |
| `popup` | `cec_popup_cb_t { begin, key, tick, exit }` | loaded on demand OVER the current screen: menu icon, hotkey on the main screen, or `dk->popup` from an app (`POPUP.md`) | 12 KB / 1 KB (the keyboard slot) | `samples/multitap` |

One app, one skin, one resident and one keyboard can be active at the same time. A package has 1..7 components; an
**app component inside a skin package** may be at most 48 KB (unpacked) - a skin brings screens, not big apps. A **skin package** may also contain
**app components** whose entries replace Dock screens (`"screen": "launcher"`) or add screens 51.. (see `SCREENS.md`).
The user activates a skin / resident / keyboard package in Apps (hold LEFT 2 s, MENU on it) or from its menu icon.

## 3. Life of an app

1. The user picks the icon. The Dock checks the package (CRC, slot, Dock version), unpacks the component into the
   app slot, lends it 30 KB of RAM (the LCD canvas tail) and calls `dock_main(entry)`.
2. `key(type, key)` for every key event, `tick()` from the main loop (hundreds of times a second), `event(ev, arg)` for
   `CEC_AE_INPUT_DONE` (text input finished), `CEC_AE_RESUME` (redraw), `CEC_AE_CFG` (a setting changed).
3. It ends with `dk->quit()`, EXIT held 1 s (forced), `dk->screen_open` / `dk->launch`, or when the Dock takes the
   screen (PTT into the menu, the PC programming protocol). `exit()` runs, then the Dock releases everything the app
   started (receiver, Si4732, audio, transmitter, serial ports, open disk0 file, GPS if it switched it on, CPU clock).

**The key layout every app should follow** (EXIT back, MENU OK, * page, # option, A/B band / mode, V/M start / stop, no
shortcuts on the arrows) and **drawing without flicker**: docs/KEYS.md.

**Keys** (`cec/key.h`): `K_0..K_9 K_STAR K_HASH K_MENU K_EXIT K_UP K_DOWN K_LEFT K_RIGHT K_SIDE_A K_SIDE_B K_VM K_AB`,
`K_PTT` (press / release), encoder: `type == EV_ENC`, `key == K_ENC_CW / K_ENC_CCW`. Types: `EV_PRESS` (short press,
delivered at release), `EV_LONG` (held ~1 s), `EV_REPEAT` (arrows held), `EV_RELEASE`.

## 4. Drawing

* 240 x 320 RGB565, `x` = column 0..239, `y` = row 0..319, most functions take `(y, x, ...)`. A `standard` app draws from y 20
  down (4c); `gfx->title()` draws y 28..51.
* OEM bitmap fonts `FONT12` (6x12), `FONT16` (8x16), `FONT24` (13x24); `gfx->big_digits` (19x26 digits).
* **Canvas** (no flicker): `gfx->canvas_open(x0, x1, y0, y1, bg)` ... draw ... `gfx->canvas_flush()`. Up to 240 x 80 px
  for skins / residents; an app has only 16 rows unless its component is linked with `<comp>_RAM_TOP := 1` (Makefile):
  then 76 rows and 1 KB of static RAM (the rest of the RAM window is the canvas).
* Anti-aliased fonts: `cec/font.h`. `font->text(&f, y, x, utf8, fg, bg)`; `bg = CEC_BG_CANVAS` blends over what is in the
  open canvas.
* **Standard fonts (work31) - use these.** The Dock keeps six fonts in the radio's SPI flash (0x038000, written by the
  Manager when it connects; `sdk/fonts/stdfonts.bin`, `sdk/tools/mkstdfonts.py`): `font->open_std(&f, CEC_FONT_S11)` -
  Barlow Semi Condensed SemiBold `S11 S14 S20` (text) and JetBrains Mono Bold `M11 M16 M26` (tabular numbers), ASCII plus
  `°±²µ·ΔΩπ…√∞≈` (S) / `°±²µ·ΓΔΩθλπ…←↑→↓√∞≈▲▼✓` (M). Check `font->h.ver >= 2`; false = not written yet (connect the
  Manager once). **Do not put these fonts (or other fonts) in a package's assets**: each copy costs ~25 KB of the radio's
  app space. Use another font only when the app truly needs a size or glyph the set lacks - then one asset font with only the
  characters it draws (`range` / `chars`, see 6). The emulator starts with a blank SPI flash (a radio that never met
  the Manager), so `docktest.py` and the MCP `emu_start` first write `sdk/fonts/stdfonts.bin` to 0x038000 over the A5
  data session, as the Manager does - no step needed. `{"std_fonts": false}` in a test.json starts without them (to test
  the app's "no fonts" path). If an app still draws no text, read the log: `[dock] font: standard fonts missing / damaged`.
* Images: `gfx->img565` (from RAM), `gfx->asset_img` (LZ4 packed asset, drawn while it is unpacked: no RAM needed).
* Colours: `C_BLACK C_WHITE C_BAR C_SEL C_YELLOW C_RED C_GREEN C_BLUE C_CYAN C_ORANGE C_GRAY C_DKGRAY`, `RGB565(r, g, b)`.

## 4b. The Dock table and the modules

**Versions.** Ask for what you use, not for a firmware number: a module's version with `gfx->h.ver >= 2` or `dk->mod(CEC_MOD_FONT, 2)` (NULL = not
there), a member of `dk` with `dk->version >= 6`. What came with which version: `VERSIONS.md`.

`dk` (`cec_dock_t`, `cec_dock.h`): modules (`dk->mod`), time (`millis`, `delay_ms`), `quit`, log (`dk->log`, the
`dk_log()` helper: read by tests and the Manager), `self`, `launch_arg`, own data area (`data_read/write`), assets
(`asset_read`, `asset_addr`), settings (`cfg_find`, `cfg_get`, `cfg_set`, `cfg_text` ...; helpers `dk_cfg("key", def)`,
`dk_cfg_str`), screens (`screen_open`, `screen_now`), `launch` (another package's entry), `res_ctl` (talk to the
resident), `text_input` (keyboard), `tray_set` (resident), `cpu_clock`.

After `dk_modules()` these pointers are set (`cec_sdk.h`; NULL when the Dock does not have the module):

| pointer | header | for |
|---|---|---|
| `gfx` | cec/gfx.h | drawing, OEM fonts, images (RGB565, LZ4 assets), off-screen canvas, menu tiles |
| `keys` | cec/key.h | key state, digits, beep |
| `radio` | cec/radio.h | own receiver (FM / AM / DSB / CW), VFO slots, memory channels, events, radio state, BK4829 registers |
| `tx` | cec/tx.h | FM transmission of your DAC audio, carrier keying (CW, custom), DTMF, the radio's voice PTT, the microphone as a wide FM transmitter (v4) - needs `perms: tx` |
| `bcast` | cec/bcast.h | Si4732 broadcast receiver (FM / AM / SSB / CW), SW station list |
| `audio` | cec/audio.h | receiver audio in (9600 Hz), DAC out, speaker |
| `gps` | cec/gps.h | position, UTC, satellites, NMEA, own call / grid |
| `uart` | cec/uart.h | cable / Bluetooth serial port - `perms: uart` (PC Monitor / PC Audio protocols: `docs/PC_AUDIO.md`) |
| `ftx` / `wspr` | cec/ftx.h, cec/wspr.h | FT8 / FT4 decode + TX, WSPR decode + TX (wspr version 3: `tx_start(sym162, dial, audio, power)`, 4-FSK of the carrier, not FM), waterfall rows (sample: `samples/digital`) |
| `aprs` | cec/aprs.h | stations heard, messages, send, beacon; v2 (Dock 2026-12-03): the APRS settings (`get` / `set` / `text` / `set_text` / `clear`) |
| `sweep` | cec/sweep.h | RSSI sweep (band scope); per point ~2 ms of wait (`settle_us`) - the BK4829 RSSI needs it; `stop` keeps the receiver (Dock 2026-12-04) |
| (radio v4) | cec/radio.h | `scope` / `scope_seq`: a band scope measured between the receive ticks of the main screen (work22) |
| (helper) | cec/fentry.h | the common frequency entry: digits, `*` MHz done, `#` / MENU set (header only, work20) |
| `disk` | cec/disk.h | disk0 files (400 KB of SPI flash, 548 KB with Dock 9+; optional LZ4): recordings, TLE, SW list, your own files |
| `codec` | cec/codec.h | LZ4, G.726, CRC-32 |
| `pkg` | cec/pkg.h | Dock 1.8: the package pool for app managers - list, sizes, the largest free run, remove, empty a data area, install from / copy out to disk0, move (Defrag), fix; perms `pkg` for the changes (app: App Manager) |
| `font` | cec/font.h | anti-aliased UTF-8 fonts (CFNT) |
| `sat` | cec/sat.h | satellite passes / look angles; v2 reads the disk0 catalogue `sats.tle` (sample: `samples/satlist`) |
| `sstv` | cec/sstv.h | SSTV receive / transmit, 33 modes, AFC, FSK ID (v2; sample: `samples/sstvdemo`, app: SSTV) |
| `mathf` | cec/math.h | sinf cosf sqrtf atan2f ... |
| `sys` | cec/sys.h | battery, theme, the radio's settings tree, system info, event log, 224 KB XRAM; v3 the power monitor (pwr_mon) |
| `skin` | cec/skin.h | VFO / radio / broadcast state and the classic look, for skins |
| `scope` | cec/scope.h | spectrum + waterfall drawn by the Dock: the receiver audio spectrum (the Dock takes the audio, FFT in the app's memory), `cols` / `smooth` for any bins (RSSI sweeps), `spectrum()` bars, a 4 / 8 bit waterfall, palettes (Dock 2026-11-28) |
| `decode` | cec/decode.h | FT8 / FT4 / WSPR as a service: the app lends the memory and says start; the Dock takes the audio, keeps the slot clock (GPS / a time station heard by `hfdec` / the user's mark; the MCU clock in between, never moved by the Dock), decodes, keeps the strongest lines, draws the engine's waterfall (sample: `samples/decodesvc`, 1.3 KB). **v2: the QSO service** (`perms: tx`): every decode goes to the WSJT-X sequencer, the Dock transmits its message in our slots (0.5 s in, BK4829) and logs the finished QSO; the app calls `qso_begin` / `qso_cq` / `qso_answer` / `qso_send` / `qso_halt` and shows `qso_state` (app: CEC Digital). TX only on 18.068-18.168, 21.000-21.450, 24.890-24.990, 28.000-29.700 MHz. **v3: `wf_live(y, h, style)`**: a waterfall that never restarts (the LCD's own vertical scrolling, no app memory), the call sign of every decode written at its audio frequency and moving down with it; the Dock draws it, the app leaves the band alone; `h = 0` stops it |
| `wmap` | cec/map.h | a dot world map with the day / night shade, EiBi country positions and marks; version 2 (work30): `vec_size()` / `vec_read()` give the **vector world map** in the SPI flash (land, lakes, borders, Natural Earth 1:110m, airmap.db format "AIRM", `MAP_FORMAT.md`), written by the Manager on connecting (with the SSB patch) at SPI 0x0B6000; the app draws it (Airband RX: to x32). Check `wmap->h.ver >= 2`; read into the app's RAM (a static buffer, not the stack). Zoom policy: the dot map is the first zoom, this vector map the next ones up to x32; past that only where the user loaded a regional map (Manager > Maps: disk0 `maps/<name>.db` with roads / rivers / railways / place names, or the Airband page's `airmap.db`): `sdk/libs/cecmap` finds and reads them (Airband RX zooms to x8192 there) |
| `hfdec` | cec/hfdec.h | CW, RTTY (ITA2, 45.45 / 50 / 75 / 100 Bd, shift 170 / 450 / 850), WEFAX pictures (60 / 90 / 120 / 240 LPM, APT start / stop, phasing, 16 grey levels drawn by the Dock) and time signal stations (WWV / WWVH / BPM / RWM / HLA ticks, the minute mark, the WWV 100 Hz time code) as a service: the Dock takes the receiver audio in its interrupt and keeps the text / picture / clock; a time lock also sets the decode module's slot clock (sample: `samples/hfdecsvc`; app: CEC Radio tabs CW/TTY FAX TIME). One decoder service at a time (`decode` or `hfdec`) |
| `rfdec` | cec/rfdec.h | work16, the core of RF Hack: POCSAG 512 / 1200 / 2400 (BCH corrected, numeric / alpha), ACARS (AM MSK 2400), EAS / SAME, DTMF, Selcall 5-tone (ZVEI / CCIR / EIA), CTCSS / DCS (the BK4829's meter), and the OOK / FSK analyzers (pulse widths, the baud, bits as hex / inverted / text / UART 8N1 / Manchester guesses) - messages as text in the app's memory, a live stream and the waveform. Not possible on this audio path: AIS, radiosondes, TPMS, FLEX (listed with the reason). One audio decoder at a time |
| `qsolog` | cec/qso.h | work16: the contact log - count / max / get / add (an app logs its own contacts; time, frequency, mode and the last received signal are filled in) / last_signal. The Dock logs FT8 / FT4 contacts and CW contacts from the operator's own keying |
| (none) | cec/pkg.h, cec/probe.h | `dk->mod(CEC_MOD_PKG, 1)`, `dk->mod(CEC_MOD_PROBE, 1)`: not filled by `dk_modules()` |
| `dv` | cec/dv.h | Digital voice signalling (work9, Dock 2026-11-29+): DMR Tier II (repeater / simplex: caller ID, talk group / called ID, slot, colour code, talker alias, data headers, SMS text, CSBK), D-STAR (MY / YOUR / RPT1 / RPT2, the slow data message), System Fusion and P25 by their frame sync (P25 NAC). No voice. The app tunes `radio->rx_tune(f, RX_FM)` and lends ~14.5 KB (`mem_bytes()`); the Dock reads the receiver at 24 kHz with the BK4829 RX filters off, keeps an 8 bit audio ring of 340 ms and decodes in the main loop (draw at most ~100 ms per tick). `events()` / `state()` / `scope()`; speaker muted unless `CEC_DVP_MONITOR`. Not together with `decode` / `hfdec`. work30: `set(CEC_DVP_LOG, 1)` adds `CEC_DVK_LOG` analysis lines (D-STAR header sync / CRC with the calls read even when bad, late entry with 3 sync bit errors, superframe sync errors + slow data types, message parts, GPS / D-PRS text, the header repeated in the slow data, unknown blocks in hex; 16 events kept). D-STAR decisions: an equaliser trained on every sync, the header tried at +-2 bits and equalised again, a 10 ms clock gain, its own 5 ms DC (the carrier offset steps in with the carrier); the header de-interleave fixed on a real ICOM recording (received bit i = coded bit k(i)). Test signals: `sdk/testgen/gen_dv.py`, checked with a real recording. EXPERIMENT (work30): `set(CEC_DVP_VOICE, 1)` plays D-STAR voice (not in the released Dock: returns -1) through the DAC; needs ~25 KB of app memory (`mem_bytes()`). Dock receive range 14..1300 MHz (work30). App: DV Scanner |

Every function, with units and return codes: `API_REFERENCE.md`.

**Helper libraries** in `sdk/libs` (plain C, compiled into your component, documented at the top of each header):
`cecdsp.h` (biquads, Goertzel, FIR, FFT), `ceccrc.h`, `cecgeo.h` (distance / bearing / Maidenhead), `cecax25.c/.h`
(AX.25, APRS, AFSK 1200), `cecpocsag.c/.h`, `cecscan.c/.h` (scan engine). They call `sinf` / `snprintf` ...: add
`sdk/libs/dockc.c` (maps them to `mathf` / `dk->vsnprintf`) and `-I` the folder:

```make
main_SRCS    := main.c ../../sdk/libs/cecax25.c ../../sdk/libs/dockc.c
EXTRA_CFLAGS := -I../../sdk/libs
```

`cecscope.c/.h` (spectrum + waterfall, any frequency range: FFT of the receiver audio, RSSI sweeps, decoder rows -> display
columns, smoothing with peak hold, palettes, bars coloured by height, a waterfall of 8 or 4 bit levels drawn straight to the
LCD) is Dock-aware (gfx, mathf): add `../../sdk/libs/cecscope.c` and `-I../../sdk/libs`, no `dockc.c`. Since the Dock of
2026-11-28 the same is module `scope` (and `decode`, `wmap`): prefer the modules, the app stays small (CEC Radio).

`cecui.h` (a card / chip UI toolkit) is written for the old `cec_api_t`: use it only in a component built with the
compatibility kit (`COMPAT.md`, as Ferrite does).

## 4c. Screen size and the status bar

The Dock's standard status bar is 20 pixels high (`CEC_STATUS_H`, time, GPS / Bluetooth marks, battery, alerts in the
middle; `gfx->std_status_bar()`, gfx v2). Each app entry picks its screen with `"size"`:

| size | the app owns | the Dock |
|---|---|---|
| `standard` (newpkg default) | y 20..319 (240 x 300) | draws and keeps the status bar up to date (time, battery, alerts) |
| `full` | the whole 240 x 320 | draws nothing on top (no status bar, no resident tray mark) |
| `custom` (no "size": older apps) | everything; it may call `gfx->status_bar()` itself | draws the bar once at start |

Dock screens below the bar start at y 28 (the stock layout); rows 20..27 are blank there.

## 4d. What the Dock does for you (no app needed)

* **Settings**: an app's `"settings"` appear in **App Settings** (a top-level item since work36) (and System view > App Set); `"type": "group"`
  makes a one level sub-menu (`FT8 Setup > Call sign, Area`).
* **About** (menu About): firmware version / build, and every installed package with version, author, date.
* **Repeater mode** (Radio > Repeater > Repeater Mode, or hold 0 on the main screen) and **alerts** (Location, Time & Alerts: satellite
  passes, repeaters / APRS stations / places near) from the disk0 files of `DATA_FILES.md`.
* **TX bands**: the Manager keeps a database of countries' amateur TX bands and (work35, Radio setup > TX bands) a map of
  the radio's whole range where TX is painted in / erased by dragging (presets, invert, no TX); it writes at most 8 ranges
  into the Dock (CAT 0x30C0 / 0x3100); with ranges set, TX is allowed only inside them (airband stays receive only; one
  range 1-2 kHz = no TX anywhere). There is no TX Region menu in the radio.
* **Receive range**: no Work Band any more - every frequency the BK4829 tunes (18-580 MHz, 760-1000 MHz); below 64 MHz
  the low-band path and antenna relay are switched by frequency.
* **Main modes** (Channel / VFO > Main Mode; the CW settings in CW & Digital > CW; or a key bound to "Mode FM/AM/DSB/CW"): FM, AM (transmits FM), DSB (transmits
  narrow FM moved by the DSB TX shift) and CW (receives offset by the CW tone, the display shows the TX frequency; PTT
  is a straight key, or paddles on the jack: Morse key type, paddle swap, CW output, speed). **TX Ready** (CW & Digital > CW, work15: **Off / Instant / Arm 1st**): on the main screen in CW / FCW, PTT never transmits -
  each press switches the paddles **ready** (the jack becomes the key, the status bar's key icon blue) or **off** (the cable is
  the UART again for the Manager / CAT, no key sends, the icon grey). Instant: a touch sends at once. Arm 1st: the first touch
  only keys the transmitter (CW all set up; FCW the carrier without the tone), the next touches go out at once. Back to
  receive after **CW Delay** (also after the arming touch). Off: the work12 rule - the first PTT press takes the jack, then PTT
  is the straight key.
  Apps use the same keyer with `tx->cw_keyer` (tx v2) - CEC CW. On the main screen the jack (the cable's UART) becomes
  the key only at the first PTT press in CW / FCW (that press only switches): until then the Manager / CAT works; the status bar's
  key icon is grey, then blue.
* **Key mapping** (Keys): see `SCREENS.md`.
* **Event bus** (Dock 4): the Dock's services and residents broadcast events (GPS fix, minutes, battery, alerts,
  satellite passes, repeater area, packages, modes, TX); every component reads what it needs with `dk->bus_poll` -
  `EVENTS.md`.
* **StandAlone** (Dock 5): `dk->standalone(true)` gives the processor to the foreground app - the Dock's loop then runs only
  the keys, PTT, the app, the power switch and a battery check every 10 s (low battery ends it); it leaves the BK4829
  receive task, the Si4732, CAT / the cable (no PC tools, no log reading meanwhile), GPS, the module tasks, residents and its
  screens alone. Interrupts keep running (audio in / out). It ends with the app. For games, emulators, tight timing and
  register experiments. The Dock's own CW keyer runs StandAlone while it transmits (paddle timing).
* **Satellite reservations** (sat v5, work7 2026-12-09): the Dock computes no satellite on its own any more (the base firmware
  needs its CPU for the radio). An app computes a pass itself (`pass_set`) and stores it with `resv_pass(&p)`: the NORAD number,
  name, AOS / LOS (unix), its entry, the highest elevation and a score (0..100) - fixed, no recomputation. One per satellite (a
  new one replaces it), 8 at most; gone after its LOS. From AOS minus Alerts > Before AOS the Dock shows a card on any screen
  (not StandAlone / TX) with a 10 s countdown - MENU or the end of it starts the app's entry with the NORAD number as its launch
  argument, EXIT cancels and deletes the reservation. With Power & System > Power > Sleep Mode a stored pass also wakes the sleeping
  radio (the relay clicks "SAT <name>" in Morse). `resv_add` (v4: "next pass" / "every pass" computed by the Dock) is gone: it
  returns -3. Alerts > Satellite Pass / Auto Tune and `CEC_BUS_SAT_PASS` are gone too. CEC SAT (RESERVE this pass).
* **Power monitor** (SYS v3, work31): `sys->pwr_mon(&p)` - from the battery voltage alone (no current sensor): state
  (normal / charging / TX; charging also when full on the charger), mV, the current from the voltage slope (0.1 mA, + charge,
  sign solid, size rough; `ma_valid` after ~2 minutes), during TX the estimated RF watts (the sag, mapped to watt meter readings
  of one radio), the extra current and a rough SWR (`swr_warn` = High SWR; 255 = 31..64 MHz, the 30 MHz LPF). Power & System > Power >
  TX Meter "Watt": the FACE_METER kind 1 level is then watts (1 a bar) - a skin's TX meter should take the Dock's level.
* **Satellite telemetry** (module TLM): AX.25 1200 AFSK frames from the receiver audio, kept in the app's memory.
* **Status bar satellite icon** (work14): shown while there is a reservation, a satellite app runs or a pass card is up;
  green while a satellite is in view, orange blinking when a reserved one is about to rise (Alerts > Before AOS), a magenta
  dot = reservations exist. The card says "Satellite pass" (voice prompt 0x9D, `sdk/tools/voxextra.py`) when Voice is on.
* **Keys under load** (work14): the keypad is scanned in the 1 ms tick interrupt, so short presses are not lost while an app
  or a decoder keeps the main loop busy. The UARTs preempt the audio interrupts (no lost CAT / Bluetooth bytes).
* **QSO log** (work16, CW & Digital > QSO Log: Auto Log, Max Records 100 .. 1900, Logged): every contact in SPI 0x061000 (32-byte records,
  no space reserved for the maximum). Auto: FT8 / FT4 contacts of the QSO engine; CW contacts found in the operator's own keying -
  "<their call> [DE] <my call>" (100 % exact: what was sent, not a decode). Keys: QSO Log (no key has it by default): after a
  voice contact type their call, the time (GPS), the frequency, the mode and the last received signal (dBm, S-meter) are filled in.
  Apps: module `qsolog`. The Manager's QSO log page saves it as ADIF and clears the radio's log (CAT 13131 <- 0x71; count 0x3300).
* **RF decoders** (work16, module `rfdec`, app RF Hack): see the module table.
* **Phone remote** (work14, `CEC_BLE_PROTOCOL1`): the text `CEC_BLE_PROTOCOL1` on the Bluetooth port switches it from CAT to
  the remote protocol (frequency, VFO, mode, PTT, the receiver audio to the phone and the phone's voice on the air, G.726
  8 kbit/s, one way at a time); BYE or 10 s of silence returns to CAT. The status bar's Bluetooth icon is magenta while it runs. Its DATA frame is reserved for apps.
* **Voice packs**: the radio's two spoken languages can be any language (`sdk/tools/mkvoice.py`, the Manager's Voice
  page) - `VOICE_PACK.md`.
* **Skin, SSB patch, fonts, maps**: the Manager writes Basic Skin, the Si4732 SSB patch, the standard fonts and the world map into the radio when
  it connects. An app checks for what it needs (`bcast->ssb_ready()`, `font->open_std()` = false, `wmap->vec_size()` = 0).
* The PC (CEC RT-950 Manager) reads / changes every radio setting over CAT (`PACKAGE_FORMAT.md` §6) - also through its
  AI assistant.

## 5. package.json

```json
{ "name": "Hello", "version": "1.0", "author": "you", "desc": "what it does (63 chars)",
  "categories": ["utility", "learning"],          "REQUIRED 1..3: radio digital aprs satellite gps tools utility game emulator skin input audio logging emergency learning system"
  "description": "What it does, for whom, how to use it (keys, settings). 40..1000 bytes.",   "REQUIRED: the app store and AI assistants read it"
  "date": "2026-11-25",                           "optional (default: build date), shown in the Dock's About"
  "kind": "app",                                  "app | skin | resident | input | popup"
  "dock_api": 8,                                  "optional: the lowest dk->version it runs on; default = this SDK's (PUBLISHING.md)"
  "perms": ["tx", "radio"],                       "tx radio chwrite gps uart xram bcast audio pkg"
  "data_kb": 4,                                   "own data area 0..64 KB (dk->data_read / data_write)"
  "icon": "icon.png", "icon_fg": "#FFFFFF", "icon_bg": "#1E6FD0",
  "assets": "build/assets.bin",                   "only with ASSETS := assets.json in the Makefile"
  "components": [ { "kind": "app", "bin": "build/main.bin" } ],
  "entries":  [ { "name": "Hello", "comp": 0, "id": 0, "menu": true, "size": "standard" },   "size: standard | full | custom (see 4c)"
                { "name": "Tools", "comp": 0, "id": 1, "menu": "advanced", "icon": "tools.png", "icon_bg": "#C04000" } ],
  "settings": [ { "key": "level", "label": "Level", "type": "int", "min": 0, "max": 9, "default": 5, "unit": "dB", "step": 1 },
                { "key": "beep",  "label": "Beep",  "type": "bool", "default": 1 },
                { "key": "mode",  "label": "Mode",  "type": "enum", "options": ["Fast", "Slow"], "default": 0 },
                { "key": "call",  "label": "Call",  "type": "text", "size": 10, "default": "N0CALL" },
                { "key": "freq",  "label": "Freq",  "type": "freq", "min": 2700000, "max": 2800000, "default": 2726500 },
                { "key": "ft8", "label": "FT8 Setup", "type": "group", "items": [               "a group: one level down in System Settings"
                    { "key": "auto", "label": "Auto select", "type": "bool", "default": 1 },
                    { "key": "area", "label": "Area", "type": "enum", "options": ["EU", "NA", "AS"] } ] } ] }
```

(the quoted notes on the right are explanations, not JSON). The full reference is at the top of
`sdk/tools/mkcpk.py`. Icons (package `icon` and per entry `icon`), two styles:
* **glyph**: a PNG with a white / grey glyph on a transparent or black background, or 32 x 32 text art (`#` = ink,
  `.` = empty): the radio draws it in `icon_fg` on a rounded tile of `icon_bg` (40 x 40 glyph area).
* **color**: any coloured PNG (draw it big and square, edge to edge): stored as a 58 x 58 RGB565 picture; transparent
  parts show `icon_bg`. The radio rounds the corners and draws the white selection frame itself, so do not draw
  rounded corners, a frame or a shadow into the picture.
`"icon_style": "auto"` (default: a PNG with colour becomes `color`), `"glyph"` or `"color"`, per package or entry. Settings appear in System Settings > App Set (unless `"system": false`), are kept on update and
deleted with the package; read them with `dk_cfg("level", 5)` / `dk_cfg_str("call", buf, n)`.

## 6. Makefile and assets

```make
PKG        := hello                 # -> build/hello.cpk
COMPS      := main                  # components, in the order of package.json "components"
main_KIND  := app                   # app | skin | resident | input | popup
main_SRCS  := main.c util.c
main_RAM_TOP := 1                   # optional (apps): 76 canvas rows, 1 KB static RAM
ASSETS     := assets.json           # optional: fonts / images / tables -> build/assets.bin + build/assets.h
include ../../sdk/dock.mk           # path to the SDK
```

`assets.json`:

```json
{ "assets": [
  { "name": "T22",  "type": "font", "ttf": "fonts/MyFont.ttf", "height": 22, "range": ["0x20-0x7E"] },
  { "name": "LOGO", "type": "rgb565", "file": "logo.png" },
  { "name": "TABLE","type": "raw",  "file": "table.bin" } ] }
```

`build/assets.h` gets `ASSET_<NAME>_OFF / _LEN` (and `_W / _H` for images). Use them with
`font->open_asset(&f, ASSET_T22_OFF)`, `gfx->asset_img(y, x, ASSET_LOGO_W, ASSET_LOGO_H, ASSET_LOGO_OFF, ASSET_LOGO_LEN)`,
`dk->asset_read(ASSET_TABLE_OFF + i, buf, n)`. Fonts must have a licence that allows embedding (OFL fonts are fine).
Prefer the Dock's standard fonts (section 4, `font->open_std`) over font assets - an asset font is for a size or glyph they lack.

**More static RAM** (apps): the 30 KB RAM window is shared with the canvas. `main_RAM_TOP := 1` gives 1 KB of static RAM
and 76 canvas rows; `main_LDS := ../../sdk/link/app30k.ld` gives all 30 KB and 16 rows (memory
for the decoder services); an own linker script gives any split (a copy of `sdk/link/apptop.ld` with `WRAM ORIGIN = 0x20009600 - size`); the canvas keeps `(ORIGIN - 0x20000000) / 480` rows, so draw in bands of that height (18 KB
static = 41 rows).

## 7. Rules

* **Every app you publish has a `manual.json`** (docs/APP_MANUAL.md): its keys, screens, how-tos, FAQ and limits in plain words. `make`
  writes `build/<pkg>.json` beside the package; the Manager shows it and its AI assistant answers from it.
* Callbacks return fast: `tick` / `key` < 50 ms, skin `draw` < 20 ms; audio callbacks run in interrupt context (no
  drawing, no flash, no logging there).
* The stack is the Dock's (about 4 KB free): keep locals small (< 1 KB), no recursion, no large arrays on the stack.
* No `malloc`, no newlib: use `dk_sprintf` (= `snprintf`), the string functions declared in `cec_sdk.h`, `mathf->sinf` ...
  Floats are single precision (`-fsingle-precision-constant`); **Never use `%f`** in `dk_sprintf` /
  `dk_log`: on Docks up to 1.8 it restarts the radio. Print scaled integers (`"%ld.%02ld"`, see `samples/gpsinfo`).
* Never block; poll in `tick` (time: `dk->millis()`). Never write the flash in a loop: `dk->data_write`, `dk->cfg_set`
  rewrite a 4 KB sector each time.
* Permissions (`perms`): `tx` for anything that transmits, `radio` to change VFOs / the settings tree, `chwrite` for
  channels / satellites / waypoints, `uart`, `gps`, `xram`, `bcast`, `audio`. Without them the guarded calls fail.
  **SRAM: plan for 96 KB.** The 224 KB mode (128 KB XRAM via `sys->xram()`, `xram` permission) needs the option byte EOPB0,
  and radios ship with flash access protection on, which keeps the option byte untouched (clearing the protection erases the
  whole flash, bootloader included). So `sys->xram()` is NULL on almost every radio: check it and fall back - the Dock's decode
  service runs FT8 / FT4 / WSPR in the app's 30 KB window. On a radio without the protection PTT + 0 held at power-on toggles
  the mode, and `sys->xram_mode(true)` (sys v2) asks for it (-1 = protected).
  Speed: the chip runs only the first part of the flash without wait states (256 KB in the 96 KB mode, 128 KB in the 224 KB
  mode); past it code runs **3x slower** (measured on a radio at 120 MHz: Dock log line `flash speed`). Apps live at
  0x080D0000, past it in both modes. Time-critical app code: keep it small, call the Dock's services (DSP, decoders, FFT run
  in the fast region), or copy a hot loop to RAM. 240 MHz still helps (more cycles per second).
* **Things an app can ask the Dock for** (check `dk->version` first; details in VERSIONS.md): a text in the status bar `dk->status_text` (6), Auto CQ
  `dk->auto_cq` (6), spoken digits `dk->say_digits` (7), `"radio_app": true` = a decoder offered inside the broadcast receiver (8), `"float_watch": true` =
  the radio keeps receiving behind the app (9), the HF forecast `dk->forecast_read` (10) / `forecast_score` (11), module PROBE (12).
* **Transmitting**: TX_RULES.md. **Publishing** and the Dock version a package needs (`dock_api`): PUBLISHING.md.
* A module that is missing returns NULL from `dk->mod()` / is NULL after `dk_modules()`: check before use when you need a
  newer version (`dk->mod(CEC_MOD_SAT, 2)`).
* The package name is its identity: installing a package with the same name is an update.

## 8. Build, test, install

```
cd samples/hello && make                                   -> build/hello.cpk
python -I sdk/tools/docktest.py samples/hello/test.json    emulator test (exit code 0 = pass); TESTING.md
python -I sdk/tools/mkcpk.py --info build/hello.cpk        what is inside
python -I sdk/tools/cpkinstall.py install COM5 build/hello.cpk   a real radio (programming cable)
```

The CEC RT-950 Manager installs packages too (Apps page). An AI agent can do all of it through the MCP server in `MCP/`.

## 9. More

`SCREENS.md` (screen ids, skins, replacing screens) · `KEYBOARD.md` (input packages) · `POPUP.md` (pop-up apps) · `VERSIONS.md` · `PUBLISHING.md` (dock_api, App Store) · `TX_RULES.md` · `MAP_FORMAT.md` · `SSTV.md` · `RUST.md` · `DATA_FILES.md` (disk0: folders, shortwave list, satellites + their frequencies, repeaters, places, LZ4) · `PACKAGE_FORMAT.md` (the binary
format, the install protocol) · `COMPAT.md` (old CEC App Store apps) · `COOKBOOK.md` (snippets) · `TESTING.md` ·
`TROUBLESHOOTING.md`.
