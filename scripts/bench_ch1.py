"""One bounded Chapter I benchmark run: probe + adaptive menu route + steady-state input.

Writes metrics.json (flip fps, p50/p95/p99/worst, >100 ms count, translations, refusals)
in the run's output directory. Evidence lives outside Git under C:/Projects/order1886-perf-evidence.

Usage:
  python scripts/bench_ch1.py --label head-guard1-cold --runtime out/order1886-runtime.exe \
      --state-dir C:/Projects/order1886-perf-evidence/state-head \
      --out C:/Projects/order1886-perf-evidence/head-guard1-cold \
      [--cache-seed DIR] [--env KEY=VALUE] [--vsync 1|0] [--frame-rate 30] [--timeout 420]
"""
import argparse
import json
import math
import re
import shutil
import statistics
import subprocess
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GAME = Path(r'C:/Users/jcipa/Downloads/Compressed/CUSA00785')
STATS_RE = re.compile(
    r'Frame stats: ([\d.]+) FPS, worst frame ([\d.]+) ms.*?'
    r'(\d+) recorder syncs;.*?GPU thread ([\d.]+) us/draw, (\d+) draws/frame, idle ([\d.]+)%.*?'
    r'blocked: recorder ([\d.]+)%, host copies ([\d.]+)%', re.I)
PACING_RE = re.compile(
    r'Frame pacing: median ([\d.]+) ms, stddev ([\d.]+) ms, p99 ([\d.]+) ms, (\d+) frames over', re.I)


def ops(out, route='chapters', start=40.0):
    """Phase 1 in ONE driver process (foreground stays with it; cross-process taps re-dance
    Alt+Esc and Esc means BACK in the main menu — observed oscillating title<->menu).

    The screen must leave the dark-boot luminance before the first tap: all five exit-3
    boot faults followed blind Space taps landing on the loading screen (mean 14-15.3)."""
    o = ['wait', '10', 'until', '120', '18', 'shot', str(out / 'a-title.png'), 'menu',
         'shot', str(out / 'b-menu.png')]
    if route == 'continue':
        o += ['wait', '2', 'key', 'space', '0.5', 'shot', str(out / 'c-continue.png'),
              'wait', '45']  # CONTINUE is row 1 and highlighted; 45 s covers the load
    else:  # NEW GAME -> BEGIN A NEW GAME -> Chapter I
        o += ['wait', '2', 'key', 'space', '0.5', 'wait', '3', 'key', 'space', '0.5', 'wait', '45']
    return o


def steady_ops(out):
    """Phase 2: wait for the bright scene, gate, then rotation + traversal (~150 s)."""
    o = ['wait', '6', 'until', '150', '25', 'gate', 'shot', str(out / 'steady-0s.png')]
    for seg in range(5):
        o += ['key', 'mouse-right', '6', 'shot', str(out / f'steady-{seg + 1}.png')]
        o += ['key', 'w', '4', 'key', 'mouse-left', '6', 'key', 's', '4']
    return o


