# Troubleshooting

## Emulator fidelity (agents)

The emulator models CPU / LCD / peripherals only — no app-specific render paths, soft painting, or fake display.
If a Dock-shipped app looks correct but yours does not, fix **your package** (icons, assets, code). Do not change
the emulator, firmware, or SDK to hide an app defect. Do not make edits the user did not ask for.

| symptom | cause / fix |
|---|---|
| anything does not build or start on a new PC | `python -I sdk/tools/checkenv.py` says what is missing and how to get it |
| `arm-none-eabi-gcc: not found` | set `TOOLCHAIN` (TESTING.md) |
| `Makefile:5: C:/My: No such file or directory` | the kit is in a folder with a space: move it (C:/CECDockSDK) |
| `needs a newer Dock` in the log / on the screen | the radio (or `firmware/`) is older than the package's `dock_api`: update the firmware with the Manager; PUBLISHING.md |
| `bcast->ssb_ready()` is false, SSB stays AM | no SSB patch in the (emulated) radio: TESTING.md "SSB in the emulator" |
| `No rule to make target '../../lib/crt0.c'` | stale dependency files after moving a folder: `make clean`, then `make` |
| `make` fails on `if not exist` / paths in Git bash | run make from cmd or PowerShell |
| undefined `sinf`, `snprintf`, `memchr` ... | no newlib: use `mathf->sinf`, `dk_sprintf`; for `sdk/libs` code add `sdk/libs/dockc.c`; write small helpers yourself |
| undefined `malloc` | no heap: static buffers (an app has 30 KB of RAM, a skin 3 KB, a resident 2 KB, a keyboard 1 KB) |
| works in the emulator, the radio resets (HardFault, CFSR `0x01000000` UNALIGNED) | a byte buffer used as a struct with `uint32_t` fields: the compiler copies it with LDM/STM / LDRD, which the real Cortex-M4 refuses on an address that is not 4-aligned (the emulator does not trap it). Declare such buffers `__attribute__((aligned(8)))` or use a struct / `uint32_t` array; copy packed data with `memcpy`. The Dock firmware had this bug (SPI sector buffer, 2026-11-27): its boot report on the cable / log says `DIAG HARDFAULT stage=.. pc=..` |
| link error: section overflow | code bigger than the slot (app 108 KB, skin 48 KB, resident 20 KB, input 12 KB) or RAM bigger than the window: smaller tables, assets in `assets.json`, `const` data |
| the canvas draws only 16 rows | apps: add `<comp>_RAM_TOP := 1` to the Makefile (76 rows, 1 KB static RAM) |
| a module pointer is NULL | `dk_modules()` was not called, or the Dock lacks that module / version |
| a guarded call returns an error | the permission is missing in `package.json` `perms` |
| the app quits / the test reports a CPU fault | stack overflow (big locals, recursion), NULL pointer, unaligned access to packed data; read the log, keep locals < 1 KB |
| the screen flickers | draw into a canvas (`canvas_open` ... `canvas_flush`) and redraw only what changed |
| the UI stops responding | a callback blocks: never wait in `key` / `tick`, poll with `dk->millis()` |
| `expect_log` fails | the text is a regex (escape `. ( ) [ ] +`); it searches only the log since the previous `expect_log` |
| a skin / resident test toggles it off | a package with autostart is already active after install: use `wait` instead of `activate` |
| install refused: "Dock package (.cpk)" / ".cap" | the emulator runs a firmware of the other kind: `.cpk` needs the Dock firmware (`firmware/`) |
| `multiple definition` of your own functions, or one source silently replaced | two sources with the same file name (e.g. two `main.c`) in ONE component: objects are named by the file name; rename one |
| more than 7 components | a package has at most 7: put two apps in one component and pick by the entry id (`dock_main(entry)`) |
| settings missing in System Settings | `"system": false` in the setting, or the package was installed with an older `package.json`: reinstall |
