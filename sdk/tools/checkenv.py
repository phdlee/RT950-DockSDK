"""
checkenv.py - is this PC ready to build and test Dock packages? Checks the kit folder, Python + Pillow, GNU make, the Arm compiler,
the .NET 8 Desktop Runtime (emulator), the emulator and the Dock firmware, and says how to fix what is missing.

    python -I sdk/tools/checkenv.py            (exit code 0 = ready; nothing is installed or changed)
"""
import glob, os, re, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SDK = os.path.dirname(HERE)
ROOT = os.path.dirname(SDK)


def first_line(cmd):
    try: r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace", timeout=30)
    except (OSError, subprocess.SubprocessError): return None
    return (r.stdout.strip().splitlines() or [""])[0] if r.returncode == 0 else None


def toolchain():
    """the folder dock.mk would use (the same order), "" = the PATH, None = not found"""
    exe = "arm-none-eabi-gcc" + (".exe" if os.name == "nt" else "")
    cands = [os.environ.get("TOOLCHAIN", "").strip()]
    f = os.path.join(SDK, "toolchain.mk")
    if os.path.exists(f):
        m = re.search(r"^\s*TOOLCHAIN\s*[:?]?=\s*(.+?)\s*$", open(f, encoding="utf-8").read(), re.M)
        if m: cands.insert(0, m.group(1))
    cands += ["D:/tools/arm-gnu-toolchain-14.2.rel1/bin", "C:/tools/arm-gnu-toolchain-14.2.rel1/bin"]
    for c in cands:
        if c and os.path.exists(os.path.join(c, exe)): return c
    return "" if shutil.which("arm-none-eabi-gcc") else None


def desktop_runtimes():
    roots = [os.environ.get("DOTNET_ROOT"), os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "dotnet")]
    exe = shutil.which("dotnet")
    if exe: roots.append(os.path.dirname(os.path.realpath(exe)))
    return sorted({os.path.basename(p) for r in roots if r for p in glob.glob(os.path.join(r, "shared", "Microsoft.WindowsDesktop.App", "8.*"))})


def checks():
    """[(ok, what, detail or how to fix it)]"""
    out = []
    kit = ROOT.replace("\\", "/")
    out.append((" " not in kit, "kit folder without spaces", kit if " " not in kit else
                f"{kit} - GNU make cannot read paths with spaces: move the kit, e.g. to C:/CECDockSDK"))
    out.append((sys.version_info >= (3, 8), "Python 3.8+", sys.version.split()[0]))
    try:
        import PIL
        out.append((True, "Pillow", PIL.__version__))
    except ImportError: out.append((False, "Pillow", "python -m pip install pillow"))
    py = shutil.which("python")
    out.append((bool(py), "python on the PATH (the Makefiles call it)", py or "install Python with \"Add python.exe to PATH\""))
    mk = shutil.which("make")
    ver = first_line(["make", "--version"]) if mk else None
    out.append((bool(ver and "GNU Make" in ver), "GNU make", ver or "winget install ezwinports.make   (then open a new terminal)"))
    tc = toolchain()
    gcc = None if tc is None else first_line([os.path.join(tc, "arm-none-eabi-gcc") if tc else "arm-none-eabi-gcc", "-dumpfullversion"])
    if not gcc: out.append((False, "Arm GNU toolchain 14", "winget install Arm.GnuArmEmbeddedToolchain, then write its bin folder into sdk/toolchain.mk: "
                            "TOOLCHAIN := C:/path/without/spaces/bin   (or put it on the PATH and open a new terminal)"))
    elif tc and " " in tc: out.append((False, "Arm GNU toolchain 14", f"{tc} has a space: put this folder on the PATH instead of setting TOOLCHAIN"))
    else: out.append((int(gcc.split(".")[0]) >= 14, "Arm GNU toolchain 14", f"{gcc}  {tc or '(PATH)'}"))
    if os.name == "nt":
        rt = desktop_runtimes()
        out.append((bool(rt), ".NET 8 Desktop Runtime x64", rt[-1] if rt else "winget install Microsoft.DotNet.DesktopRuntime.8"))
    emu = os.path.join(ROOT, "emulator", "Rt950Cli.exe")
    out.append((os.path.exists(emu), "emulator", emu.replace("\\", "/")))
    fw = glob.glob(os.path.join(ROOT, "firmware", "*.BTF"))
    out.append((bool(fw), "Dock firmware for the emulator", fw[0].replace("\\", "/") if fw else "put CECRT950ProBase.BTF into firmware/"))
    return out


def report():
    c = checks(); bad = sum(not ok for ok, _, _ in c)
    lines = [f"[{' ok ' if ok else 'MISS'}] {what}: {detail}" for ok, what, detail in c]
    return "\n".join(lines + ["== READY" if not bad else f"== {bad} to fix (docs/TESTING.md, \"Tools\")"]), bad


if __name__ == "__main__":
    text, n = report(); print(text)
    sys.exit(1 if n else 0)
