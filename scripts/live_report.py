"""Analyze a live-gameplay session (scripts/live_session.py) into JSON + HTML.

Reads <session>/probe/frame-trace.csv (guest_flip rows, QPC ns), markers.txt (F8 window,
F7 stutter marks, QPC+wall), native.log (FRAME_STATS windows, warm-up/Stall/GC lines),
hw-gpu.csv (nvidia-smi 1 s, wall clock) and hw-cpu.csv (typeperf 1 s, wall clock).
Writes analysis.json, report.html, summary.md. All local; multimedia-free.

Window: first F8 -> second F8; a lone F8 extends +300 s; no F8 falls back to the last
300 s of flips (labelled). Spike classes need evidence from a co-timed source or they
stay Unknown.
"""
import csv
import json
import math
import re
import statistics
import sys
from pathlib import Path

WINDOW_FALLBACK_S = 300
SPIKE_MS = 50.0  # "severe" frame for classification; counts at 25/33.33/50/100 too

STATS_RE = re.compile(r'Frame stats: ([\d.]+) FPS, worst frame ([\d.]+) ms.*?'
                      r'(\d+) recorder syncs.*?GPU thread ([\d.]+) us/draw, (\d+) draws/frame, '
                      r'idle ([\d.]+)%.*?blocked: recorder ([\d.]+)%, host copies ([\d.]+)%.*?'
                      r'copy threads ([\d.]+)%, GPU ticks ([\d.]+)%', re.I)
STALL_RE = re.compile(
    r'Stall: ([\d.]+) ms frame; waits: readback ([\d.]+) ms, GPU ticks ([\d.]+) ms, '
    r'recorder ([\d.]+) ms, host copies ([\d.]+) ms; (\d+) compiles ([\d.]+) ms', re.I)


def pct(sorted_vals, p):
    if not sorted_vals:
        return None
    return sorted_vals[min(len(sorted_vals) - 1,
                           max(0, math.ceil(p / 100 * len(sorted_vals)) - 1))]


def parse_trace(path):
    ts = []
    if not path.is_file():
        return ts
    with open(path, encoding='utf-8', errors='replace') as f:
        for row in csv.reader(f):
            # The runtime flushes every ~1 s and may be mid-write when the report runs;
            # skip any short/partial row (the last line of an in-progress trace).
            if len(row) >= 2 and row[0] == 'guest_flip':
                try:
                    ts.append(int(row[1]))
                except ValueError:
                    pass
    return ts


def parse_submits(path):
    """submit_gfx rows: (qpc_ns, published, consumed)."""
    rows = []
    if not path.is_file():
        return rows
    with open(path, encoding='utf-8') as f:
        for row in csv.reader(f):
            if row and row[0] == 'submit_gfx' and len(row) >= 4:
                try:
                    rows.append((int(row[1]), int(row[2]), int(row[3])))
                except ValueError:
                    pass
    return rows


def localize_stall(submits, t_start, t_end):
    """Classify where forward progress stopped for one guest_flip gap."""
    if not submits:
        return None
    mid = (t_start + t_end) // 2
    span = [s for s in submits if t_start - 50_000_000 <= s[0] <= t_end + 50_000_000]
    if len(span) >= max(1, int((t_end - t_start) / 60_000_000)):
        backlog = max(s[1] - s[2] for s in span)
        return {'where': 'renderer-side (guest kept submitting)',
                'backlog_bytes': backlog}
    return {'where': 'guest-side (submissions stopped with the frames)',
            'submits_in_gap': len(span)}


