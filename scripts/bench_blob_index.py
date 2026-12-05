"""Focused R1 A/B benchmark: pipeline-cache blob index on vs off, continue route.

Alternating pairs (machine noise +/-25%), cooldowns between runs (exit-3 dark-boot family),
warm-cache primary + one cold pair. Collects metrics.json + the checkpoint-load stall
cluster from frame-trace. Run from the worktree root with the Windows Python.

    python scripts/bench_blob_index.py --pairs 3 --out C:/Projects/order1886-perf-evidence/r1-blob-index
"""
import argparse
import json
import subprocess
import sys
import time
from pathlib import Path

PY = sys.executable
ROOT = Path(__file__).resolve().parent.parent
EV = Path("C:/Projects/order1886-perf-evidence")
STATE = EV / "state-head"
SEED = EV / "head60-guard1-warm/probe/gpu"
SAVE = EV / "save-snapshot"


def run(label, index_on, cold, outdir, timeout=240):
    cmd = [PY, str(ROOT / "scripts/bench_ch1.py"),
           "--label", label,
           "--runtime", "out/order1886-runtime.exe",
           "--state-dir", str(STATE),
           "--out", str(outdir / label),
           "--save-snapshot", str(SAVE),
           "--route", "continue", "--frame-rate", "60", "--render-width", "1920",
           "--timeout", str(timeout),
           "--env", "ORDER1886_FRAME_STATS=",
           "--env", f"ORDER1886_BLOB_INDEX={1 if index_on else 0}"]
    if not cold:
        cmd += ["--cache-seed", str(SEED)]
    print(f"\n=== {label} (index={'on' if index_on else 'off'}, {'cold' if cold else 'warm'}) ===",
          flush=True)
    t0 = time.time()
    subprocess.run(cmd, cwd=str(ROOT), check=False)
    print(f"  elapsed {time.time() - t0:.0f}s", flush=True)


def checkpoint_cluster(outdir, label):
    """Largest guest-flip gap cluster in the first 90 s (the continue checkpoint load)."""
    ft = outdir / label / "probe/frame-trace.csv"
    if not ft.is_file():
        return None
    guest = []
    for row in open(ft, encoding="utf-8"):
        p = row.split(",")
        if p[0] == "guest_flip":
            guest.append(int(p[1]))
    if len(guest) < 2:
        return None
    t0 = guest[0]
    gaps = [(guest[i] - guest[i - 1]) / 1e6 for i in range(1, len(guest))]
    early = [(i, g) for i, g in enumerate(gaps) if (guest[i] - t0) / 1e9 < 90]
    over = [g for _, g in early if g > 150]
    return {"early_stalls_over_150ms": len(over),
            "early_worst_ms": round(max(over), 1) if over else 0.0,
            "early_sum_over_150ms": round(sum(over), 1)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pairs", type=int, default=3)
    ap.add_argument("--out", type=Path, default=EV / "r1-blob-index")
    ap.add_argument("--cooldown", type=int, default=180)
    ap.add_argument("--timeout", type=int, default=240)
    args = ap.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)

    results = []
    for i in range(args.pairs):
        for index_on in (True, False):
            label = f"r1-p{i}-{'on' if index_on else 'off'}"
            run(label, index_on, False, args.out, args.timeout)
            mfile = args.out / label / "metrics.json"
            m = json.loads(mfile.read_text()) if mfile.is_file() else {}
            m["label"] = label
            m["index_on"] = index_on
            m["checkpoint"] = checkpoint_cluster(args.out, label)
            results.append(m)
            (args.out / "summary.json").write_text(json.dumps(results, indent=1))
            print(f"  cooldown {args.cooldown}s ...", flush=True)
            time.sleep(args.cooldown)

    # one cold pair (no cache seed) to confirm cold-cache behavior
    for index_on in (True, False):
        label = f"r1-cold-{'on' if index_on else 'off'}"
        run(label, index_on, True, args.out, args.timeout)
        mfile = args.out / label / "metrics.json"
        m = json.loads(mfile.read_text()) if mfile.is_file() else {}
        m["label"] = label
        m["index_on"] = index_on
        m["cold"] = True
        m["checkpoint"] = checkpoint_cluster(args.out, label)
        results.append(m)
        (args.out / "summary.json").write_text(json.dumps(results, indent=1))
        time.sleep(args.cooldown)

    print("\n==== SUMMARY ====")
    for m in results:
        print(f"{m['label']:16} fps={m.get('flip_fps')} p99={m.get('p99_ms')} "
              f"worst={m.get('worst_ms')} >100ms={m.get('frames_over_100ms')} "
              f"ckpt={m.get('checkpoint')}")


if __name__ == "__main__":
    main()
