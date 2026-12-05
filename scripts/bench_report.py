"""Summarize bench_ch1 evidence directories into one table (console + markdown).

Usage: python scripts/bench_report.py C:/Projects/order1886-perf-evidence [glob ...]
"""
import json
import re
import statistics
import sys
from pathlib import Path

COLS = ('label', 'route', 'cache', 'prepared_engine_fps', 'effective_frame_limit_fps',
        'rendered_guest_flips', 'presented_host_flips', 'save_mounted', 'flip_fps',
        'low_1pct_fps', 'low_01pct_fps', 'p50_ms', 'p95_ms', 'p99_ms', 'worst_ms',
        'over_100ms', 'flips', 'translations', 'refusals', 'device_lost')
SUN_RE = re.compile(
    r'Sun guard: ([\d.]+) calls/s, ([\d.]+) hits/s, ([\d.]+) pieces/s, kept ([\d.]+) '
    r'MiB, scan ([\d.]+) MiB; (\d+) records \((\d+) skipped\), (\d+) delivers \(([\d.]+) '
    r'MiB\); ms: guard ([\d.]+) \(lock ([\d.]+)\), deliver ([\d.]+) \(lock ([\d.]+)\), '
    r'record ([\d.]+) \(lock ([\d.]+)\), page-lock ([\d.]+)')


def sun_windows(log_path):
    if not log_path.is_file():
        return []
    rows = []
    for a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p in SUN_RE.findall(
            log_path.read_text(encoding='utf-8', errors='replace')):
        rows.append(dict(zip(('calls_s', 'hits_s', 'pieces_s', 'kept_mib', 'scan_mib', 'records',
                              'skips', 'delivers', 'deliver_mib', 'guard_ms', 'guard_lock_ms',
                              'deliver_ms', 'deliver_lock_ms', 'record_ms', 'record_lock_ms',
                              'page_lock_ms'),
                             map(float, (a, b, c, d, e, f, g, h, i, j, k, l, m, n, o, p)))))
    return rows


def main():
    root = Path(sys.argv[1])
    patterns = sys.argv[2:] or ['*']
    for out in sorted(p for pat in patterns for p in root.glob(pat)):
        metrics = out / 'metrics.json'
        if not metrics.is_file():
            continue
        m = json.loads(metrics.read_text(encoding='utf-8'))
        line = {c: m.get(c) for c in COLS}
        w = [x for x in m.get('windows', []) if x['fps'] > 20][-8:]
        if w:
            line['steady_us_per_draw'] = round(statistics.fmean(x['us_per_draw'] for x in w), 2)
            line['steady_draws_per_frame'] = round(statistics.fmean(x['draws_per_frame'] for x in w))
            line['steady_draws_per_s'] = round(statistics.fmean(
                x['draws_per_frame'] * x['fps'] for x in w))
        print(json.dumps(line))
        sun = sun_windows(out / 'probe' / 'native.log')
        if sun:
            agg = {k: round(sum(r[k] for r in sun) / len(sun), 2) for k in sun[0]}
            print('  sun_guard_avg:', json.dumps(agg))
            steady = sun[2:] if len(sun) > 4 else sun  # skip the first load windows
            print('  sun_guard_steady:', json.dumps(
                {k: round(sum(r[k] for r in steady) / len(steady), 2) for k in steady[0]}))


if __name__ == '__main__':
    main()
