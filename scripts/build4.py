"""Four-way isolated RELEASE build comparison for developer-controlled manual testing.

A = v0.2.71 (620acb6)   B = e211ee0 (recorder-thread accepted)
C = 2083ef0 (+blit)     D = 3950284 (consolidated candidate, +R1/R2)

Each build is staged IN-TREE (the graphics probe adds the clang64 DLL path only for a runtime
under the active out/), launched with identical clean flags, into an ISOLATED state dir copied
from a reference, with the SAME warm shader-cache seed. No FRAME_STATS, no frame-trace, no
validation/ETW/capture flags, no scripted input, no collectors. Identity + effective config are
verified before handing control. The candidate is restored when the sweep finishes.
"""
import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

REPO = Path("C:/Projects/a-port-of-the-order-1886-thats-actually-alive")
EV = Path("C:/Projects/order1886-perf-evidence/build4")
GAME = Path("C:/Users/jcipa/Downloads/Compressed/CUSA00785")
MASTER_STATE = Path("C:/Projects/order1886-perf-evidence/live-exact-20261205T173900Z/state")
CACHE = Path("C:/Projects/order1886-perf-evidence/live-exact-20261205T173900Z/probe/gpu")
PY = sys.executable
DETACH = 0x00000008 | 0x00000200

BUILDS = {
    "A": Path("C:/Projects/order1886-v71/out"),
    "B": Path("C:/Projects/order1886-b211/out"),
    "C": Path("C:/Projects/order1886-b2083/out"),
    "D": REPO / "out",
}
FILES = ("order1886-runtime.exe", "runtime-build.json",
         "order1886_fsr3.dll", "order1886_fsr4.dll")
CAND = REPO / "out" / "order1886-runtime.exe"
BAK = EV / "candidate-backup"


def sha(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for c in iter(lambda: f.read(1 << 20), b''):
            h.update(c)
    return h.hexdigest()


def backup():
    BAK.mkdir(parents=True, exist_ok=True)
    for n in FILES:
        if (REPO / "out" / n).is_file():
            shutil.copy2(REPO / "out" / n, BAK / n)


def stage(b):
    src = BUILDS[b]
    for n in FILES:
        s = src / n
        if s.is_file():
            shutil.copy2(s, REPO / "out" / n)


def restore():
    for n in FILES:
        if (BAK / n).is_file():
            shutil.copy2(BAK / n, REPO / "out" / n)


def launch(b):
    out = EV / b
    out.mkdir(parents=True, exist_ok=True)
    state = out / "state"
    if not state.is_dir():
        shutil.copytree(MASTER_STATE, state)  # isolated, never the reference in place
    (state / "session.lock").unlink(missing_ok=True)
    probe = out / "probe"
    if probe.exists():
        shutil.rmtree(probe)
    args = [PY, str(REPO / "tools" / "order1886_graphics_probe.py"),
            "--game-dir", str(GAME), "--state-dir", str(state),
            "--output-dir", str(probe), "--runtime", str(CAND),
            "--timeout", "1800", "--frame-rate", "60", "--render-width", "1920",
            "--presentation-filter", "fsr1", "--show-fps", "--no-frame-trace",
            "--setting", "vsync=1", "--setting", "in_game_menu=true",
            "--cache-seed", str(CACHE)]
    with open(out / "probe.log", "a", encoding="utf-8") as o:
        p = subprocess.Popen(args, cwd=str(REPO), stdout=o, stderr=subprocess.STDOUT,
                             creationflags=DETACH)
    (out / "pid-probe.txt").write_text(str(p.pid))
    return p.pid


def verify(b):
    rep = {"build": b, "ts": datetime.now(timezone.utc).isoformat()}
    exe_sha = sha(CAND)
    rep["staged_sha256"] = exe_sha
    rep["sidecar"] = json.loads((REPO / "out" / "runtime-build.json").read_text(encoding="utf-8"))
    rep["expected_rev"] = {"A": "620acb6", "B": "e211ee0", "C": "2083ef0", "D": "3950284"}[b]
    p = subprocess.run(["tasklist", "/FI", "IMAGENAME eq order1886-runtime.exe", "/FO", "CSV", "/NH"],
                       capture_output=True, text=True).stdout
    rep["running"] = "order1886-runtime.exe" in p
    ini = (EV / b / "state" / "runtime.ini")
    if ini.is_file():
        keys = ("render_resolution", "fps_limit", "presentation_filter", "frames_queued",
                "vsync", "show_fps", "in_game_menu")
        rep["effective"] = {l.split('=')[0]: l.split('=', 1)[1]
                            for l in ini.read_text(encoding='utf-8').splitlines()
                            if '=' in l and l.split('=')[0] in keys}
    nlog = EV / b / "probe" / "native.log"
    if nlog.is_file():
        t = nlog.read_text(encoding="utf-8", errors="replace")
        rep["validation"] = any(k in t for k in ("VK_LAYER", "Validation Layer", "debug_messenger"))
        rep["frame_stats_lines"] = t.count("Frame stats:")
        rep["gpu_line"] = next((l for l in t.splitlines() if l.startswith("GPU: using")), None)
        rep["vsync"] = next((l for l in t.splitlines() if "VSync" in l), None)
    rep["frame_trace_present"] = (EV / b / "probe" / "frame-trace.csv").exists()
    (EV / f"verify-{b}.json").write_text(json.dumps(rep, indent=1))
    print(json.dumps(rep, indent=1))
    return rep


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('action', choices=['backup', 'launch', 'verify', 'restore', 'close'])
    ap.add_argument('--build', choices=list(BUILDS))
    args = ap.parse_args()
    EV.mkdir(parents=True, exist_ok=True)
    if args.action == 'backup':
        backup()
        print('candidate backed up to', BAK)
    elif args.action == 'launch':
        stage(args.build)
        pid = launch(args.build)
        print(f'staged+launched build {args.build} (probe pid {pid}); '
              f'sidecar rev {json.loads((REPO/"out"/"runtime-build.json").read_text())["source_revision"][:7]}')
    elif args.action == 'verify':
        verify(args.build)
    elif args.action == 'close':
        subprocess.run(['taskkill', '/IM', 'order1886-runtime.exe', '/F'], capture_output=True)
        pf = EV / args.build / 'pid-probe.txt'
        if pf.is_file():
            subprocess.run(['taskkill', '/PID', pf.read_text().strip(), '/T', '/F'], capture_output=True)
        print('closed build', args.build)
    elif args.action == 'restore':
        restore()
        print('candidate restored', sha(CAND))


if __name__ == '__main__':
    main()
