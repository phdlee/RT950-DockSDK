"""
runtests.py - build every package under samples/ (and apps/, when the kit has one), then run every test*.json there with docktest.py.

    python -I sdk/tools/runtests.py            (exit code 0 = everything passed)
    python -I sdk/tools/runtests.py hello      (only folders whose name contains "hello")
    python -I sdk/tools/runtests.py -j 1       (one test at a time; default: half of the processors, at most 4)
"""
import argparse, glob, os, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
MAKE = ["cmd", "/c", "make"] if os.name == "nt" else ["make"]


def run(cmd, cwd=None): return subprocess.run(cmd, cwd=cwd, capture_output=True, text=True, encoding="utf-8", errors="replace")


def tests_of(d):
    """the tests of one folder, one after the other (they share build/): [(name, passed, text)]"""
    out = []
    for t in sorted(glob.glob(os.path.join(d, "test*.json"))):
        r = run([sys.executable, "-I", os.path.join(HERE, "docktest.py"), t])
        last = r.stdout.strip().splitlines()[-1] if r.stdout.strip() else ""
        text = last if r.returncode == 0 else "\n".join([last] + [l for l in r.stdout.splitlines() if "[FAIL]" in l] + [r.stderr[-500:]]).strip()
        out.append((os.path.relpath(t, ROOT), r.returncode == 0, text))
    return out


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("filter", nargs="?", default=""); ap.add_argument("-j", type=int, default=max(1, min(4, (os.cpu_count() or 2) // 2)))
    a = ap.parse_args()
    t0, fails, built = time.time(), [], []
    for mk in sorted(glob.glob(os.path.join(ROOT, "samples", "*", "Makefile")) + glob.glob(os.path.join(ROOT, "apps", "*", "Makefile"))):
        d = os.path.dirname(mk)
        if a.filter not in os.path.basename(d): continue
        r = run(MAKE, d)
        if r.returncode: fails.append(f"build {os.path.basename(d)}"); print(f"FAIL  build {os.path.basename(d)}\n{(r.stdout + r.stderr)[-1500:]}", flush=True)
        else: built.append(d)
    print(f"{len(built)} packages built  ({time.time() - t0:.0f} s)", flush=True)
    with ThreadPoolExecutor(max(1, a.j)) as ex:
        for res in ex.map(tests_of, built):
            for name, ok, text in res:
                print(f"{'PASS' if ok else 'FAIL'}  {name}  {text}", flush=True)
                if not ok: fails.append(name)
    print(f"== {'ALL PASSED' if not fails else str(len(fails)) + ' FAILED: ' + ', '.join(fails)}  ({time.time() - t0:.0f} s)")
    return 1 if fails else 0


if __name__ == "__main__": sys.exit(main())
