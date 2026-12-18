# CECRT950AppDev - the app developer's edition of the RT-950 emulator (work17)

For people who write Dock packages (`.cpk`): start it and the newest Dock is running, with **your app from the PC already on the
screen** - no firmware to choose, no upload, no key press.

## Use

| | |
|---|---|
| start | `CECRT950AppDev.exe` - the bundled Dock (`firmware\CECRT950ProBase.BTF`, the kit's DEVEMU build) boots at once |
| **▶ Run app…** | pick a `.cpk` on the PC: installed into the emulated radio (only when the file changed, else the installed one is used) and started |
| **⟳ Rerun** | the same app again (rebuilt? reinstalled; unchanged: just started) |
| **Auto-run** | remember the app: every start shows it - the Dock starts it while it boots; a rebuilt file is installed first |
| **entry** | the package entry (icon) to start, 0 = the first |
| command line | `CECRT950AppDev.exe X.cpk` or `--app X.cpk [--entry n] [--no-autorun] [--mcp]` |
| by hand | the App Store page: Install .cpk (+ run), Run, Stop, Delete, App log; drop `.cpk` files on the window |

The options are kept in `%APPDATA%\CECRT950AppDev\settings.json`, the emulated SPI flash in
`%APPDATA%\CECRT950AppDev\spiflash_work.bin` (separate from Rt950Emu / CECRT950Emul).

## For AI agents (MCP)

`CECRT950AppDev.exe --mcp [--app X.cpk]`: the window comes up and the MCP server (JSON-RPC on stdin / stdout) drives it - every
Rt950Cli tool (press_key, screenshot, app_install, app_run, app_log, set_rf_signal, audio_set_rx ...) plus:

| tool | |
|---|---|
| `dev_run_app` | file (default: the Auto-run app), entry, autorun (remember it), run_seconds: what Run app does |
| `dev_status` | Auto-run, the app file, the installed package and the SHA-256 of its last install, the firmware |

Closing stdin closes the window. `devtest.py` is the test: a fresh start with `--app`, Auto-run, a start without arguments
(straight into the app, keys reach it), a rebuilt file reinstalled.

## How it works

* **Emulator**: the same sources as `Rt950Emu`, built with `USEREMU` (the user edition's window) and `DEVEMU`
  (`Core\DevRunner.cs`, the Run app / Auto-run controls in `UI\MainForm.cs`, the `dev_*` MCP tools). The MCP server stays in.
  The other editions do not contain the DEVEMU code.
* **Dock**: `CECRT950ProBase\src\core\devemu.c`, compiled only with `DEVEMU=1` (Makefile; `build.bat` sets it for the kit's
  emulator firmware `build_emu` -> `CECDockerApp\firmware`). The release firmware (`build\`) has none of it (`devemu.o` is
  empty there). At boot the DEVEMU Dock reads a request at SPI 0x3FF000 (`CECDEVRN`, the package name, the entry) and starts
  that package - the emulator writes the request before the radio boots, or before an install restarts it.
* The `.cpk` goes into the emulated SPI flash the normal way (the Dock's installer over the emulated cable): the app runs
  exactly as on a radio (its data area, assets, settings).

Build: `build_all.bat` (after `CECRT950ProBase\build.bat`, which refreshes `CECDockerApp\firmware`).
