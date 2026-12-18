# Setup and testing

## Tools

Windows x64. Install once, then open a new terminal:

```
winget install Python.Python.3.13
winget install ezwinports.make
winget install Arm.GnuArmEmbeddedToolchain
winget install Microsoft.DotNet.DesktopRuntime.8
python -m pip install pillow
```

Then ask the kit what is still missing (it changes nothing):

```
python -I sdk/tools/checkenv.py
```

Without winget: python.org (tick "Add python.exe to PATH"), developer.arm.com > Arm GNU Toolchain 14.2 "arm-none-eabi" for Windows,
dotnet.microsoft.com > .NET 8 **Desktop** Runtime x64. **Unpack the kit into a folder without spaces** (C:/CECDockSDK): GNU make cannot read
such paths. Your own packages may live in any folder.

* **Compiler**: Arm GNU Toolchain 14 (arm-none-eabi). `sdk/dock.mk` finds it: `make TOOLCHAIN=C:/arm/bin` (or the
  environment variable `TOOLCHAIN`), else `sdk/toolchain.mk` (one line `TOOLCHAIN := C:/arm/bin`), else
  `C:/tools/` or `D:/tools/arm-gnu-toolchain-14.2.rel1/bin`, else `arm-none-eabi-gcc` on the PATH.
* **GNU make** (run it from cmd / PowerShell; the rules use only Python for file operations).
* **Python 3** with Pillow (icons, images, fonts). Always run the tools with `python -I`.
* **Emulator**: `emulator/Rt950Cli.exe` needs the .NET 8 Desktop Runtime x64.
* **App developer's emulator** (work17): `emulator/CECRT950AppDev.exe` - a window with the newest Dock already running.
  **Run app…** picks your `build/<pkg>.cpk` and it is on the screen (installed only when the file changed); **Auto-run** keeps
  it, so after every `make` you just start the emulator (or press **Rerun**). `CECRT950AppDev.exe build/my.cpk`,
  `--entry n`, `--mcp` (the window + the MCP tools, plus `dev_run_app` / `dev_status`). See `emulator/CECRT950AppDev.md`.

`docktest.py` finds the emulator and firmware in this order: the environment (`DOCK_EMU`, `DOCK_FIRMWARE`), then
`dock.json` in the kit root (`{"emulator": "...Rt950Cli.exe", "firmware": "...BTF"}`), then `emulator/Rt950Cli.exe` and the
newest `firmware/*.BTF`.

## Data files in disk0

`{"disk0": {"file": "testdata/sats.tle", "name": "sats.tle", "type": 5}}` writes a file into the emulator's disk0 (the Dock's
TEMP file system) through the A5 session (`sdk/tools/disk0put.py`, also usable on the radio: `python -I disk0put.py COM55 file
name type`); the radio restarts. An existing name is kept. Make test data: `sdk/testgen/` - `gen_sat.py` (sats.tle, satinfo.db with a
TEST-SAT overhead in one minute), `gen_swlist.py`, `gen_cw.py` and `gen_dv.py` (WAV files for the emulator tool `audio_set_rx`). Types: 5 TLE, 11 CW messages, 2 data (satinfo.db, ...).

## GPS indoors: the Dock's Test GPS Mode (work35, work36)

The kit's emulator firmware (a released Dock may not) has **Setup > Location, Time & Alerts > Test GPS Mode** (OFF / ON, saved; work35 called it Power & System > Debug). ON: the Dock writes a GPS fix at the centre of
grid EM37 (37.5 N 93.0 W) into its GPS data right after each NMEA parse, so every app gets the same virtual position
(`gps->get` fix + lat / lon, `gps->where`, `gps->info` 3D, `gps->my_grid` when the Locator setting is empty, APRS, the
status bar). OFF: the real GPS again and the position from before Test GPS Mode is put back. Apps must not carry their own test
coordinates. The emulator can also move the GPS itself: the tool `set_gps {lat, lon}`. In a test: `{"setting": "Test GPS Mode", "value": "ON"}`.

## A test file

`test.json` next to the package: a JSON list of steps, paths relative to the file. Run
`python -I sdk/tools/docktest.py <folder>/test.json` (`--keep` prints the whole log). Exit code 0 = all passed.

