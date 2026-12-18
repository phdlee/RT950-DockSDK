# Versions: which Dock has what

Two numbers, do not mix them up:

* **`dk->version`** (`CEC_DOCK_VERSION`, now 12) - the version of the `dk` table. It decides whether a package may start (`dock_api`,
  PUBLISHING.md). In these documents: "Dock 6", "Dock 12".
* **The firmware's version** the user sees in About ("Ver1.8"). In these documents: "Dock 1.8".

Each module has its own version (`h.ver`). The current ones are in the first table of API_REFERENCE.md.

## `dk->version`

| version | new |
|---|---|
| 1 | modules, settings, own data, assets, screens, text input |
| 2 | pop-ups: `dk->popup`; packages with up to 7 components |
| 3 | the launcher API for skins: `entry_count` / `entry_info` / `entry_tile` / `entry_start`, `menu_icon` |
| 4 | the event bus: `bus_poll` / `bus_last` / `bus_post` (EVENTS.md) |
| 5 | `standalone` |
| 6 | `status_text`, `auto_cq` |
| 7 | `say_digits` |
| 8 | `host()`, `"radio_app"` |
| 9 | `"float_watch"`, disk0 larger |
| 10 | `forecast_read` |
| 11 | `forecast_score` |
| 12 | module PROBE |

A radio with a lower version than the package's `dock_api` refuses to start it: "needs a newer Dock". The user then updates the firmware
with the CEC RT-950 Manager.

```c
if (dk->version >= 6) dk->status_text("RX only", C_YELLOW);          /* a package with "dock_api" below 6 must check */
const cec_probe_t *probe = dk->mod(CEC_MOD_PROBE, 1);                /* NULL: this Dock has no such module */
```

## Details by `dk->version` and module

* **Dock 6 (2026-12-02)**: `dk->status_text(text, color)` puts a short text of the app in the middle of the Dock's status bar
  (CEC Digital: "FT8 TX ready / RX only / QSO report"); `dk->auto_cq(CEC_ACQ_START)` plays the sound file the user chose in
  Radio > Auto CQ on the air (PTT, 400 ms, the file, 400 ms, release; needs the `tx` permission; -1 = no file chosen: nothing
  happens). Check `dk->version >= 6`. work24: the microphone is off for the whole call (the DAC holds the TX audio, silent
  around the file), the status bar shows "AUTO CQ 10 TX" / "AUTO CQ 9  12s" (calls left, seconds to the next), and EXIT
  stops it (on the air or in the wait).
* **Dock 7 (work9, 2026-12-09)**: `dk->say_digits("70")` says digits with the radio's own number clips in the menu language,
  whatever the Voice setting is (for a package's own voice guidance setting, as Basic Skin's *Sunlight voice*). Check
  `dk->version >= 7`. The event `CEC_BUS_BAND_PICK` (13) tells a skin the band picked with PF1 held + the dial (a = band,
  -1 = the pick ended); PF1 released tunes to it.
* **Dock 8 (work10, 2026-12-10): radio apps.** In the broadcast receiver (CEC Radio, role RADIO) MENU held opens the skin's menu
  titled "Radio apps" while the receiver keeps playing; it lists only the app entries marked as radio apps. Starting one keeps
  the receiver on (its chip, frequency and audio stay as they are); when the app ends, the receiver comes back on its own (a
  second app chosen from that menu runs in between). Mark an app in package.json:

  ```json
  { "radio_app": true }                 (all entries; or "radio_app": true inside one entry of "entries")
  ```

  (entry flag `CPK_EF_RADIO` 0x40, `mkcpk.py`). Only pure decoders qualify: apps that listen to the receiver's audio (SSTV, FAX,
  RTTY, CW, a spectrum ...). Apps that tune (`radio->vfo_set`, `bcast->tune`), transmit, or need the transceiver's own receiver
  are NOT radio apps: leave the flag out (old apps have none, so they never show). An app tells how it was started with
  `dk->host()` (check `dk->version >= 8` first): `CEC_HOST_RADIO` = from the receiver - hide TX, tuning and the frequency keys,
  read the frequency / mode from `bcast->info_get()` (`bcast` permission) and decode the audio the Dock's services give
  (`sstv->rx_begin`, `scope->af_frame`, the decoders) as usual. `CEC_HOST_NONE` = started as always. The SSTV app is
  an example. Without a skin menu the Dock refuses MENU held with a beep.
