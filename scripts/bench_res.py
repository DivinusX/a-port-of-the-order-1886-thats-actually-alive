"""One bounded resolution-scaling test to separate CPU(stage-B) vs GPU bottleneck.

Same demanding continue route, same save snapshot, same warm shader cache, native 60, FG off,
only the internal render resolution changes (1280/1920/2560). If fps is resolution-INSENSITIVE in
a window, that window is CPU/stage-B-bound; if it scales inversely with resolution, GPU contributes.
Isolated output dir per run; does not touch the facial/Issue#27 reproduction state.
"""
import json
import re
import subprocess
import sys
import time
from pathlib import Path

PY = sys.executable
REPO = Path("C:/Projects/a-port-of-the-order-1886-thats-actually-alive")
EV = Path("C:/Projects/order1886-perf-evidence/res-scaling")
STATE = Path("C:/Projects/order1886-perf-evidence/state-head")
SEED = Path("C:/Projects/order1886-perf-evidence/head60-guard1-warm/probe/gpu")
SNAP = Path("C:/Projects/order1886-perf-evidence/save-snapshot")

STAT_RE = re.compile(
    r'Frame stats: ([\d.]+) FPS, worst frame ([\d.]+) ms.*?'
    r'GPU thread ([\d.]+) us/draw, (\d+) draws/frame, idle ([\d.]+)%')


def parse(outdir):
    log = outdir / "probe" / "native.log"
    if not log.is_file():
        return None
    rows = [tuple(map(float, m.groups())) for m in STAT_RE.finditer(log.read_text(errors='replace'))]
    if not rows:
        return None
    fps = [r[0] for r in rows]
    submit = [r[2] * r[3] / 1000.0 for r in rows]  # ms/frame stage-B
    draws = [r[3] for r in rows]
    idle = [r[4] for r in rows]
    return {"fps_med": round(sorted(fps)[len(fps) // 2], 1),
            "fps_max": round(max(fps), 1),
            "submit_ms_med": round(sorted(submit)[len(submit) // 2], 1),
            "draws_med": int(sorted(draws)[len(draws) // 2]),
            "submit_idle_med": round(sorted(idle)[len(idle) // 2], 1),
            "windows": len(rows)}


def main():
    EV.mkdir(parents=True, exist_ok=True)
    results = []
    for rnd in range(2):
        for width in (1280, 1920, 2560):
            label = f"res{width}-r{rnd}"
            out = EV / label
            if out.exists():
                continue
            cmd = [PY, str(REPO / "scripts/bench_ch1.py"), "--label", label,
                   "--runtime", "out/order1886-runtime.exe", "--state-dir", str(STATE),
                   "--out", str(out), "--cache-seed", str(SEED), "--save-snapshot", str(SNAP),
                   "--route", "continue", "--frame-rate", "60", "--render-width", str(width),
                   "--env", "ORDER1886_FRAME_STATS=1"]
            subprocess.run(cmd, cwd=str(REPO), check=False)
            m = json.loads((out / "metrics.json").read_text()) if (out / "metrics.json").is_file() else {}
            m["width"] = width
            m["round"] = rnd
            m["stats"] = parse(out)
            results.append(m)
            (EV / "summary.json").write_text(json.dumps(results, indent=1))
            print(f"  {label} flip_fps={m.get('flip_fps')} stats={m['stats']}", flush=True)
            time.sleep(150)
    (EV / "summary.json").write_text(json.dumps(results, indent=1))
    print("DONE", flush=True)


if __name__ == "__main__":
    main()
