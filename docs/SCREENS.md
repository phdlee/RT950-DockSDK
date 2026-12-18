# Dock screens and how a skin changes them

Every screen of the Dock has an id. **0..50** are the Dock's own screens, **51..254** are screens a skin package adds.

| id | screen | how a skin can change it |
|---|---|---|
| 0 `CEC_SCR_MAIN` | VFO / main screen | part hooks (`FACE_*`): the skin draws each part or calls `skin->classic(e)` |
| 1 `CEC_SCR_MENU` | System Settings (the radio's menu tree + "App Settings") | replace with an app entry |
| 2 `CEC_SCR_RADIO` | broadcast receiver (Si4732); `screen_open` arg 150..30000 = open it in AM on that kHz (SW list). An installed package with role RADIO (2) opens instead of the skin's own receiver (Dock 2026-11-28; CEC Radio) | part hooks (`FACE_R_*`) or replace |
| 3 `CEC_SCR_SPECTRUM` | spectrum scope - work19: no built-in screen, the app **Spectrum** | replace; any app may claim it |
| 4 `CEC_SCR_LAUNCHER` | main menu (MENU key): favourite items, "Apps", package entries, "System" | replace |
| 5 `CEC_SCR_APPS` | package manager | replace |
| 6 `CEC_SCR_APPSET` | System Settings > Apps (package settings) | replace |
| 7 `CEC_SCR_SEARCH` | frequency counter - work19: the app **RF Hack** entry Counter | replace; any app may claim it |
| 8 `CEC_SCR_NOAA` | weather channels - work19: left out (`DOCK_FEAT_NOAA 0`) | replace; any app may claim it |
| 9 `CEC_SCR_APRS` | APRS stations (arg 0) / messages (arg 1) / the newest message (arg 2, RX popup) / the newest station (arg 3, RX popup) - work19: the app **APRS** | replace; any app may claim it |
| 10 `CEC_SCR_SCANQT` | CTCSS / DCS detector - work19: the app **RF Hack** entry Tone Find | replace; any app may claim it |
| 11 `CEC_SCR_INFO` | about | (not routed yet) |
| 12 `CEC_SCR_REPEATER` | repeater mode (Dock 3; arg = repeaters.db index + 1, 0 = the last used) | replace |
| 13 `CEC_SCR_ABOUT` | About: firmware, installed packages (Dock 3) | replace |
| 14..50 | reserved for future Dock screens | |
| 51.. | screens of the active skin package | `dk->screen_open(51)` |

## Part hooks (draw a Dock screen your way)

The skin component returns `cec_skin_cb_t` with `screens = 1 << CEC_SCR_MAIN | 1 << CEC_SCR_RADIO` (the screens it
draws). The Dock calls `draw(e)` for every part of those screens. The main screen comes as `FACE_ALL` (everything),
`FACE_VFO` (a VFO block), `FACE_PANELS`, and single parts (`FACE_STATUS`, `FACE_PANEL`, `FACE_METER` ...). Inside
`skin->classic(e)` no further events come, so a skin that only restyles the frequency panel draws it after the
classic drawing of the bigger parts (sample: `samples/skindemo/face.c`). Read the state with the SKIN module
(`skin->vfo`, `skin->radio`, `skin->bcast` ...).

## Replacing a screen with an app

A skin package names an app entry with `"screen": "launcher"` (or a number). While that skin is **the active skin**
every way into that screen (the MENU key, a menu item, `dk->screen_open`) starts the entry instead. The app may open
the original with `dk->screen_open(<same id>)` (it ends, the Dock's own screen opens - no loop). When the app ends it
goes back to the main screen. The main screen (0) itself is never replaced by an app - restyle it with part hooks.

`dk->screen_open(id, arg)` from an app: the app ends first, then the screen opens. Ids 51.. start the entry of the
active skin package that has that screen id. `dk->screen_now()` tells which screen is on display.

## Tool screens claimed by apps (work19, Dock 2026-12-03)

The OEM tool screens are out of the Dock (spectrum, weather, tone find, counter, APRS). For ids 3, 7, 8, 9, 10 any **installed app package** (not only the active skin) claims the screen with an
entry `"screen": "spectrum" | "search" | "noaa" | "aprs" | "scanqt"`; the skin's own entry still wins. Every way into the
screen (menu items, key functions, Menu > APRS > Beacon List / Sms, the APRS RX popup) starts that entry with the arg above
(`dk->launch_arg()`). No app claims it: a note says which app to install ("Install the app Spectrum").

## The main menu (launcher)

Order: the favourite built-in items (`g_xs.menu_fav`; with `menu_simple = 0` every item), "Apps", the entries of the
installed packages that have `CPK_EF_MENU` (in pool order, the user can hide / show each in Apps > # > 0), "System".
"System" opens System Settings: every built-in item, "App Set" (package settings) and the entries marked Advanced.
Holding RIGHT 2 s on the main screen opens the main menu, holding LEFT 2 s the package manager, holding 0 repeater mode -
these are only the defaults of the **key mapping** (Keys menu, below).

A skin's own launcher (Dock 3, launcher API v3) lists what the Dock's launcher shows with `dk->entry_count()`,
`dk->entry_info(i, &cec_launch_t)`, `dk->entry_tile(i, y, x, size, sel)` and `dk->entry_start(i, arg)`; the OEM icons of
the radio's menu are drawn with `dk->menu_icon(item, y, x, size)`. To open one group of the radio's menu use
`dk->screen_open(CEC_SCR_MENU, top + 1)`; with `| CEC_MENU_BACK_SETTINGS` its EXIT comes back to the skin's settings
screen (the replaced screen 1) instead of the launcher.

**A skin's own settings screen (Dock 1.4, SYS v5).** Do not open the radio's group screen from inside your settings list: it
shows the whole group again (its title, the items above) - a menu inside the menu. List the tree yourself (`sys->cfg_info`) as
deep as it goes and handle every item in your list:

| item | how |
|---|---|
| sub-menu (`CEC_CFG_SUB`) | your next list level (Channel / VFO and Zone & Scan follow the current VFO: channel or frequency items) |
| option (`CEC_CFG_OPT`) | `cfg_label` / `cfg_set` (saved at once) |
| editor (`CEC_CFG_EDIT`) | `sys->cfg_text` shows the value in your row; edit it in your own number editor (`cfg_meta` edit 1, unit) or with `dk->text_input` (edit 2, `maxlen`); store with `sys->cfg_edit` (-2 = not a valid value) |
| action, or `cfg_meta` flag `CEC_CFGF_RUN` (Zone Select, Scan SubCode, Sure to Reset?, CH-Memory / CH-Delete ...) | `sys->cfg_run(path, depth)`: your app ends, that one item opens by itself as the Dock's sheet over your screen, and when it closes the settings screen (yours) starts again with `dk->launch_arg() = CEC_MENU_NODE \| path` - open your lists down to that row (`CEC_MENU_NODE_DEPTH` / `CEC_MENU_NODE_PATH`) |

Basic Skin's Setup does exactly this (and falls back to the group screen on a Dock before SYS v5).

**No stock menu (Dock 1.4, `DOCK_FEAT_OEM_MENU 0`).** The Dock no longer has the radio's own menu screens (icon grid, its lists,
editors, Save OK): the main menu (`CEC_SCR_LAUNCHER`) and Setup (`CEC_SCR_MENU`) come only from the skin. Without a skin that
replaces them, MENU shows "Setup needs a skin (Basic Skin)". `screen_open(CEC_SCR_MENU, top + 1)` still opens that group, as the
Dock's sheet. The settings tree (`sys->cfg_*`) and the sheet (cfg_run, number keys held, key functions) stay.

## The skin key hook (Dock 3)

A skin sets `CEC_SKIN_HAS_KEY` in `screens` and fills `cec_skin_cb_t.key(type, key)`: the Dock calls it first for every
key on the main screen (short presses at release, long presses as `EV_LONG`); return true when the skin used the key.
Basic Skin uses it for its Watch layout (A/B, EXIT, digits on a watch card).

## Key mapping (Dock 3)

Setup > Keys binds PF1, PF1 long, PF2, PF2 long, LEFT long, RIGHT long and 0..9 long to a Dock function
(Main Menu, Apps, App Settings, Repeater Mode, Mode FM/AM/DSB/CW, About, Radio, Monitor, Scan, ..., Beacon TX, ...) or
to an installed app entry. "Default" keeps the OEM function (the "... Default" items below). Defaults: RIGHT long =
Main Menu, LEFT long = Apps, 0 long = Repeater Mode. A binding on PF1 overrides the OEM PTTC setting. Deleting a
package removes the bindings to its entries. Stored in the Dock configuration sector (with the TX bands).

## Factory Skin and Basic Skin

* Factory Skin 1.1: the classic main screen, the full OEM menu grid as the launcher (every item,
  no short / System view) - everything drawn by the skin.
* Basic Skin ( shipped in the release zip): the icon menu (graphite tiles, signal-colour glyphs) and
  list Setup. Layouts (Setup > Skin & Layout):
  * **3 VFO** - (work19, no factory images any more) three compact panels in the skin's own look: name / state word,
    frequency (JetBrains Mono 40), W/N + mode + power, a thin S meter; an accent bar marks the selected slot; a chip bar
    at the bottom (VOX, DW, MON, SCAN, APRS lit when on, the lock); the cross-band repeater shows A >>> B;
  * **Sunlight** (work8, in place of 2 VFO) - one VFO for outdoor use: the transmissive TFT washes out in the sun, so
    everything that matters is pure black on pure white (setting *Sunlight look*: Day, or Dark = white on black), no mid
    greys, bold faces. Military style: a black header (VFO letter block, band, state block STBY / RX / TX / SCAN / MON),
    FREQ MHz label with the band or frequency DB name, the frequency in Barlow Semi Condensed SemiBold 64 inside corner
    brackets (the 10 Hz digits small; inverted while digits are typed), the channel number and name (or VFO and the TX
    frequency / SIMPLEX; the tone at the right when it fits), a 3 x 2 data grid in the order of Main's RADIO switches
    (SQL, POWER, MODE / STEP, WIDTH or FILTER, SHIFT; Main's DUAL W and AUTO CQ are its last two and are not on this screen),
    a 15-block signal / TX power bar with the S scale and dBm, and a footer with the date-time group (DDHHMMZ MON YY) and the
    GPS state or locator. Keys (work9) as Main's switches: LEFT / RIGHT pick a cell (inverted; the first press shows it),
    UP / DOWN change it while the pick shows (6 s), EXIT drops the pick. *Sunlight voice* (setup, shown only with the
    Sunlight layout; independent of the radio's Voice setting): a band change with the band keys says the band's number
    with the radio's own digit clips (2m: "2", 70cm: "7 0", CB: "1 1"; FM / Air: nothing);
  * **[0] held** on the main screen switches Main <-> Sunlight at any time (work9; it takes the place of [0] held = Repeater
    Mode while Basic Skin is active - give Repeater Mode another key in Keys if needed). PF1 held + the dial picks a
    band: the header shows the band picked (Main: the band strip's pill; Sunlight: a white block with PICK), the frequency
    stays, and letting PF1 go tunes to that band;
  * **Main** (work22, in place of Watch) - the selected VFO large on top (header: VFO, channel, state or power; MHz.kHz in
    JetBrains Mono 52 + the 10 Hz digits small), its details left (mode, filter, SQL, step, tones / shift, band or frequency
    DB), the filter drawn as a passband top right and under it the receiver audio spectrum (bars with peaks + a waterfall,
    `scope->af_begin` with the skin's own RAM, shared with the SCOPE tab's) while the squelch is open (else the call
    sign and locator); the sub VFO (A/B: the selected one is always on top, C takes the other's place) with a receive
    indicator; the S meter with S text and dBm. Tabs below (EXIT): RADIO push switches (LEFT / RIGHT pick, UP / DOWN change while the cursor shows: SQL, power, mode, step, WIDTH in FM / FILTER in SSB AM CW (work28: one switch), shift, dual watch, AUTO CQ; a memory channel is edited itself; all saved), SCOPE (`radio->scope`, radio v4: points around
    the main VFO measured between the receive ticks - settings Scope span (default 500 kHz, 41 points) / step / points per tick / wait; LEFT / RIGHT
    the span - and a 50 column waterfall), INFO (work27: Auto CQ settings, CW paddle / key type / speed, what the PF and held digit keys do); the box under the frequency shows the GPS (fix, satellites, UTC, locator, signal bars). The tab and the span are kept
    (package settings main_tab / scope_span); the row is drawn over its own noise floor (the lowest quarter, a low carpet).
  Broadcast receiver: the app CEC Radio (role RADIO). work19: the skin's own `radio` component (a port of
  the factory receiver with its images) is out of the build (`basicskin/radio/` kept; see its Makefile).
  Frequency entry (the Dock's main entry and the watch cards): `*` after 1-3 MHz digits is the decimal point, the digits
  after it are kHz (`27*125` = 027.125 MHz). Without digits typed, `*` keeps its function (Reverse / clear a card).
  The skin sets `CEC_SKIN_MAIN_PTT` (PTT = the selected VFO) and `CEC_SKIN_DRAWS_ENTRY` (it draws the Dock's digit
  entry in its own layout), and shows the repeater area from the event bus (`CEC_BUS_RPT_AREA`). 

## Aurora Skin (work35)

Aurora Skin 1.0: the functions of Basic Skin's Main layout in another look - glass cards on a night-blue
ground and one gradient accent (package setting *Accent*: Aurora teal -> violet, Sunset amber -> pink, Ice sky -> indigo;
**[0] held** = the next one). The screen: a hero card with the selected VFO (its letter in a gradient disc, channel / name,
a state chip RX / TX / SCAN / MON / AUTO CQ or the band / frequency DB name, the frequency in Barlow Semi Condensed 48 with the
10 Hz digits small, chips mode / width or SSB filter / power / step / tone or shift), a 28-bar gradient S meter with dBm
(TX: the power step or the watts), the sub VFO card, and three pages (EXIT; kept as setting *Page*): **CONTROL** - eight
tiles as Basic Skin's RADIO switches (LEFT / RIGHT pick, UP / DOWN change while the pick shows, EXIT drops the pick),
**SPECTRUM** - `radio->scope` around the main VFO and its waterfall (LEFT / RIGHT the span), **STATION** - UTC clock and date,
GPS fix / satellites / 6-character locator, call sign, battery, repeater in range or Auto CQ. MENU held = Auto CQ. PTT and the
digit entry as Basic Skin (`CEC_SKIN_MAIN_PTT`, `CEC_SKIN_DRAWS_ENTRY`). Not in Aurora: Sunlight, the AF spectrum / DV Detect
box, the band strip, the INFO key list.

## Skin flags (Dock 4, in `cec_skin_cb_t.screens`)

| flag | meaning |
|---|---|
| `CEC_SKIN_HAS_KEY` (bit 63) | the skin has the `key` callback (Dock 3) |
| `CEC_SKIN_DRAWS_ENTRY` (bit 62) | the skin draws the main screen digit entry (`skin->main_ex`: `entry_len`, `entry`); the Dock sends `FACE_PANEL` of the current slot on every digit instead of painting the digits at the factory positions |
| `CEC_SKIN_MAIN_PTT` (bit 61) | every PTT key transmits on the selected slot |

`cec_vfo_ex_t.cw_tone_hz` (Dock 4) gives the CW tone; `cec_batt_gauge(batt_level)` turns the classic battery icon index
into a 0..4 gauge (4 = full).