* **SSTV Detect (work10)**: CW & Digital > SSTV Detect = Off or an installed app. On the main screen the skin's AF spectrum FFT (already
  running for its display) is checked for an SSTV leader (1900 Hz alone, then VIS / picture energy in 1100..2400 Hz); the Dock
  then starts the chosen app (not again for 15 s after an app ended). No FFT or audio of its own: it works only while the skin
  shows its AF spectrum (Basic Skin: the Main layout). The SSTV app picks up the picture from its line syncs (AUTO).
  Deliberately no load of its own (work12): with heavy CAT traffic (a PC program or the Bluetooth bridge polling) the skin
  draws less often and a leader can be missed. After a float watch app (Dock 9) was ended by the squelch there is no 15 s wait.
* **Dock 9 (work11, 2026-12-10): float watch apps.** An app without QSO functions (no TX, no tuning: a clock, a map, a
  dashboard) can let the radio keep receiving behind it, like the FM broadcast app of a handheld:

  ```json
  { "float_watch": true }               (all entries; or "float_watch": true inside one entry of "entries")
  ```

  (entry flag `CPK_EF_FLOAT_WATCH` 0x80, `mkcpk.py`). While such an app runs, the squelch opening (or PTT) ends it (its `exit` is
  called) and the main screen shows the signal; 5 s after the squelch closed (no TX, no key pressed on the main screen) the Dock
  starts the app again, and `dk->host()` returns `CEC_HOST_RETURN` (2) in that start, so the app may skip its intro and go
  straight back to where it was (keep that state in `dk->data_write` / static settings). EXIT on the main screen while the
  app waits cancels the return; EXIT in the app ends it for good; starting another app forgets it. HamClock is the example.
* **disk0 extension (work11, Dock 9)**: disk0 grows from 400 KB (100 sectors) to 552 KB (138 sectors; work12 Dock 10: 548 KB,
  137 sectors - 0x2FF000 is the SWPC forecast's). The 38 extra sectors lie in blank gaps of the Dock's own reserve (0x017000, 0x1D5000, 0x2CB000,
  0x2F4000); a sector there that holds anything else is never touched. Apps see one disk0 as before.
* **Dock 10 (work12, 2026-12-10): SWPC forecast.** The NOAA SWPC 27-day HF forecast (CPF1, DATA_FILES.md 4b5) lives in its own
  SPI sector 0x2FF000 (the Manager sends it on connecting; a disk0 `propmap.cpf` is moved there). `dk->forecast_read(off, buf,
  n)` reads it (0 = none). The status bar shows the score of the active VFO (the upper one) as a small Yagi whose elements light up in the score's colour, only
  with a valid clock and a forecast covering today; Display & Sound > SWPC Scroll (None, 1, 3, 5, 10 min; default 3 min) runs the
  forecast right to left over the whole status bar but the battery (Barlow 14 px, 30 px/s) after a minute without squelch /
  PTT; squelch (FM / AM) or PTT ends it at once.
* **Dock 11 (work13, 2026-12-10): `dk->forecast_score(hz)`** - the SWPC score (0 closed .. 5, -1 none / below 3.4 MHz / above
  30 MHz / no clock) of a frequency; called by an app it is also what the status bar's Yagi scores while the app runs (CEC
  Radio: its band tag, CEC Digital: its dial). **An app that draws `gfx->std_status_bar` itself** (no `"size": "standard"`) now
  gets its clock redrawn once a minute (only rows 0..19; the SWPC score shown is the one of the app's last forecast_score call).
  Nothing else runs for the bar while an app runs - no SWPC ticker, no forecast work: the CPU is the app's (FT8 decoding).
* **Dock 12 (work14, 2026-12-10): module PROBE (`cec/probe.h`)** - a measuring transmitter for research apps: one BK4829
  sends a weak carrier (APC <= 200, at most 2 s, TX frequencies only, `perms` "tx") while the other BK4829 listens a little
  off frequency and reads its RSSI; the battery sag during the carrier is the DC draw. One point at a time (`measure` /
  `poll`), run by the Dock's main loop so a carrier always ends; a guard ends it when the receiving chip reads ~-30 dBm.
  Get it with `dk->mod(CEC_MOD_PROBE, 1)` (not filled by `dk_modules()`). Apps: BK2 Lab (data collector, CSV in disk0
  `bk2lab/`), Ant Analyzer (relative sweep with OSL calibration).
  Also fixed: `radio->chip_of` / `bk_write` described chip 0 as UHF - chip 0 is the VHF one, chip 1 UHF and the low band.
* **Dock 13 (2026-12-10): DV v2 `dv->detect()` - CW & Digital > DV Detect (default Off)** - on the main screen (no app) the Dock
  looks at the AF spectrum; a flat 400-2400 Hz band (a DV modem, not speech) starts the DV decoder in the Dock itself while
  the squelch is open. `dv->detect(&d)` (`cec_dv_detect_t`) gives the state (LISTEN / LIVE / HELD 5 s after the squelch / GUESS), the protocol,
  the last decoded call (D-STAR MY / UR / RPT, DMR src / dst / slot / CC) and `canvas_rows`: without the 224 KB SRAM mode the
  decoder borrows the canvas tail like an app, so a skin draws in bands of at most that many rows (Basic Skin 1.25 does, and
  shows it in the box beside the details).
  2026-12-11: DMR is reported only after two syncs at a DMR distance or a good CRC and never while D-STAR runs; another
  protocol replaces the shown one after 0.6 s; the gate takes the FM de-emphasis out of the spectrum; a try without a result
  is repeated after 3 / 10 / 30 s of the same reception.
  CW & Digital > D-STAR Decoder (Off / an app): when DV Detect hears D-STAR the Dock starts that app with `dk->launch_arg()` =
  `0x80000000 | f10` (the frequency). DV v2 also has `dv->voice()`: the raw 72 bit D-STAR voice frames (`CEC_DVVF_START / END`
  records) - the Dock no longer decodes AMBE (licence); DV Scanner 1.9 does it itself .
* **Band memory and VFO Count (work29, Dock 2026-12-06)**: the Dock keeps per band (LF, 160 .. 10 m, CB, 6 m, VHF, UHF) the last
  frequency, mode, power, step and filter, shared by the VFOs; a keypad entry or the dial into another band takes that band's
  mode / power / step / filter (also a frequency set from the PC over CAT; a band never used starts with its usual mode, HF bands
  with a 1.0 kHz step and the wide width), the key functions "Band Up" / "Band Down" go to the next band's last frequency.
  Radio > "VFO Count" 2 = A and B only (A/B key, dual watch; selecting C is refused: `vfo_select(2)` -1); skins read it by
  that name.
  work6 (2026-12-08) band plan, from 14 MHz up (the radio receives nothing lower), MHz, each band from its edge to the next:
  17m 14, 15m 19, 12m 23, CB 26, 10m 28, 6m 40, FM (FM radio, wide FM) 60, Air 110, 2m 140, 135cm 200, 70cm 300, 33cm 580.
  work6: an app's `radio->vfo_set` that moves a slot into another band (rx or tx) gets that band's power (of the TX band),
  FM width and step as the main screen keeps them, unless its mask sets them itself; the band it left keeps the main
  screen's values (once, not the app's). The mode stays the app's. FT8 / FT4 transmissions (decode module) use the power
  of the band they go out on (it was a fixed Low).
