#!/usr/bin/env python3
"""
install.py - register the CEC Dock MCP server in Cursor / OpenCode / Claude Code / VS Code.

The server lives inside this kit. Paths are taken from THIS copy of the kit (no fixed C:/CECDockerApp).

    python -I MCP/install.py                       write into the current directory (all known clients)
    python -I MCP/install.py --project ~/my-app    write into that project
    python -I MCP/install.py --client cursor       only Cursor (.cursor/mcp.json)
    python -I MCP/install.py --print               print snippets only (no files written)
    python -I MCP/install.py --global              also write Cursor user config (~/.cursor/mcp.json)

After install, restart the agent / reload MCP, then ask it to call docs_read SDK_GUIDE.
"""
from __future__ import print_function
import argparse, json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.path.dirname(HERE)
SERVER = os.path.join(HERE, "dock_mcp.py")
AGENTS = os.path.join(HERE, "AGENTS.md")


def posix(p):
    """JSON-friendly absolute path (forward slashes; works on Windows too)."""
    return os.path.abspath(p).replace("\\", "/")


def ok_kit():
    need = [
        SERVER,
        os.path.join(KIT, "sdk", "include", "cec_dock.h"),
        os.path.join(KIT, "sdk", "tools", "docktest.py"),
        os.path.join(KIT, "docs", "SDK_GUIDE.md"),
    ]
    miss = [p for p in need if not os.path.exists(p)]
    if miss:
        sys.exit("this does not look like a CEC Dock kit (missing:\n  " + "\n  ".join(miss) + ")")


def merge_json(path, updater):
    """Load JSON object at path (or {}), apply updater(data), write back with indent 2."""
    data = {}
    if os.path.exists(path):
        try:
            data = json.load(open(path, encoding="utf-8"))
            if not isinstance(data, dict):
                data = {}
        except Exception:
            data = {}
    updater(data)
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2, ensure_ascii=False)
        f.write("\n")


def cursor_entry(server, workspace):
    return {
        "command": "python",
        "args": ["-u", server],
        "env": {"DOCK_WORKSPACE": workspace, "DOCK_KIT": posix(KIT)},
    }


def write_cursor(project, server, workspace, dry):
    path = os.path.join(project, ".cursor", "mcp.json")

    def up(d):
        d.setdefault("mcpServers", {})["cec-dock"] = cursor_entry(server, workspace)

    if dry:
        return path, {"mcpServers": {"cec-dock": cursor_entry(server, workspace)}}
    merge_json(path, up)
    return path, None


def write_cursor_user(server, workspace, dry):
    home = os.path.expanduser("~")
    path = os.path.join(home, ".cursor", "mcp.json")

    def up(d):
        d.setdefault("mcpServers", {})["cec-dock"] = cursor_entry(server, workspace)

    if dry:
        return path, {"mcpServers": {"cec-dock": cursor_entry(server, workspace)}}
    merge_json(path, up)
    return path, None


def write_vscode(project, server, workspace, dry):
    path = os.path.join(project, ".vscode", "mcp.json")
    entry = {
        "type": "stdio",
        "command": "python",
        "args": ["-u", server],
        "env": {"DOCK_WORKSPACE": workspace, "DOCK_KIT": posix(KIT)},
    }

    def up(d):
        d.setdefault("servers", {})["cec-dock"] = entry

    if dry:
        return path, {"servers": {"cec-dock": entry}}
    merge_json(path, up)
    return path, None


def write_claude(project, server, workspace, dry):
    path = os.path.join(project, ".mcp.json")
    entry = {
        "command": "python",
        "args": ["-u", server],
        "env": {"DOCK_WORKSPACE": workspace, "DOCK_KIT": posix(KIT)},
    }

    def up(d):
        d.setdefault("mcpServers", {})["cec-dock"] = entry

    if dry:
        return path, {"mcpServers": {"cec-dock": entry}}
    merge_json(path, up)
    return path, None


