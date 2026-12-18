# CEC Dock SDK samples

Small packages that show one subject each. Build any of them with `make` in its folder
(from the kit root: `make -C samples/<name>`). Run the package test with
`python -I sdk/tools/docktest.py samples/<name>/test.json`.

## Existing samples

| folder | kind | subject |
|---|---|---|
| `hello` | app | package tour: entries, settings, text input, own data |
| `beacon` | resident | tray mark, audio tap, hotkey |
| `keypadkbd` | input | letter-grid keyboard |
| `multitap` | popup | phone-keypad text entry over any screen |
| `memo` | app | notepad on disk0, settings, keyboard choice |
| `skindemo` | skin | amber skin + launcher menu + screen 51 |
| `bigread` | skin | large-print dark-card skin |
| `digital` | app | FT8 / FT4 / WSPR waterfall, decode, QSO |
| `decodesvc` | app | FT8 via the Dock decode service (smallest decoder) |
| `hfdecsvc` | app | CW / RTTY / WEFAX / time stations (`hfdec`) |
| `sstvdemo` | app | SSTV receive and test-pattern TX |
| `satdb` | app | browse disk0 `sats.tle` |
| `satlist` | app | satellite catalogue, passes, Doppler |
| `sattrackv1` | app | tracker with `satinfo.db` frequencies |
| `swdb` | app | browse disk0 `swlist.db` |

## New samples (SDK feature tour)

| folder | kind | subject |
|---|---|---|
| `gpsinfo` | app | GPS fix / stored position, UTC, Maidenhead grid |
| `sysinfo` | app | battery, theme, Dock version, `sys` / power monitor |
| `toneplay` | app | speaker tone with `audio->out_start` |
| `scopedemo` | app | AF spectrum bars (`scope` module) |
| `aprslist` | app | APRS heard list (read-only) |
| `bcastfm` | app | Si4732 FM broadcast receive |
| `qsoview` | app | contact log (`qsolog`) |
| `fontstd` | app | Dock standard fonts (`font->open_std`) |
| `busdemo` | app | event bus `bus_poll` / `bus_last` |
| `mapdot` | app | world dot map with day/night shade (`wmap`) |

UI strings in every sample are English. Read `docs/SDK_GUIDE.md` and the sample closest to your idea before writing a new package.