```json
[ {"install": "build/hello.cpk"},
  {"run": "Hello", "entry": 0, "seconds": 2},
  {"expect_running": true},
  {"expect_log": "hello entry=0"},
  {"press": "UP", "times": 2},
  {"expect_log": "count=2"},
  {"screenshot": "build/shots/main.png"},
  {"press": "EXIT"}, {"wait": 0.5},
  {"expect_running": false} ]
```

Every step (from the top of `sdk/tools/docktest.py`):

| step | does |
|---|---|
| `{"install": "build/x.cpk"}` | install (same name = update, settings / data kept); `"keep": false` wipes them |
| `{"run": "Name", "entry": 1, "seconds": 2}` | start an entry; for skin / resident / input packages: activate |
| `{"activate": "Name"}` / `{"off": "skin"}` | switch a skin / resident / input package on / off (`skin`, `resident`, `input`) |
| `{"stop": true}` / `{"delete": "Name"}` | stop the running app / delete a package |
| `{"press": "UP", "times": 3, "gap": 0.3}` | keys: UP DOWN LEFT RIGHT MENU EXIT 0-9 STAR HASH SIDE_A SIDE_B PTT_A VM AB |
| `{"hold": "EXIT", "seconds": 2}` / `{"encoder": 3}` / `{"wait": 1.5}` | hold a key / turn the encoder (negative = CCW) / wait |
| `{"expect_log": "regex"}` / `{"expect_no_log": "regex"}` | the log since the previous expect_log has / has not this |
| `{"wait_log": "regex", "timeout": 20}` | wait until it appears |
| `{"expect_running": true}` | a package app is in the foreground (false: a Dock screen) |
| `{"expect_pkg": {"name": "X", "entries": 3}}` / `{"expect_not_installed": "X"}` | installed with these properties / not installed |
| `{"expect_spi": {"addr": "pkg:X+cfg", "hex": "4356"}}` | SPI bytes (`pkg:<name>+cfg`, `+data`, `+0`) |
| `{"expect_stack_free_min": 1024}` | the Dock's stack kept at least N bytes free |
| `{"screenshot": "shots/a.png"}` / `{"expect_pixel": {"x": 10, "y": 60, "rgb": "#FFFFFF"}}` | screen capture / pixel check (`"within": 1.5` looks again for up to 1.5 s: a blinking mark) |
| `{"tool": "<emulator MCP tool>", "args": {...}, "expect": "regex"}` | any emulator tool (RF / GPS injection ...) |
| `{"spi_write": {"addr": "0x0B6000", "file": "vmap.bin"}}` | a file into the SPI flash over the A5 data session (the radio restarts) |
| `{"std_fonts": false}` | anywhere in the list: start WITHOUT the Dock's standard fonts |

Before the first step the test writes the Dock's standard fonts (`sdk/fonts/stdfonts.bin`, SPI 0x038000, `font->open_std`)
over the A5 data session, as the Manager does when it connects a radio: the emulator's SPI flash starts blank. A "no CPU fault" check runs at the end of every test. Write `dk_log()` lines for the states you want to check: the log
is the main way a test sees inside your code.

`python -I sdk/tools/runtests.py` builds and tests every package under `samples/`.

## SSB in the emulator

The Si4732 needs a patch for SSB / CW (`bcast->power_up(SI_USB, ...)`). The Manager writes it into a radio; it is not part of this SDK (it belongs to
the chip's maker). To test SSB, copy `ssb_patch.cecpatch` from a Dock release zip into the kit's `firmware/` folder: tests and `emu_start` then write
it. Without it `bcast->ssb_ready()` is false - an app must handle that anyway.

## What only a radio can show

The emulator runs the real firmware on modelled chips. It finds wrong code, wrong screens and crashes. It does not show: sensitivity, noise and
real audio quality; the true power, spectrum and frequency of a transmission; timing close to the limit (flash wait states, SPI and LCD speed);
unaligned accesses (the real processor stops, the emulator does not: TROUBLESHOOTING.md); Bluetooth and the battery. So on a radio:

1. Install, start, use every key, leave with EXIT; start other apps after it.
2. Does the main screen receive as before? Is the sound right after the app?
3. Leave it running for 10 minutes, with a signal, with the squelch opening and closing.
4. Switch the radio off and on: settings and data are still there.
5. Transmitting apps: into a dummy load, low power first (TX_RULES.md).