def main():
    ev = Path(sys.argv[1]).resolve()
    trace = parse_trace(ev / 'probe' / 'frame-trace.csv')
    if len(trace) < 30:
        sys.exit('too few guest_flip rows in the frame trace')

    markers = []
    mfile = ev / 'markers.txt'
    if mfile.is_file():
        for line in mfile.read_text(encoding='utf-8', errors='replace').splitlines():
            p = line.split(',')
            if len(p) >= 3 and p[0] in ('F7', 'F8'):
                try:
                    markers.append({'key': p[0], 'qpc': int(p[1]), 'wall': int(p[2])})
                except ValueError:
                    pass
    f8s = [m['qpc'] for m in markers if m['key'] == 'F8']
    runs = [(f8s[i], f8s[i + 1]) for i in range(0, len(f8s) - 1, 2)]
    if len(runs) >= 1:
        # longest recorded F8 pair wins (the test taps precede the real 5-min window)
        lo, hi = max(runs, key=lambda p: p[1] - p[0])
        wsrc = f'F8 pair ({len(runs)} recorded)'
    elif len(f8s) == 1:
        lo, hi, wsrc = f8s[0], f8s[0] + WINDOW_FALLBACK_S * 10**9, 'F8..+300s'
    else:
        lo, hi = trace[-1] - WINDOW_FALLBACK_S * 10**9, trace[-1]
        wsrc = f'last{WINDOW_FALLBACK_S}s (no F8)'

    pts = [t for t in trace if lo <= t <= hi]
    iv = [(pts[i] - pts[i - 1]) / 1e6 for i in range(1, len(pts))]
    iv = [v for v in iv if 0 < v < 5000]  # ignore pauses (alt-tab, dialogs)
    if len(iv) < 30:
        sys.exit('fewer than 30 in-window frame intervals')
    srt = sorted(iv)
    mean = statistics.fmean(iv)
    summary = {
        'window': wsrc, 'seconds': round((min(hi, pts[-1]) - lo) / 1e9, 1),
        'frames': len(iv),
        'avg_fps': round(1000 / mean, 1),
        'median_fps': round(1000 / statistics.median(iv), 1),
        'p1_low_fps': round(1000 / pct(srt, 99), 1),
        'p01_low_fps': round(1000 / pct(srt, 99.9), 1),
        'p50_ms': round(pct(srt, 50), 2), 'p95_ms': round(pct(srt, 95), 2),
        'p99_ms': round(pct(srt, 99), 2), 'p999_ms': round(pct(srt, 99.9), 2),
        'max_ms': round(srt[-1], 1),
        'within_1667_pct': round(100 * sum(1 for v in iv if v <= 16.67) / len(iv), 1),
        'over_25ms': sum(1 for v in iv if v > 25), 'over_33ms': sum(1 for v in iv if v > 33.33),
        'over_50ms': sum(1 for v in iv if v > 50), 'over_100ms': sum(1 for v in iv if v > 100),
    }

    # engine telemetry windows (stats-on; kept separate from presented-frame math)
    log = (ev / 'probe' / 'native.log')
    text = log.read_text(encoding='utf-8', errors='replace') if log.is_file() else ''
    wins = [dict(zip(('fps', 'worst_ms', 'recorder_syncs', 'us_per_draw', 'draws_per_frame',
                      'gpu_idle_pct', 'blocked_recorder', 'blocked_host_copies',
                      'blocked_copy_threads', 'blocked_gpu_ticks'),
                     map(float, m))) for m in STATS_RE.findall(text)]
    steady = wins[2:] if len(wins) > 4 else wins
    engine = {}
    if steady:
        engine = {k: round(statistics.fmean(w[k] for w in steady), 2)
                  for k in steady[0]}
        engine['steady_windows'] = len(steady)
    warmups = re.findall(r'Pipeline warm-up: (\d+) of (\d+)', text)
    shader = {'warm_up_replays': sum(int(a) for a, _ in warmups),
              'translations_reported': sum(int(a) for a, _ in warmups),
              'compile_stalls': len(re.findall(r'Stall:.*?\b[1-9]\d* compiles', text)),
              'device_lost': 'Device lost' in text}

    # hardware (wall-clock domain; align to QPC only through marker pairs if present)
    gpu_rows = []
    gf = ev / 'hw-gpu.csv'
    if gf.is_file():
        for line in gf.read_text(errors='replace').splitlines():
            p = [x.strip() for x in line.split(',')]
            if len(p) >= 9 and p[1].isdigit():
                gpu_rows.append({'util': int(p[1]), 'mem_util': int(p[2]),
                                 'vram_used': int(p[3]), 'temp': float(p[5]),
                                 'power_w': float(p[6]) if re.match(r'[\d.]+', p[6]) else None,
                                 'clk': int(float(p[7]))})
    gpu = {}
    if gpu_rows:
        utils = [r['util'] for r in gpu_rows]
        gpu = {'avg_util': round(statistics.fmean(utils), 1), 'peak_util': max(utils),
               'idle_pct_samples': round(100 * sum(1 for u in utils if u == 0) / len(utils), 1),
               'peak_temp': max(r['temp'] for r in gpu_rows),
               'max_clk': max(r['clk'] for r in gpu_rows),
               'peak_vram_mib': max(r['vram_used'] for r in gpu_rows),
               'samples': len(gpu_rows)}
        pw = [r['power_w'] for r in gpu_rows if r['power_w']]
        if pw:
            gpu['peak_power_w'] = round(max(pw), 1)
    cpu = {}
    cf = ev / 'hw-cpu.csv'
    head, rows = [], []
    if cf.is_file():
        with open(cf, encoding='utf-8', errors='replace') as f:
            all_rows = list(csv.reader(f))
        if len(all_rows) > 1:
            head = all_rows[0]
            rows = all_rows[1:]
    if head:
        idx = [i for i, h in enumerate(head) if 'Processor Utility' in h and '_Total' not in h]
        proc = next((i for i, h in enumerate(head) if 'order1886' in h
                     and 'Processor Time' in h), None)
        lim = [i for i, h in enumerate(head) if 'Performance Limit Reasons' in h]
        vals, pvals, lims = [], [], set()
        for p in rows:
            if len(p) < len(head):
                continue
            try:
                core_max = max(float(p[i]) for i in idx)
            except (ValueError, IndexError):
                continue
            vals.append(core_max)
            if proc is not None:
                try:
                    pvals.append(float(p[proc]))
                except ValueError:
                    pass
            for i in lim:
                try:
                    lims.add(int(float(p[i])))
                except ValueError:
                    pass
        if vals:
            cpu = {'max_core_util': round(max(vals), 1), 'logical_saturated_pct':
                   round(100 * sum(1 for v in vals if v > 93) / len(vals), 1),
                   'proc_cores_avg': round(statistics.fmean(pvals), 2) if pvals else None,
                   'perf_limit_reasons': sorted(lims)}
    hw = {'gpu': gpu, 'cpu': cpu}

    # spikes with evidence
    submits = parse_submits(ev / 'probe' / 'frame-trace.csv')
    spikes = []
    for i, v in enumerate(iv, 1):
        if v <= SPIKE_MS:
            continue
        t0, t1 = pts[i] - int(v * 1e6), pts[i] + int(2e8)
        loc = localize_stall(submits, t0, pts[i])
        stall = None
        for m in STALL_RE.finditer(text):
            if abs(float(m.group(1)) - v) < max(2.0, v * 0.05):
                stall = {'wait_readback_ms': float(m.group(2)),
                         'wait_gpu_ticks_ms': float(m.group(3)),
                         'wait_recorder_ms': float(m.group(4)),
                         'wait_host_copies_ms': float(m.group(5)),
                         'compiles': int(m.group(6))}
                break
        if stall and stall['compiles']:
            cause = 'Shader translation / pipeline creation'
        elif stall:
            waits = {k: stall[k] for k in stall if k.startswith('wait')}
            dom = max(waits, key=waits.get)
            # attribution needs a real wait: >5 ms AND >10% of the frame, else unattributed
            if waits[dom] > 5.0 and waits[dom] > 0.1 * v:
                cause = {'wait_readback_ms': 'Synchronization (readback)',
                         'wait_gpu_ticks_ms': 'GPU saturation (tick wait)',
                         'wait_recorder_ms': 'Recorder queue backpressure',
                         'wait_host_copies_ms': 'Synchronization (host copies)'}[dom]
            else:
                cause = 'Unknown (no wait attribution - busy work, see copy-burst check)'
        elif v > 100 and engine and engine.get('gpu_idle_pct', 0) > 5:
            cause = 'CPU saturation / command supply (unknown co-timing)'
        else:
            cause = 'Unknown'
        spikes.append({'qpc': pts[i], 'ms': round(v, 1), 'cause': cause, 'stall': stall,
                       'localization': loc})
    marker_f7 = [m for m in markers if m['key'] == 'F7']
    for m in marker_f7:  # attach developer marks to the worst spike within 500 ms
        near = [s for s in spikes if abs(s['qpc'] - m['qpc']) < 5e8]
        if near:
            min(near, key=lambda s: abs(s['qpc'] - m['qpc']))['dev_mark'] = True

    analysis = {'summary': summary, 'engine_windows': engine, 'shader': shader,
                'hardware': hw, 'spikes': spikes[:80], 'dev_marks': len(marker_f7)}
    (ev / 'analysis.json').write_text(json.dumps(analysis, indent=1), encoding='utf-8')
    (ev / 'summary.md').write_text(
        '\n'.join([f'- {k}: {v}' for k, v in summary.items()], ) +
        '\n## engine (steady windows, stats-on)\n' +
        '\n'.join([f'- {k}: {v}' for k, v in engine.items()]) +
        '\n## hardware\n' + json.dumps(hw) + '\n## spikes\n' +
        '\n'.join([f"- {s['ms']} ms @qpc {s['qpc']} -> {s['cause']}" for s in spikes[:40]]),
        encoding='utf-8')

    # minimal HTML: stats card + SVG frame-time strip with spikes and marks
    w = 1200
    step = max(1, len(iv) // w)
    series = iv[::step]
    ymax = min(max(series), 120)
    bars = ''.join(
        f'<rect x="{i}" y="{120 - min(v / ymax * 118, 118):.1f}" width="1" '
        f'height="{min(v / ymax * 118, 118):.1f}" fill="{"#c33" if v > SPIKE_MS else "#37c"}"/>'
        for i, v in enumerate(series))
    html = f"""<!doctype html><meta charset=utf-8><title>live session report</title>
<style>body{{font-family:Segoe UI,sans-serif;margin:24px}}td,th{{padding:2px 10px;border-bottom:1px solid #ddd}}
.card{{display:inline-block;background:#f6f8fa;padding:12px 18px;margin:6px;border-radius:8px}}
svg{{background:#014;border-radius:6px}}</style>
<h2>Live gameplay profiling — {ev.name}</h2>
<div>card values are the developer-controlled window ({summary['window']},
{summary['seconds']} s, {summary['frames']} frames). Stats-on engine sections kept separate.</div>
<div>{''.join(f'<div class=card><b>{k}</b><br>{v}</div>' for k, v in list(summary.items())[:9])}</div>
<h3>frame times (ms, {step}-sampled)</h3><svg width={len(series)} height=124>{bars}</svg>
<h3>spikes (&gt;{SPIKE_MS:.0f} ms)</h3><table><tr><th>ms</th><th>cause (evidence)</th>
<th>localization</th><th>dev mark</th></tr>{''.join(f"<tr><td>{s['ms']}</td><td>{s['cause']}</td>"
f"<td>{(s.get('localization') or {}).get('where', '')}</td>"
f"<td>{'●' if s.get('dev_mark') else ''}</td></tr>" for s in spikes[:60])}</table>
<h3>hardware</h3><pre>{json.dumps(hw, indent=1)}</pre>
<h3>engine steady windows (ORDER1886_FRAME_STATS)</h3><pre>{json.dumps(engine, indent=1)}</pre>
"""
    (ev / 'report.html').write_text(html, encoding='utf-8')
    print(json.dumps(summary, indent=1))
    print(f'report: {ev / "report.html"}')


if __name__ == '__main__':
    main()