* **tx v3 (work24)**: `tx->voice(true / false)` - the microphone on the air on the selected slot, as the radio's own PTT (an
  app gets PTT as the key `K_PTT`: call it at `EV_PRESS` / `EV_RELEASE`; CEC SAT's SAT QSO talks on the uplink this way).
* **Radio > Fake Mode** (2026-12-02): the BK4829's DSB is offered as USB and LSB (`cec_vfo_info_t.sb` / `cec_vfo_cfg_t.sb`:
  1 USB, 2 LSB, 0 plain DSB). Show the name from `sb` when mod is 2. USB (and AM) transmit the DSB TX Shift below the frequency,
  LSB above.
* **Radio > TX Delay** (2026-12-02, default 150 ms): before the PA comes up the Dock waits this long when an RF relay moved (an
  app's Si4732 path off the antenna, the low band relay). Every Dock transmit path does it (PTT, `tx->carrier_begin`,
  `tx->audio_begin`, FT8 / FT4, the CW keyer): apps need nothing.

## History of the firmware versions

The firmware's version (About, `sys->sys_info`) goes up by 0.1 with every change that touches the apps'
compatibility: a module's version, a struct, a behaviour apps rely on. Dock 1.1 (2026-12-08): FONT v2 (`open_std`), SYS v3
(`pwr_mon`), sat `cec_resv_t.min_score` / `CEC_RESV_SCORE`. An app checks the module version (`font->h.ver >= 2`), not the
Dock number. Dock 1.3 (2026-12-12): FTX v3 `tx_cal_get` / `tx_cal_set` - the per band TX correction (Hz) is the Dock's, one per band for
every digital app (CEC Digital, JS8CALL): read it when the band is set, write it when the user changes it.

