#!/usr/bin/env python3
"""selftest.py - talk to dock_mcp.py over stdio as an agent would: docs, API search, a new package, build, test, a live
emulator session with a screenshot. python -I MCP/selftest.py   (exit code 0 = all fine)"""
import json, os, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
p = subprocess.Popen([sys.executable, "-u", os.path.join(HERE, "dock_mcp.py")], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
n = 0
fails = 0


def rpc(method, params=None):
    global n
    n += 1
    p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": n, "method": method, "params": params or {}}) + "\n"); p.stdin.flush()
    return json.loads(p.stdout.readline())


def call(tool, expect=None, **a):
    global fails
    r = rpc("tools/call", {"name": tool, "arguments": a})["result"]
    text = "\n".join(c.get("text", "") for c in r["content"] if c["type"] == "text")
    imgs = [c for c in r["content"] if c["type"] == "image"]
    ok = not r.get("isError") and (expect is None or expect in text or (expect == "<image>" and imgs))
    fails += not ok
    print(f"[{'PASS' if ok else 'FAIL'}] {tool} {a if len(str(a)) < 80 else ''}" + ("" if ok else "\n" + text[-1500:]))
    return text


init = rpc("initialize", {"protocolVersion": "2024-11-05", "capabilities": {}, "clientInfo": {"name": "selftest", "version": "1"}})
print("server:", init["result"]["serverInfo"])
p.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n'); p.stdin.flush()
tools = rpc("tools/list")["result"]["tools"]
print(len(tools), "tools")
call("kit_info", "== READY")
call("docs_list", "SDK_GUIDE.md")
call("docs_read", "Kinds of component", name="SDK_GUIDE", section="Kinds")
call("api_search", "canvas_open", query="canvas_open")
call("api_header", "CEC_MOD_GFX", module="gfx")
call("samples_list", "samples/hello")
call("sample_read", "dock_main", path="samples/hello")
work = tempfile.mkdtemp(prefix="dockmcp_")
pkg = os.path.join(work, "mcptest")
call("new_package", "created", folder=pkg, name="MCP Test", kind="app")
call("build", "package:", folder=pkg)
call("package_info", "MCP Test", cpk=os.path.join(pkg, "build", "mcptest.cpk"))
call("test", "ALL PASSED", test_json=pkg)
call("emu_start", "emulator running")
call("emu_install", "installed", files=[os.path.join(pkg, "build", "mcptest.cpk")])
call("emu_list", "MCP Test")
call("emu_run", "MCP Test started", name="MCP Test", entry=0)
call("emu_keys", "count=2", keys="UP UP")
call("emu_screenshot", "<image>")
call("emu_keys", "pressed", keys="EXIT")
call("emu_log")
call("emu_stop", "stopped")
call("voice_prompts", "scan_begin")
call("voice_template", "translate every text", lang="th", folder=os.path.join(work, "voice"))
cvp = os.path.join(os.path.dirname(HERE), "languagepack", "ko.cvp")
if os.path.exists(cvp): call("voice_info", "Korean", cvp=cvp)
call("docs_read", "voice_build", name="VOICE_PACK")
p.stdin.close(); p.wait(timeout=20)

# install.py must embed THIS kit's absolute path (wherever it was unpacked)
inst = subprocess.run([sys.executable, "-I", os.path.join(HERE, "install.py"), "--project", work, "--client", "cursor", "--print"],
                      capture_output=True, text=True, encoding="utf-8")
kit_posix = os.path.dirname(HERE).replace("\\", "/")
out = (inst.stdout or "").replace("\\", "/")
ok = inst.returncode == 0 and "dock_mcp.py" in out and kit_posix in out
fails += not ok
print(f"[{'PASS' if ok else 'FAIL'}] install.py --print embeds this kit path")
if not ok:
    print(out[-800:], (inst.stderr or "")[-400:])

shutil.rmtree(work, ignore_errors=True)
print("== ALL PASSED" if not fails else f"== {fails} FAILED")
sys.exit(1 if fails else 0)
