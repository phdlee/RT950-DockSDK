# CEC Dock SDK

Everything needed to write, build, test and install apps (`.cpk` packages) for the **RT-950 Pro** radio running the **CEC Dock** firmware. No radio
and no firmware source are needed: the kit has an emulator that runs the real firmware.

**Get it**: https://github.com/phdlee/RT950-DockSDK - **Code > Download ZIP**, or `git clone https://github.com/phdlee/RT950-DockSDK.git`. The radio needs the
Dock firmware 1.8 or newer. Finished apps: https://phdlee.github.io/RT950-AppStore/

## With an AI assistant

Unpack the kit into a folder **without spaces** (for example `C:/CECDockSDK`), open that folder in Claude Code, Cursor, VS Code (Copilot) or OpenCode,
allow the MCP server `cec-dock` when the editor asks, and say what you want:

> Read AGENTS.md. Make an app that shows the GPS position and my locator, and test it.

The assistant reads the documents, checks the tools of this PC, writes the app, builds it and tries it in the emulator.

## By hand

1. Install the tools (`docs/TESTING.md`, "Tools") and check them:

```
python -I sdk/tools/checkenv.py
```

2. Make, build and test a first app:

```
python -I sdk/tools/newpkg.py myapps/hello2 "Hello Two"
cd myapps/hello2
make
python -I ../../sdk/tools/docktest.py test.json
```

3. Read `docs/SDK_GUIDE.md`, then the sample closest to your idea.

See it on the screen: `emulator/CECRT950AppDev.exe` (a window with the radio), **Run app...** and pick `build/hellotwo.cpk`.
On a radio: the CEC RT-950 Manager, page Apps, or `python -I sdk/tools/cpkinstall.py install COM5 build/hellotwo.cpk`.

## What is in the kit

| folder | what |
|---|---|
| `AGENTS.md` | the start page and the rules for AI assistants |
| `docs/` | the documents, below |
| `sdk/` | headers (`include/`), start-up code (`lib/`), linker scripts (`link/`), build rules (`dock.mk`), tools (`tools/`), helper libraries (`libs/`), test signal generators (`testgen/`), `compat/` for old CEC App Store apps |
| `samples/` | small packages, one subject each (list: `samples/README.md`) |
| `emulator/`, `firmware/` | the RT-950 emulator (command line and window) and the Dock firmware it runs |
| `MCP/` | the MCP server for AI assistants; `MCP/README.md`, `MCP/install.py` for projects in other folders |

| document | for |
|---|---|
| `SDK_GUIDE.md` | **read first**: the model, drawing, modules, package.json, rules |
| `API_REFERENCE.md` | every function (generated from the headers) |
| `COOKBOOK.md` | short working pieces of code |
| `KEYS.md` | the key layout every app follows, drawing without flicker |
| `TESTING.md`, `TROUBLESHOOTING.md` | setup, test steps, what only a radio can show; symptoms and fixes |
| `VERSIONS.md` | which Dock has which function |
| `PUBLISHING.md`, `TX_RULES.md`, `APP_MANUAL.md` | giving the app away, transmitting, the app's manual |
| `SCREENS.md`, `EVENTS.md`, `POPUP.md`, `KEYBOARD.md` | skins and Dock screens, the event bus, pop-ups, keyboards |
| `DATA_FILES.md`, `MAP_FORMAT.md`, `SSTV.md`, `VOICE_PACK.md` | files in the radio, maps, SSTV, voice packs |
| `PC_AUDIO.md`, `REMOTE.md` | the protocols between PC and radio |
| `PACKAGE_FORMAT.md`, `COMPAT.md`, `RUST.md` | the package format, old apps, apps in Rust |

Check the whole kit on your PC: `python -I MCP/selftest.py` and `python -I sdk/tools/runtests.py` (some minutes).

## Licences

Copyright (C) 2026 KD8CEC. The source files of this SDK (`sdk/`, `samples/`, `MCP/`, `docs/`) are free software under the **GNU General Public License,
version 3** (`LICENSE`), without any warranty. An app is built together with the SDK's start-up code (`sdk/lib`): when you give the app away, the GPL
applies to it too, so give its source as well.

Not covered by this licence: the fonts keep their own (OFL, in `sdk/fonts` and the samples). The programs in `emulator/`, the Dock firmware in
`firmware/` and `emulator/firmware/` and the voice pack in `languagepack/` are included as binaries, to develop and test apps with; their source is not part of this SDK.

The emulator's flash images are generated stand-ins, not a copy of a radio.
