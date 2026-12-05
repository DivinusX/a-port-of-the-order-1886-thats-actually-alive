"""Visual frame-sequence forensics for bench_ch1 evidence directories.

Every perf candidate must pass screenshot forensics (Wave 11 rule: timings cannot see
binding bugs). For each run this prints per-shot luminance mean/std, the white/black
pixel fractions (the frozen-white and frozen-dark signatures of corrupted binding) and,
against --ref, the mean absolute difference of same-index shots (scene phase drift
keeps this in a few units; frozen or broken frames do not).

Usage: python scripts/frame_forensics.py DIR [DIR ...] [--ref DIR]
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np
from PIL import Image

SHOTS = ['steady-0s.png'] + [f'steady-{i}.png' for i in range(1, 6)]


def stats(path):
    a = np.asarray(Image.open(path).convert('L'), dtype=np.uint8)
    return {
        'name': path.name,
        'mean': round(float(a.mean()), 1),
        'std': round(float(a.std()), 1),
        'white_frac': round(float((a >= 250).mean()), 4),
        'black_frac': round(float((a <= 4).mean()), 4),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('dirs', nargs='+', type=Path)
    ap.add_argument('--ref', type=Path, help='pair every other dir against this one')
    args = ap.parse_args()

    tables = {}
    for d in args.dirs:
        shots = [stats(d / s) for s in SHOTS if (d / s).is_file()]
        tables[d.name] = (d, shots)
        print(json.dumps({'dir': d.name, 'shots': shots}))

    if args.ref:
        key = args.ref.name
        if key not in tables:
            sys.exit(f'{key} not among the analyzed dirs')
        ref_dir, ref_shots = tables[key]
        for name, (d, shots) in tables.items():
            if name == key:
                continue
            diffs = []
            for r, s in zip(ref_shots, shots):
                a = np.asarray(Image.open(ref_dir / r['name']).convert('L'), dtype=np.int16)
                b = np.asarray(Image.open(d / s['name']).convert('L'), dtype=np.int16)
                diffs.append(round(float(np.abs(a - b).mean()), 2)
                             if a.shape == b.shape else None)
            print(json.dumps({'pair': f'{name} vs {key}', 'mean_abs': diffs}))


if __name__ == '__main__':
    main()
