"""Launch the verified candidate under the EXACT controlled-benchmark configuration, but
for developer-controlled play (no scripted input, no auto-terminate).

Reproduces the A/B/C "C_candidate" run conditions so the developer's perception maps to the
measured 53.05: same exe (cfc94ffa), same state (copy of state-head => identical runtime.ini),
same probe flags (native 60, 1080p internal, vsync1, warm cache seed), accepted optimization
switches at their accepted defaults, lightweight telemetry only (FRAME_STATS=1 + frame-trace +
nvidia-smi + typeperf) + F7/F8 marker hook. The ONLY deliberate deltas vs the automated run:
in_game_menu=true (F1/F9), FRAME_STATS=1 (light), and NO scripted scene driver (developer plays).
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

ROOT = Path(__file__).resolve().parents[1]
EV_ROOT = Path(r"C:/Projects/order1886-perf-evidence")
GAME = Path(r"C:/Users/jcipa/Downloads/Compressed/CUSA00785")
SEED = EV_ROOT / "head60-guard1-warm/probe/gpu"
BENCH_STATE = EV_ROOT / "state-head"  # the exact state (runtime.ini) the 53.05 run used
DETACH = 0x00000008 | 0x00000200

COUNTERS = [
    r'Processor Information(*)\% Processor Utility',
    r'\Memory\Available MBytes',
    r'\Process(order1886-runtime*)\% Processor Time',
    r'\Process(order1886-runtime*)\Private Bytes',
    r'\GPU Engine(*)\Utilization Time',
]

MARKER_SRC = r'''
import ctypes, sys, time
from ctypes import wintypes
user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32
out = open(sys.argv[1], 'a', buffering=1)
def qpc_ns():
    c = ctypes.c_int64(); kernel32.QueryPerformanceFrequency(ctypes.byref(c))
    v = ctypes.c_int64(); kernel32.QueryPerformanceCounter(ctypes.byref(v))
    return int(v.value * 1_000_000_000 / c.value)
WM_KEYDOWN, WM_SYSKEYDOWN = 0x0100, 0x0104
F7, F8 = 0x76, 0x77
HC_ACTION = 0
class KB(ctypes.Structure):
    _fields_ = [('vkCode', wintypes.DWORD), ('scanCode', wintypes.DWORD),
                ('flags', wintypes.DWORD), ('time', wintypes.DWORD),
                ('dwExtraInfo', ctypes.c_void_p)]
PROC = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_int, wintypes.WPARAM, wintypes.LPARAM)
def cb(code, wparam, lparam):
    if code == HC_ACTION and wparam in (WM_KEYDOWN, WM_SYSKEYDOWN):
        vk = ctypes.cast(lparam, ctypes.POINTER(KB)).contents.vkCode
        if vk in (F7, F8):
            out.write('%s,%d,%d\n' % ('F%d' % (vk - 0x6F), qpc_ns(), time.time_ns()))
    return user32.CallNextHookEx(None, code, wparam, lparam)
hook_fn = PROC(cb)
user32.SetWindowsHookExW(13, hook_fn, None, 0)
out.write('LISTENING,%d,%d\n' % (qpc_ns(), time.time_ns())); out.flush()
msg = wintypes.MSG()
while user32.GetMessageW(ctypes.byref(msg), None, 0, 0):
    user32.TranslateMessage(msg); user32.DispatchMessage(msg)
'''


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for c in iter(lambda: f.read(1 << 20), b''):
            h.update(c)
    return h.hexdigest()


def spawn(args, log, ev):
    with open(log, 'a', encoding='utf-8') as o:
        return subprocess.Popen(args, stdout=o, stderr=subprocess.STDOUT,
                                cwd=str(ROOT), creationflags=DETACH)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--runtime', default=str(ROOT / 'out' / 'order1886-runtime.exe'))
    ap.add_argument('--stop', action='store_true')
    ap.add_argument('--session', type=Path)
    args = ap.parse_args()
    if args.stop:
        for nm in ('nvidia', 'typeperf', 'marker'):
            pf = args.session / f'pid-{nm}.txt'
            if pf.is_file():
                subprocess.run(['taskkill', '/PID', pf.read_text().strip(), '/T', '/F'],
                               capture_output=True)
        exe = Path(json.loads((args.session / 'identity.json').read_text())['exe'])
        (args.session / 'identity.json').write_text(json.dumps(
            {**json.loads((args.session / 'identity.json').read_text()),
             'sha256_stop': sha256(exe)}, indent=1))
        print('collectors stopped; game keeps running.', flush=True)
        subprocess.run([sys.executable, str(ROOT / 'scripts' / 'live_report.py'),
                        str(args.session)])
        return

    ev = EV_ROOT / ('live-exact-' + datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ'))
    ev.mkdir(parents=True)
    exe = Path(args.runtime).resolve()
    digest = sha256(exe)
    build = json.loads((ROOT / 'out' / 'runtime-build.json').read_text(encoding='utf-8'))
    print(f'runtime: {exe}\nsha256:  {digest}\nrevision: {build["source_revision"]}', flush=True)
    if build.get('runtime_sha256') != digest:
        print('WARNING: sidecar does not match exe', flush=True)
    # Identical config: copy the benchmark's full state (runtime.ini + savedata).
    shutil.copytree(BENCH_STATE, ev / 'state')
    ini = (ev / 'state' / 'runtime.ini').read_text(encoding='utf-8').splitlines()
    (ev / 'identity.json').write_text(json.dumps(
        {'exe': str(exe), 'sha256_start': digest, 'build': build,
         'state_source': str(BENCH_STATE), 'runtime_ini': ini,
         'probe_flags': ['--frame-rate', '60', '--render-width', '1920', '--setting', 'vsync=1',
                          '--setting', 'in_game_menu=true', '--cache-seed', str(SEED),
                          '--env', 'ORDER1886_FRAME_STATS=1'],
         'started_utc': datetime.now(timezone.utc).isoformat()}, indent=1), encoding='utf-8')

    gpu = spawn(['nvidia-smi', '--query-gpu=timestamp,utilization.gpu,utilization.memory,'
                 'memory.used,temperature.gpu,power.draw,clocks.current.graphics',
                 '--format=csv,noheader,nounits', '-lms', '1000', '-f', str(ev / 'hw-gpu.csv')],
                ev / 'nvidia.log', ev)
    (ev / 'pid-nvidia.txt').write_text(str(gpu.pid))
    (ev / 'counters.txt').write_text('\n'.join(COUNTERS), encoding='utf-8')
    cpu = spawn(['typeperf', '-cf', str(ev / 'counters.txt'), '-si', '1', '-f', 'CSV',
                 '-o', str(ev / 'hw-cpu.csv')], ev / 'typeperf.log', ev)
    (ev / 'pid-typeperf.txt').write_text(str(cpu.pid))
    (ev / 'marker.py').write_text(MARKER_SRC, encoding='utf-8')
    mk = spawn([sys.executable, str(ROOT / 'scripts' / 'live_marker.py'),
                str(ev / 'markers.txt'), str(ev)], ev / 'marker.log', ev)
    (ev / 'pid-marker.txt').write_text(str(mk.pid))

    # Probe launched EXACTLY as the benchmark, minus the scripted scene driver.
    probe = spawn([sys.executable, str(ROOT / 'tools' / 'order1886_graphics_probe.py'),
                   '--game-dir', str(GAME), '--state-dir', str(ev / 'state'),
                   '--output-dir', str(ev / 'probe'), '--runtime', str(exe),
                   '--timeout', '7200', '--frame-rate', '60', '--render-width', '1920',
                   '--setting', 'vsync=1', '--setting', 'in_game_menu=true',
                   '--cache-seed', str(SEED), '--fatal-dump',
                   '--env', 'ORDER1886_FRAME_STATS=1'], ev / 'probe.log', ev)
    (ev / 'pid-probe.txt').write_text(str(probe.pid))
    print(f'\nSESSION: {ev}', flush=True)
    print('active settings (from the benchmark state):\n  ' + '\n  '.join(
        l for l in ini if '=' in l and not l.startswith('#')), flush=True)
    print('\nREADY when the window is up:\n'
          '  F6 grab mouse (look)   F1 menu   F9/Insert as usual   F10 capture\n'
          '  F8 press when READY (window starts)  F8 again when you are done\n'
          '  F7 whenever you notice a stutter\n'
          f'Finish with: python scripts/live_session_exact.py --stop --session {ev}\n'
          'The harness never injects input and never terminates the game.', flush=True)


if __name__ == '__main__':
    main()