def write_opencode(project, server, workspace, dry):
    path = os.path.join(project, "opencode.json")
    entry = {
        "type": "local",
        "command": ["python", "-u", server],
        "enabled": True,
        "environment": {"DOCK_WORKSPACE": workspace, "DOCK_KIT": posix(KIT)},
    }

    def up(d):
        if "$schema" not in d:
            d["$schema"] = "https://opencode.ai/config.json"
        d.setdefault("mcp", {})["cec-dock"] = entry

    if dry:
        return path, {"$schema": "https://opencode.ai/config.json", "mcp": {"cec-dock": entry}}
    merge_json(path, up)
    return path, None


def write_agents(project, dry):
    """Drop AGENTS.md into the project if missing (Cursor / OpenCode / Claude pick it up)."""
    dst = os.path.join(project, "AGENTS.md")
    if os.path.exists(dst):
        return dst, "exists (left unchanged)"
    if dry:
        return dst, "would copy MCP/AGENTS.md"
    with open(AGENTS, encoding="utf-8") as f:
        body = f.read()
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write(body)
    return dst, "copied"


def write_cursor_rule(project, dry):
    dst = os.path.join(project, ".cursor", "rules", "cec-dock.mdc")
    body = open(AGENTS, encoding="utf-8").read()
    front = (
        "---\n"
        "description: Rules for writing CEC Dock packages (.cpk) with the cec-dock MCP server\n"
        "alwaysApply: true\n"
        "---\n\n"
    )
    if dry:
        return dst, "would write"
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write(front + body)
    return dst, "written"


CLIENTS = {
    "cursor": write_cursor,
    "vscode": write_vscode,
    "claude": write_claude,
    "opencode": write_opencode,
}


def main():
    ap = argparse.ArgumentParser(description="Register the CEC Dock MCP server for AI agents")
    ap.add_argument("--project", default=".", help="project directory to write configs into (default: cwd)")
    ap.add_argument("--client", action="append", choices=sorted(CLIENTS) + ["all"],
                    help="client to configure (repeatable; default: all)")
    ap.add_argument("--global", dest="do_global", action="store_true",
                    help="also write ~/.cursor/mcp.json (Cursor user-wide)")
    ap.add_argument("--print", dest="do_print", action="store_true", help="print snippets only, do not write")
    ap.add_argument("--no-agents", action="store_true", help="do not copy AGENTS.md / Cursor rule")
    ap.add_argument("--workspace", default=None,
                    help="DOCK_WORKSPACE value (default: --project absolute path)")
    args = ap.parse_args()
    ok_kit()

    project = os.path.abspath(args.project)
    server = posix(SERVER)
    workspace = posix(args.workspace or project)
    clients = args.client or ["all"]
    if "all" in clients:
        clients = list(CLIENTS)

    print("CEC Dock kit:  " + posix(KIT))
    print("MCP server:    " + server)
    print("Project:       " + posix(project))
    print("DOCK_WORKSPACE:" + workspace)
    print("")

    written = []
    for c in clients:
        path, preview = CLIENTS[c](project, server, workspace, args.do_print)
        if args.do_print:
            print("=== %s -> %s ===" % (c, posix(path)))
            print(json.dumps(preview, indent=2, ensure_ascii=False))
            print("")
        else:
            written.append("%s: %s" % (c, posix(path)))
            print("[ok] %s" % written[-1])

    if args.do_global:
        path, preview = write_cursor_user(server, workspace, args.do_print)
        if args.do_print:
            print("=== cursor-user -> %s ===" % posix(path))
            print(json.dumps(preview, indent=2, ensure_ascii=False))
        else:
            print("[ok] cursor-user: %s" % posix(path))

    if not args.no_agents and not args.do_print:
        p, note = write_agents(project, False)
        print("[ok] AGENTS.md: %s (%s)" % (posix(p), note))
        if "cursor" in clients or args.do_global:
            p, note = write_cursor_rule(project, False)
            print("[ok] Cursor rule: %s (%s)" % (posix(p), note))

    print("")
    print("Next:")
    print("  1. Restart Cursor / OpenCode / Claude Code (or reload MCP servers).")
    print("  2. Ask the agent: use cec-dock docs_read SDK_GUIDE")
    print("  3. Optional check:  python -I MCP/selftest.py")
    print("Portable templates (kit = workspace): MCP/config/")
    if args.do_print:
        print("(nothing written; re-run without --print to install)")


if __name__ == "__main__":
    main()