def parse_log(path):
    text = path.read_text(encoding='utf-8', errors='replace') if path.is_file() else ''
    stats = [{'fps': float(a), 'worst_ms': float(b), 'recorder_syncs': int(c), 'us_per_draw': float(d),
              'draws_per_frame': int(e), 'gpu_idle_pct': float(f), 'recorder_blocked_pct': float(g),
              'host_copy_pct': float(h)} for a, b, c, d, e, f, g, h in STATS_RE.findall(text)]
    pacing = [{'median_ms': float(a), 'stddev_ms': float(b), 'p99_ms': float(c),
               'spikes': int(d)} for a, b, c, d in PACING_RE.findall(text)]
    warm = re.findall(r'Pipeline warm-up: (\d+) of (\d+) pipelines', text)
    translations = sum(int(a) for a, _ in warm)
    refusals = sum(int(n) for line in re.findall(r'Pipeline warm-up refusals: (.*)', text)
                   for n in re.findall(r'\d+', line))
    # Effective presentation config, verified in the runtime's own words (not the launcher's).
    vblank = re.search(r'VideoOut: vblank (\d+) Hz, frame limit (\d+) FPS', text)
    # Scene-specific timing protections: the game's own interval writes appear as runtime
    # 'VideoOut: frame limit' changes (scripted 30 FPS forces at RVAs 0x7658dd/0x765b6e...).
    # Recorded, never removed.
    limits = re.findall(r'frame limit (\d+) FPS', text)
    return {'windows': stats, 'pacing': pacing, 'translations': translations,
            'refusals': refusals,
            'effective_vblank_hz': int(vblank.group(1)) if vblank else None,
            'effective_frame_limit_fps': int(vblank.group(2)) if vblank else None,
            'runtime_frame_limits': [int(x) for x in limits],
            'scene_timing_switches': len(limits),
            'frame_generation': 'on' if re.search(r'frame.?gen', text, re.I) else 'off',
            'frames_over_100ms': len(re.findall(r'Stall: (1\d\d|\d{3,})\.?\d* ms frame', text)),
            'device_lost': 'Device lost' in text or 'ring gfx timeout' in text,
            'gpu_line': next((l for l in text.splitlines() if l.startswith('GPU: using')), None)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--label', required=True)
    ap.add_argument('--runtime', type=Path, required=True)
    ap.add_argument('--state-dir', type=Path, required=True)
    ap.add_argument('--out', type=Path, required=True)
    ap.add_argument('--cache-seed', type=Path)
    ap.add_argument('--env', action='append', default=[])
    ap.add_argument('--setting', action='append', default=[],
                    help='launcher graphics setting KEY=VALUE, passed to the probe, repeatable')
    ap.add_argument('--vsync', default='1')
    ap.add_argument('--frame-rate', default='60')
    ap.add_argument('--render-width', default='1920')
    ap.add_argument('--tools-root', type=Path, help='checkout whose order1886.py/tools to use (default: this tree)')
    ap.add_argument('--savedata', type=Path, help='player savedata dir to COPY into the run state')
    ap.add_argument('--save-snapshot', type=Path,
                    help='pristine savedata tree to restore over the state before this run')
    ap.add_argument('--route', choices=['chapters', 'continue'], default='chapters')
    ap.add_argument('--timeout', type=float, default=420)
    ap.add_argument('--measure-after', type=float, default=25.0,
                    help='seconds of frame-trace to skip after the first row (load-in)')
    args = ap.parse_args()
    tree = args.tools_root.resolve() if args.tools_root else ROOT
    probe_path = tree / 'tools' / 'order1886_graphics_probe.py'
    driver_path = tree / 'tools' / 'order1886_scene_driver.py'
    out = args.out
    if out.exists():
        sys.exit(f'{out} exists; evidence directories are immutable')
    out.mkdir(parents=True)
    if args.savedata:
        # Never write the player's own savedata: copy it into this run's isolated state,
        # mirroring the savedata/<user-id>/<TITLE_ID> layout.
        target = args.state_dir / 'savedata'
        src = args.savedata.resolve()
        rel = src
        while rel.parent != rel and rel.name.lower() != 'savedata':
            rel = rel.parent
        dest = target if rel.name.lower() == 'savedata' else target / src.relative_to(rel)
        if not dest.exists():
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copytree(rel if dest == target else src, dest)
            (out / 'savedata_source.txt').write_text(str(src), encoding='utf-8')
    if args.save_snapshot:
        # Reproducibility: CONTINUE advances the save between runs (observed rooftop intro
        # vs storefront), so every run starts from this pristine snapshot instead.
        target = args.state_dir / 'savedata'
        if target.exists():
            shutil.rmtree(target)
        shutil.copytree(args.save_snapshot, target)
    cmd = [sys.executable, str(probe_path), '--game-dir', str(GAME), '--state-dir', str(args.state_dir),
           '--output-dir', str(out / 'probe'), '--runtime', str(args.runtime.resolve()),
           '--timeout', str(args.timeout), '--frame-rate', args.frame_rate,
           '--render-width', args.render_width, '--setting', f'vsync={args.vsync}',
           '--env', 'ORDER1886_FRAME_STATS=1', '--fatal-dump']
    if args.cache_seed:
        cmd += ['--cache-seed', str(args.cache_seed.resolve())]
    for item in args.env:
        cmd += ['--env', item]
    for item in args.setting:
        cmd += ['--setting', item]
    t0 = time.time()
    probe = subprocess.Popen(cmd, cwd=tree)
    base = [sys.executable, str(driver_path), str(args.runtime.resolve())]
    env = {**__import__('os').environ, 'GATE': str(out / 'entered.txt')}
    driver = subprocess.Popen(base + ops(out, args.route) + steady_ops(out), cwd=tree, env=env)
    try:
        driver.wait(timeout=args.timeout + 180)
    except subprocess.TimeoutExpired:
        pass
    probe.wait()
    run = json.loads((out / 'probe' / 'run.json').read_text(encoding='utf-8'))
    log = parse_log(out / 'probe' / 'native.log')
    intervals = []
    trace = out / 'probe' / 'frame-trace.csv'
    kinds = {'guest_flip': 0, 'host_present': 0}
    if trace.is_file():
        # guest_flip = engine-rendered frames; host_present = presented swaps (may repeat
        # a rendered frame when pacing differs from the display). Count both separately.
        kinds = {k: sum(1 for l in trace.read_text().splitlines()[1:]
                        if l.split(',')[0] == k) for k in kinds}
        times = [int(l.split(',')[1]) for l in trace.read_text().splitlines()[1:]
                 if l.strip() and l.split(',')[0] == 'guest_flip']
        all_ms = [(times[i] - times[i - 1]) / 1e6 for i in range(1, len(times))]
        intervals = all_ms[-7200:]  # last ~120 s at 60 FPS: the steady scene
    log_text = (out / 'probe' / 'native.log').read_text(encoding='utf-8', errors='replace')
    metrics = {'label': args.label, 'runtime': str(args.runtime), 'probe_status': run.get('status'),
               'exit_code': run.get('exit_code'), 'seconds_total': round(time.time() - t0, 1),
               'route': args.route,
               'prepared_engine_fps': (run.get('frame_rate_profile') or {}).get('engine_fps'),
               'rendered_guest_flips': kinds['guest_flip'], 'presented_host_flips': kinds['host_present'],
               'save_mounted': bool(re.search(r"save data 'Playthrough\d+' mounted", log_text)),
               'window_closed_by_user': 'Window: closed by user' in log_text,
               'entered_game': (out / 'entered.txt').is_file(), 'flips': len(intervals),
               'cache': 'warm' if args.cache_seed else 'cold', 'env': args.env}
    if intervals:
        ordered = sorted(intervals)

        def pct(p):
            return round(ordered[min(len(ordered) - 1, math.ceil(p / 100 * len(ordered)) - 1)], 2)
        mean = statistics.fmean(intervals)
        metrics.update(flip_fps=round(1000 / mean, 1), p50_ms=round(ordered[len(ordered) // 2], 2),
                       p95_ms=pct(95), p99_ms=pct(99), worst_ms=round(ordered[-1], 1),
                       low_1pct_fps=round(1000 / pct(99), 1),
                       low_01pct_fps=round(1000 / ordered[min(len(ordered) - 1, math.ceil(0.999 * len(ordered)) - 1)], 1),
                       over_100ms=sum(1 for v in intervals if v > 100),
                       over_200ms=sum(1 for v in intervals if v > 200))
    metrics.update(log)
    (out / 'metrics.json').write_text(json.dumps(metrics, indent=1), encoding='utf-8')
    print(json.dumps({k: metrics[k] for k in metrics if k not in ('windows', 'pacing')}), flush=True)


if __name__ == '__main__':
    main()