Dock 1.4 (2026-12-14, work34): SYS v5 `cfg_text` / `cfg_edit` / `cfg_run` - a skin's setup edits every item of the radio's settings
tree in its own list (editors as text through `dk->text_input`; actions and CH-Memory / CH-Delete with `cfg_run`, which opens just
that item as the Dock's sheet and starts the setup again with `launch_arg() = CEC_MENU_NODE | path`); `cfg_meta` flag `CEC_CFGF_RUN`.

Dock 1.5 (2026-12-14): the settings tree is regrouped - Channel / VFO (the current channel / VFO only), Zone & Scan, Radio (the whole
radio), CW & Digital, APRS, Location, Time & Alerts, Display & Sound, Keys, Power & System; "Standby Set" is now "Dual Watch",
"RX Modulation" is gone (= Main Mode, Channel / VFO; in channel mode Main Mode is stored in the channel, as RX Modulation was). Item names are kept; find items by name (depth <= 3), never by path.

work36 (2026-12-14, still Dock 1.5): **App Settings** is a top-level action of its own between Keys and Power & System (a skin's
setup lists it as a row: Basic Skin 11 App Settings, 12 Power & System); **Auto CQ** (sub-menu) moved from CW & Digital to Radio;
"FT8 TX Method" / "FT8 DC Dev" are gone - FT8 / FT4 always transmit XTAL;
"Debug" is now Location, Time & Alerts > **Test GPS Mode**. Factory defaults of the extended settings: AM Improve ON; Power: TX Meter
Watt (est.), Sleep Mode until 50 %, Wake Morse ON, Batt Info OFF (a radio keeps what it has stored).

2026-12-17 (work18): the High SWR warning is left out of the build with its menu item "SWR Warning":
`pwr_mon` gives `swr_warn` = 0 always (no app change needed); the estimate `swr10` and the TX log line stay.

Dock 1.6 (2026-12-15, work37): TX v4 `mic_begin` / `mic_set` - the **microphone as a wide FM transmitter** on any frequency the
radio may transmit on (wireless microphone, guide / translation systems; the app Wireless Mic): the carrier of `carrier_begin`
modulated by the microphone, deviation = BK4829 REG_40 bits 0..11 (0x50A = the radio's FM voice, 0xFFF the widest), flags
`CEC_MIC_HIFI` (the TX audio band filters off), `CEC_MIC_NOPRE` (no pre-emphasis), `CEC_MIC_GAIN(1..15)`; the power is the
power step plus `carrier_level(1..255)` (a share of the calibrated APC: P ~ level^2). No time-out - the app ends it
(`carrier_end`, or its exit restores the BK4829 audio registers). Check `tx->h.ver >= 4`.

Dock 1.7 (2026-12-15, work38): **UART v2 `cat(port, f5, reply, max)`** - an app that owns the cable (or Bluetooth) port runs
FT-817 CAT frames through the Dock's CAT and gets the answer bytes, so a PC program keeps tuning / reading the radio while the
app has the link (PC Audio `A5 'C'`, CEC Remote; docs/PC_AUDIO.md, docs/REMOTE.md). 0xDD blocks and the restart / install / app
control writes to 13131 are refused (0x56). **TX v5 `CEC_MIC_LOW`** for `mic_begin`: at most 500 mW - the TX band limits do not
apply (any frequency of the receive range, never the air band); the Dock forces the low power step and caps `carrier_level` at
the 500 mW drive (VHF 245, UHF 205). Check `uart->h.ver >= 2` / `tx->h.ver >= 5`.

work39 (still Dock 1.7): `gps->clock()` src `CEC_CLK_GPSRTC` (7) = the GPS module's own clock without a fix - the lowest rank,
it only fills an empty clock (it ranked as GPS before and overwrote the Manager's time). Show it as uncertain. Every app with
bands takes PF1 (SIDE A) as the band switch (docs/KEYS.md).

Dock 1.8 (2026-12-16, work41): **module PKG v1** (`cec/pkg.h`, `DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1)` - not in `dk_modules()`) for an app
manager: `stat` (pool total / free / the largest free run = the biggest package that installs now), `count` / `info` / `layout`
/ `tile`, and with the new permission **`CEC_P_PKG`** (`"pkg"`, shown on install): `remove`, `clear_data`, `check_file` /
`install` (a package file in disk0 -> the pool: header + CRC checked, written with its magic erased, read back, then "CPK1";
`CEC_PKG_I_REPLACE | CEC_PKG_I_KEEP` = an update that keeps settings + data), `export_pkg` / `export_data` / `import_data`
(disk0 files), `move` (one Defrag step, power-safe: copy, compare, magic, old magic cleared; refused under 30 % battery unless
charging) and `fix` (a name twice after a power cut). The Dock keeps no RAM for it (no static variable; < 1 KB of the caller's
stack). The running app and an active skin / resident / keyboard are never removed, moved, replaced or emptied. Indexes change
after every change: list again. The pool walker now reads an erased magic over a sane header as free space (an interrupted
on-radio install). App: App Manager (App Manager: APPS / SEND / RECEIVE - CEC Share, data and apps over the air).
