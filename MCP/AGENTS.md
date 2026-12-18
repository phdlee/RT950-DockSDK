# Rules for AI agents writing CEC Dock packages

You write C packages (.cpk) for the RT-950 Pro radio running the Dock firmware. This kit is all you need: the firmware's source is not
part of it, and what the headers and documents do not say is not part of the API.

## Start here

1. **Tools**: run `python -I sdk/tools/checkenv.py` (MCP: `kit_info`). It says what is missing on this PC and how to get it. Installing
   programs is the user's decision: show the commands and ask.
2. **MCP server `cec-dock`**: when this folder is open in Claude Code, Cursor, VS Code or OpenCode the server is configured already (the editor
   may ask the user to allow it). For a project in another folder: `python -I MCP/install.py --project <folder>`, then restart the agent.
   No MCP? Everything works from the command line: the table below.
3. **Read** `docs/SDK_GUIDE.md`, `docs/KEYS.md`, then the sample closest to the task. Later: `docs/COOKBOOK.md`, `docs/API_REFERENCE.md`,
   `docs/TESTING.md`; before transmitting `docs/TX_RULES.md`; before giving the app away `docs/PUBLISHING.md`.
4. **Make** the package with the template, build it, run its test - it passes before you change anything. Then write the app in small steps.
5. **Done** means: `make` without warnings of your code, `test.json` checks what the user asked for and passes, you looked at the screenshots of every
   screen, `package.json` and `manual.json` describe the real app. Say plainly what was tested only in the emulator.

| MCP tool | command line (in the kit folder) |
|---|---|
| `new_package` | `python -I sdk/tools/newpkg.py <folder> "My App" --kind app` (app, skin, resident, input, popup) |
| `build` | `make` in the package folder |
| `test` | `python -I sdk/tools/docktest.py <folder>/test.json` |
| `docs_read`, `api_search` | read `docs/*.md`; search `sdk/include` |
| `emu_*` (a live radio) | only with MCP; from the command line put `press` / `screenshot` steps into test.json |

## Rules

For **Rust** `.cpk` apps (staticlib + same crt0/`app.ld`), read `docs_read RUST` (`MCP/RUST.md`) — do not invent a separate load path.

- Start with `docs_read SDK_GUIDE`; copy the closest sample (`samples_list`, `sample_read`); create packages with `new_package`.
- Keys and screens: follow `docs_read KEYS` (EXIT back, MENU OK, * page, # option, A/B band / mode, V/M start / stop, no
  shortcuts on the arrows; draw without flicker).
- Tool screens (work19): an app may take over the Dock's spectrum / counter / weather / APRS / tone-find screen with an
  entry `"screen": "spectrum" | "search" | "noaa" | "aprs" | "scanqt"` (`docs_read SCREENS`); the OEM screens are not built in.
- Fonts (work31): use the Dock's standard fonts `font->open_std(&f, CEC_FONT_S11 .. CEC_FONT_M26)` (Barlow Semi Condensed
  11/14/20, JetBrains Mono 11/16/26). Do not embed fonts in assets.json (each copy is ~25 KB); another font only for a size or
  glyph the set lacks, with just the characters drawn. The emulator gets them like a radio that met the
  Manager: `test` and `emu_start` write them first (no step needed; `{"std_fonts": false}` / `std_fonts=false` to test without).
- Use only the API in the headers: `api_search` / `api_header` for the exact member and its units. Never invent a function.
- No malloc, no newlib (`dk_sprintf`, `mathf->sinf`; plain-C helper libraries need `sdk/libs/dockc.c`). Callbacks return fast
  (< 50 ms), never block or busy-wait, keep locals small (the stack is about 4 KB), no big arrays on the stack.
- Write the flash rarely (`dk->data_write`, `dk->cfg_set` erase a 4 KB sector each time).
- Ask for permissions in package.json `perms` (tx, radio, chwrite, gps, uart, bcast, audio, xram). Never transmit unless the
  user pressed a key for it (`docs/TX_RULES.md`).
- `dk_log()` every state a test should check; build with `build`, prove it with `test` (extend test.json) and look at
  `emu_screenshot`.
- Without `dock_api` in package.json the app needs the Dock version of this SDK; lower it only with checks (`docs/PUBLISHING.md`).
- The documents leave a question open? Say so to the user; do not guess an API or a behaviour.
- If something works for the kit's samples but not for your package, the package is wrong: do not edit the SDK, the
  firmware or the emulator to hide it. The emulator models the hardware only.

See `MCP/README.md` for install (Cursor / OpenCode / Claude Code / VS Code).
