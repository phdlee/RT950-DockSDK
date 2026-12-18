# CEC Dock MCP server

One stdio MCP server (`dock_mcp.py`, Python 3.8+, no pip packages) so Cursor / OpenCode / Claude Code / VS Code agents
can write, build and test **Dock** packages (`.cpk`) for the RT-950 Pro.

The server finds the kit from its own location (the parent of `MCP/`). There is **no fixed install path** — put the kit
anywhere, then register it once.

Needs what the kit needs (see `docs/TESTING.md`): Windows x64, Arm GNU toolchain 14, GNU make, Python 3 with Pillow
(`pip install pillow`), the .NET 8 Desktop Runtime (emulator). Check: `python -I MCP/selftest.py`.

## Install (download → register → develop)

1. Download / clone the **whole CEC Dock app kit** (this folder is `MCP/` inside it — not a standalone zip).
2. From the kit root, register the MCP server into your project (or into the kit itself):

```bat
python -I MCP/install.py
python -I MCP/install.py --project D:\my-radio-apps
python -I MCP/install.py --client cursor --client opencode
python -I MCP/install.py --print
```

`install.py` writes absolute paths to **this** kit’s `dock_mcp.py` into:

| client | file |
|---|---|
| Cursor | `.cursor/mcp.json` (+ optional `.cursor/rules/cec-dock.mdc`) |
| OpenCode | `opencode.json` |
| Claude Code | `.mcp.json` |
| VS Code Copilot | `.vscode/mcp.json` |

It also sets `DOCK_KIT` (kit root) and `DOCK_WORKSPACE` (where relative paths like `samples/myapp` resolve).  
`--global` also writes `~/.cursor/mcp.json` for all Cursor projects.

3. Restart the agent / reload MCP. Ask: *use cec-dock `docs_read SDK_GUIDE`*.  
   Rust Dock apps: `docs_read RUST` (`MCP/RUST.md`) — same slot/crt0/`mkcpk` as C.

### Open the kit as the workspace (no install.py)

Copy `MCP/config/cursor-workspace.json` to `.cursor/mcp.json` in the kit root (or run `install.py` once — it refreshes
`MCP/config/`). That form uses `${workspaceFolder}/MCP/dock_mcp.py`.

## Manual snippets

If you prefer to edit configs by hand, replace the server path with your kit (forward slashes are fine on Windows):

**Cursor** — `.cursor/mcp.json`:

```json
{
  "mcpServers": {
    "cec-dock": {
      "command": "python",
      "args": ["-u", "D:/path/to/CECDockerApp/MCP/dock_mcp.py"],
      "env": {
        "DOCK_WORKSPACE": "${workspaceFolder}",
        "DOCK_KIT": "D:/path/to/CECDockerApp"
      }
    }
  }
}
```

**opencode** — `opencode.json`:

```json
{
  "$schema": "https://opencode.ai/config.json",
  "mcp": {
    "cec-dock": {
      "type": "local",
      "command": ["python", "-u", "D:/path/to/CECDockerApp/MCP/dock_mcp.py"],
      "enabled": true,
      "environment": {
        "DOCK_WORKSPACE": "${workspaceFolder}",
        "DOCK_KIT": "D:/path/to/CECDockerApp"
      }
    }
  }
}
```

**Claude Code**: `claude mcp add cec-dock -- python -u D:/path/to/CECDockerApp/MCP/dock_mcp.py`  
or project `.mcp.json` as in `MCP/config/claude-mcp.json`.

**VS Code**: `.vscode/mcp.json` as in `MCP/config/vscode-mcp.json`.

Environment variables:

| name | meaning |
|---|---|
| `DOCK_KIT` | kit root (sdk/, docs/, firmware/). Default: parent of `MCP/` |
| `DOCK_WORKSPACE` | base for relative tool paths. Default: process cwd |
| `DOCK_EMU` / `DOCK_FIRMWARE` | override emulator / `.BTF` (see `docs/TESTING.md`) |

## Tools

| tool | what |
|---|---|
| `kit_info` | kit path, firmware, emulator — call if anything looks missing |
| `docs_list`, `docs_read(name, section?)` | the kit's documents (SDK_GUIDE first) |
| `api_search(query)`, `api_header(module)` | find a function / type / constant in the headers; one module's whole header |
| `samples_list`, `sample_read(path, file?)` | the samples and apps, their sources |
| `new_package(folder, name, kind)` | a new package from a template (app, skin, resident, input, popup) that builds and passes its test |
| `build(folder, clean?)` | make: compiler messages, sizes, the .cpk |
| `package_info(cpk)` | what is inside a package |
| `test(test_json)`, `test_all` | the automated emulator tests (`docs/TESTING.md`) |
| `emu_start(firmware?)`, `emu_stop` | a live emulator with the Dock firmware |
| `emu_install(files)`, `emu_list`, `emu_delete(name)` | packages in it (several files: one restart) |
| `emu_run(name, entry)`, `emu_stop_app`, `emu_off(kind)` | start an entry / activate a skin, resident, keyboard; stop |
| `emu_keys(keys, gap?, hold?)`, `emu_encoder(steps)`, `emu_wait(seconds)` | drive it: `"UP UP MENU 1 #"` |
| `emu_screenshot(path?)` | the 240 x 320 screen as an image |
| `emu_log` | new `dk_log()` lines and the Dock's `[dock]` lines |
| `emu_tool(name, args)` | any emulator tool: RF signals (`set_rf_signal`), GPS (`set_gps`), broadcast stations, APRS, audio |

## How an agent should work

1. `docs_read SDK_GUIDE`, then `samples_list` and `sample_read` of the closest sample.
2. `new_package` into the project, edit `main.c` (`api_search` for exact signatures; never guess a member).
3. `build` until it is clean; `test` (extend `test.json` with checks of what you built); `emu_*` to look at it.
4. Rules: no malloc / newlib, never block in a callback, keep locals small, `dk_log()` the states a test must see.
   Do not change the SDK, the firmware or the emulator to make a package work: fix the package (`docs/TROUBLESHOOTING.md`).

Give your agent `MCP/AGENTS.md` as its project rules (`install.py` copies it). Cursor also gets
`.cursor/rules/cec-dock.mdc`.
