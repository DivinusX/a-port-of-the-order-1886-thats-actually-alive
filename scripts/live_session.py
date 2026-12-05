"""Interactive live-gameplay profiling session: launch candidate + collectors, then report.

Start:   python scripts/live_session.py            (verifies build, copies saves, launches)
Stop:    python scripts/live_session.py --stop     (stops collectors only; the game stays up)
Report:  python scripts/live_report.py <evidence-dir>   (auto-run by --stop)

Rules this encodes:
- Never writes the player's state (fresh state dir per session, saves COPIED in).
- No automated keyboard/mouse input ever; the developer plays and reaches any location.
- Light telemetry only: ORDER1886_FRAME_STATS=1 (5 s windows) + frame-trace (1 s flushes);
  heavy traces (RECORDER_TRACE/SHADOW_DUMP/GPU_BREADCRUMBS/DIAG) stay unset.
- Updater cannot replace the candidate: the runtime is launched directly from this tree's
  out/ by the graphics probe; no installer channel is involved. Identity is verified and
  re-verified (SHA printed at start; --stop re-hashes the file).
- Marker keys (passive listener, non-intrusive, never consumed):
    F8  start / stop the 5-minute measurement window (press twice: start, end)
    F7  "stutter here" event marker, any number of times
  F6 remains the game's own mouse-grab key; F1/F9/Insert untouched.
- Everything is plain files under the evidence dir; an interrupted session stays
  recoverable: run --stop and the report manually.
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
EV_ROOT = Path(r'C:/Projects/order1886-perf-evidence')
GAME = Path(r'C:/Users/jcipa/Downloads/Compressed/CUSA00785')
SEED = EV_ROOT / 'head60-guard1-warm/probe/gpu'
SNAP = EV_ROOT / 'save-snapshot'
DETACH = 0x00000008 | 0x00000200  # DETACHED_PROCESS | CREATE_NEW_PROCESS_GROUP

COUNTERS = [
    r'Processor Information(*)\% Processor Utility',
    r'Processor Information(*)\Performance Limit Reasons',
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
            out.write('%s,%d,%d\n' % ('F%d' % (vk - 0x6F), qpc_ns(),
                                      time.time_ns()))
    return user32.CallNextHookEx(None, code, wparam, lparam)
hook_fn = PROC(cb)
hook = user32.SetWindowsHookExW(WH:=13, hook_fn, None, 0)
out.write('LISTENING,%d,%d\n' % (qpc_ns(), time.time_ns())); out.flush()
msg = wintypes.MSG()
while user32.GetMessageW(ctypes.byref(msg), None, 0, 0):
    user32.TranslateMessage(ctypes.byref(msg)); user32.DispatchMessageW(ctypes.byref(msg))
'''


def sha256(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def spawn(args, log, session_dir):
    with open(log, 'a', encoding='utf-8') as out:
        p = subprocess.Popen(args, stdout=out, stderr=subprocess.STDOUT,
                             cwd=str(ROOT), creationflags=DETACH)
    return p


def start(runtime, session_dir):
    ev = session_dir
    exe = Path(runtime).resolve()
    digest = sha256(exe)
    identity = {}
    jb = ev.parent  # unused; identity read from the tree
    build_json = ROOT / 'out' / 'runtime-build.json'
    if build_json.is_file():
        identity = json.loads(build_json.read_text(encoding='utf-8'))
    print(f'runtime: {exe}\nsha256:  {digest}\nrevision: {identity.get("source_revision")} '
          f'(built {identity.get("built_utc")})', flush=True)
    if identity.get('runtime_sha256') and identity['runtime_sha256'] != digest:
        print('WARNING: out/runtime-build.json does not describe this exe bytes', flush=True)
    (ev / 'state').mkdir(parents=True, exist_ok=True)
    shutil.copytree(SNAP, ev / 'state' / 'savedata')  # production saves untouched
    (ev / 'identity.json').write_text(json.dumps(
        {'exe': str(exe), 'sha256_start': digest, 'build': identity,
         'started_utc': datetime.now(timezone.utc).isoformat()}, indent=1), encoding='utf-8')

    # hardware: nvidia-smi logs itself, 1 s cadence, flushes per sample
    gpu = spawn(['nvidia-smi', '--query-gpu=timestamp,utilization.gpu,utilization.memory,'
                 'memory.used,memory.total,temperature.gpu,power.draw,clocks.current.graphics,'
                 'clocks.current.memory', '--format=csv,noheader,nounits', '-lms', '1000',
                 '-f', str(ev / 'hw-gpu.csv')], ev / 'nvidia-smi.log', ev)
    (ev / 'pid-nvidia.txt').write_text(str(gpu.pid))
    (ev / 'counters.txt').write_text('\n'.join(COUNTERS), encoding='utf-8')
    cpu = spawn(['typeperf', '-cf', str(ev / 'counters.txt'), '-si', '1', '-f', 'CSV',
                 '-o', str(ev / 'hw-cpu.csv')], ev / 'typeperf.log', ev)
    (ev / 'pid-typeperf.txt').write_text(str(cpu.pid))
    (ev / 'marker.py').write_text(MARKER_SRC, encoding='utf-8')
    mk = spawn([sys.executable, str(ROOT / 'scripts' / 'live_marker.py'),
                str(ev / 'markers.txt'), str(ev)], ev / 'marker.log', ev)
    (ev / 'pid-marker.txt').write_text(str(mk.pid))

    probe = spawn([sys.executable, str(ROOT / 'tools' / 'order1886_graphics_probe.py'),
                   '--game-dir', str(GAME), '--state-dir', str(ev / 'state'),
                   '--output-dir', str(ev / 'probe'), '--runtime', str(exe),
                   '--timeout', '7200', '--frame-rate', '60', '--render-width', '1920',
                   '--setting', 'vsync=1', '--setting', 'in_game_menu=true',
                   '--cache-seed', str(SEED), '--fatal-dump',
                   '--env', 'ORDER1886_FRAME_STATS=1'], ev / 'probe.log', ev)
    (ev / 'pid-probe.txt').write_text(str(probe.pid))
    print(f'\nSESSION DIR: {ev}\nlaunchers: nvidia-smi={gpu.pid} typeperf={cpu.pid} '
          f'marker={mk.pid} probe={probe.pid}', flush=True)
    print('\nREADY when the game window is up:\n'
          '  F6 grab mouse (look)   F1 menu   F9/Insert as usual\n'
          '  F8 press when READY (window starts)  F8 again after ~5 min (window ends)\n'
          '  F7 whenever you notice a stutter\n'
          'Finish with: python scripts/live_session.py --stop '
          f'--session {ev}\n(the game is never terminated by the harness)', flush=True)


def stop(session_dir):
    for name in ('nvidia', 'typeperf', 'marker'):
        pid_file = session_dir / f'pid-{name}.txt'
        if pid_file.is_file():
            subprocess.run(['taskkill', '/PID', pid_file.read_text().strip(), '/T', '/F'],
                           capture_output=True)
            print(f'stopped {name}', flush=True)
    exe = Path(json.loads((session_dir / 'identity.json')
                          .read_text(encoding='utf-8'))['exe'])
    (session_dir / 'identity.json').write_text(json.dumps(
        {**json.loads((session_dir / 'identity.json').read_text(encoding='utf-8')),
         'sha256_stop': sha256(exe)}, indent=1), encoding='utf-8')
    print('collectors stopped; the game keeps running; run.json lands when you close it.',
          flush=True)
    subprocess.run([sys.executable, str(ROOT / 'scripts' / 'live_report.py'),
                    str(session_dir)])


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--runtime', default=str(ROOT / 'out' / 'order1886-runtime.exe'))
    ap.add_argument('--stop', action='store_true')
    ap.add_argument('--session', type=Path)
    args = ap.parse_args()
    if args.stop:
        if not args.session:
            sys.exit('--stop needs --session DIR')
        stop(args.session)
        return
    stamp = datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ')
    start(args.runtime, EV_ROOT / f'live-{stamp}')


if __name__ == '__main__':
    main()
