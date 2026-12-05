"""Controlled A/B/C benchmark: v0.2.71 (A) vs 2083ef0 (B) vs candidate 3950284 (C).

Round-robin (machine noise), 150 s cooldowns (exit-3 family), same continue route / save
snapshot / warm cache seed / 1080p / native 60 FPS, FG off. Each variant's exe is copied with
its own runtime-build.json sidecar into the evidence tree (a runtime outside the active out/
must carry its identity per the build rules). Metrics + checkpoint-cluster separated.
"""
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

EV = Path("C:/Projects/order1886-perf-evidence/final-abc")
STATE = Path("C:/Projects/order1886-perf-evidence/state-head")
SEED = Path("C:/Projects/order1886-perf-evidence/head60-guard1-warm/probe/gpu")
SNAP = Path("C:/Projects/order1886-perf-evidence/save-snapshot")
PY = sys.executable
REPO = Path("C:/Projects/a-port-of-the-order-1886-thats-actually-alive")

VARIANTS = {
    "A_v0271": Path("C:/Projects/order1886-v71/out"),
    "B_2083ef0": Path("C:/Projects/order1886-b2083/out"),
    "C_candidate": REPO / "out",
}
CAND_EXE = REPO / "out" / "order1886-runtime.exe"
CAND_JSON = REPO / "out" / "runtime-build.json"
BAK = EV / "candidate-backup"


def checkpoint(outdir, label):
    ft = outdir / label / "probe/frame-trace.csv"
    if not ft.is_file():
        return None
    guest = [int(r.split(",")[1]) for r in open(ft, encoding="utf-8")
             if r.startswith("guest_flip")]
    if len(guest) < 2:
        return None
    t0 = guest[0]
    gaps = [(guest[i] - guest[i - 1]) / 1e6 for i in range(1, len(guest))]
    over = [g for i, g in enumerate(gaps) if (guest[i] - t0) / 1e9 < 90 and g > 150]
    return {"early_stalls_over_150ms": len(over),
            "early_worst_ms": round(max(over), 1) if over else 0.0,
            "early_sum_over_150ms": round(sum(over), 1)}


def run(name, rnd, timeout=150):
    label = f"abc-{name}-r{rnd}"
    cmd = [PY, str(REPO / "scripts/bench_ch1.py"), "--label", label, "--runtime", str(CAND_EXE),
           "--state-dir", str(STATE), "--out", str(EV / label), "--cache-seed", str(SEED),
           "--save-snapshot", str(SNAP), "--route", "continue", "--frame-rate", "60",
           "--render-width", "1920", "--timeout", str(timeout),
           "--env", "ORDER1886_FRAME_STATS="]  # clean measurement: instrumentation off
    subprocess.run(cmd, cwd=str(REPO), check=False)
    mf = EV / label / "metrics.json"
    m = json.loads(mf.read_text()) if mf.is_file() else {"label": label}
    m["variant"] = name
    m["round"] = rnd
    m["checkpoint"] = checkpoint(EV, label)
    return m


def backup_candidate():
    BAK.mkdir(parents=True, exist_ok=True)
    for n in ("order1886-runtime.exe", "runtime-build.json",
              "order1886_fsr3.dll", "order1886_fsr4.dll"):
        shutil.copy2(REPO / "out" / n, BAK / n)


def stage_variant(name):
    # In-tree placement => the probe adds the clang64 DLL path (order1886.py line 511).
    files = ("order1886-runtime.exe", "runtime-build.json",
             "order1886_fsr3.dll", "order1886_fsr4.dll")
    if name == "C_candidate":
        for n in files:
            shutil.copy2(BAK / n, REPO / "out" / n)
    else:
        src = VARIANTS[name]
        for n in files:
            s = src / n
            if s.is_file():
                shutil.copy2(s, REPO / "out" / n)


def main():
    EV.mkdir(parents=True, exist_ok=True)
    backup_candidate()
    results = []
    try:
        for rnd in range(2):  # round-robin => medians of 2 per variant
            for name in ("A_v0271", "B_2083ef0", "C_candidate"):
                stage_variant(name)
                m = run(name, rnd)
                results.append(m)
                (EV / "summary.json").write_text(json.dumps(results, indent=1))
                print(f"  {m.get('label')} fps={m.get('flip_fps')} p99={m.get('p99_ms')}", flush=True)
                time.sleep(150)
    finally:
        restore_candidate()
    (EV / "summary.json").write_text(json.dumps(results, indent=1))
    print("\nDONE", flush=True)


def restore_candidate():
    for n in ("order1886-runtime.exe", "runtime-build.json",
              "order1886_fsr3.dll", "order1886_fsr4.dll"):
        shutil.copy2(BAK / n, REPO / "out" / n)


if __name__ == "__main__":
    main()
