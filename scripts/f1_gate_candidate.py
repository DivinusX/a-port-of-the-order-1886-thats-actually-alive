"""Candidate F1 + cache-persistence regression gate (R1/R2 build 3950284).

Adapted from f1_gate_blit.py. Exercises the R2 NORMAL-exit path (WM_CLOSE, not a kill):
F1 open/close x3, Insert alias, a settings toggle, F9 pill, exit with the menu open, then a
restart verifying persistence and that the menu still opens. Captures the R1/R2 diagnostic
counters, cache-blob file counts, and shutdown hang/crash markers.
"""
import ctypes
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / 'tools'
sys.path.insert(0, str(TOOLS))
import order1886_scene_driver as sd  # noqa: E402
from PIL import Image, ImageStat  # noqa: E402

ROOT = Path(r'C:/Projects/a-port-of-the-order-1886-thats-actually-alive')
EV = Path(r'C:/Projects/order1886-perf-evidence/f1gate-candidate')
RT = str((ROOT / 'out' / 'order1886-runtime.exe').resolve()).lower()
STATE = Path(r'C:/Projects/order1886-perf-evidence/state-head')
SNAP = Path(r'C:/Projects/order1886-perf-evidence/save-snapshot')
SEED = Path(r'C:/Projects/order1886-perf-evidence/head60-guard1-warm/probe/gpu')
GAME = Path(r'C:/Users/jcipa/Downloads/Compressed/CUSA00785')

sd.ev.SCANCODES.update(insert=0x52, f1=0x3B, f9=0x43)
sd.ev.EXTENDED.add('insert')

if EV.exists():
    sys.exit(f'{EV} exists')
EV.mkdir(parents=True)

PANEL = (0.68, 0.06, 0.99, 0.94)
PILL = (0.78, 0.02, 0.99, 0.16)
user32 = ctypes.windll.user32


def region(path, frac):
    try:
        img = Image.open(path).convert('L')
        w, h = img.size
        box = tuple(int(f * (w if i % 2 == 0 else h)) for i, f in enumerate(frac))
        return round(ImageStat.Stat(img.crop(box)).mean[0], 1)
    except (OSError, ValueError):
        return -1


def shot(name):
    p = EV / name
    sd.focus(RT)
    sd.ev.window_shot(RT, str(p))
    return p


def key(k, hold=0.15):
    sd.press(k, RT, hold)
    time.sleep(0.8)


def probe(label, timeout):
    cmd = [sys.executable, str(TOOLS / 'order1886_graphics_probe.py'),
           '--game-dir', str(GAME), '--state-dir', str(STATE), '--output-dir', str(EV / label),
           '--runtime', str(Path(RT).resolve()), '--timeout', str(timeout), '--frame-rate', '60',
           '--render-width', '1920', '--setting', 'vsync=1', '--setting', 'in_game_menu=true',
           '--env', 'ORDER1886_FRAME_STATS=', '--env', 'ORDER1886_BLOB_INDEX=1',
           '--env', 'ORDER1886_BLOB_INDEX_STATS=1', '--cache-seed', str(SEED), '--fatal-dump']
    return subprocess.Popen(cmd, cwd=ROOT)


def route():
    sd.main([RT, 'wait', '40', 'menu', 'wait', '2', 'key', 'space', '0.5', 'wait', '55',
             'until', '120', '25'])


def ini_text():
    ini = STATE / 'runtime.ini'
    return ini.read_text(encoding='utf-8', errors='replace').splitlines() if ini.is_file() else ['MISSING']


def cache_diag(label):
    out = {}
    log = EV / label / 'native.log'
    rj = EV / label / 'run.json'
    if rj.is_file():
        r = json.loads(rj.read_text(encoding='utf-8'))
        out['exit_code'] = r.get('exit_code')
        out['status'] = r.get('status')
        out['window_closed'] = r.get('window_closed_by_user')
    if log.is_file():
        txt = log.read_text(encoding='utf-8', errors='replace')
        out['crash_markers'] = [m for m in ('Device lost', 'ring gfx timeout', 'Fatal',
                                            'exit 3', 'abort') if m in txt]
        out['cache_io_lines'] = [l.strip() for l in txt.splitlines()
                                 if l.startswith('Cache IO:')][-1:]
        out['blob_index_lines'] = [l.strip() for l in txt.splitlines()
                                   if l.startswith('Blob index:')][-1:]
    cdir = EV / label / 'probe' / 'gpu' / 'cache'
    if cdir.is_dir():
        blobs = list(cdir.rglob('*.key')) + list(cdir.rglob('*.spv')) + \
            list(cdir.rglob('*.meta')) + list(cdir.rglob('*.bin'))
        out['cache_blob_files'] = len(blobs)
        out['tmp_leftovers'] = len(list(cdir.rglob('*.tmp')))
    return out


results = {}
if (STATE / 'savedata').exists():
    shutil.rmtree(STATE / 'savedata')
shutil.copytree(SNAP, STATE / 'savedata')
results['ini_before_run1'] = ini_text()[:10]

# --- Run 1: gameplay, full F1 sequence, NORMAL exit with the menu open.
p1 = probe('run1', 330)
route()
results['base_right_mean'] = region(shot('base.png'), PANEL)
opens, closes = [], []
for i in range(3):
    key('f1')
    opens.append(region(shot(f'f1-open-{i}.png'), PANEL))
    key('f1')
    closes.append(region(shot(f'f1-close-{i}.png'), PANEL))
key('insert')
results['insert_open_mean'] = region(shot('insert-open.png'), PANEL)
key('insert')
results['panel_open_mean'] = opens
results['panel_close_mean'] = closes
key('f1')
for k in ['k', 'k', 'l', 'l', 'space']:
    key(k)
shot('f1-after-nav.png')
key('f1')
pre_f9 = region(shot('pre-f9.png'), PILL)
key('f9')
time.sleep(2)
results['f9_region'] = [pre_f9, region(shot('post-f9.png'), PILL)]
key('f1')  # exit with the menu open
time.sleep(1.5)
shot('exit-with-menu.png')
hwnd = sd.ev.runtime_window(RT)
results['hwnd_found'] = bool(hwnd)
close_t0 = time.time()
if hwnd:
    user32.PostMessageW(hwnd, 0x0010, 0, 0)
p1.wait(timeout=420)
results['run1_close_to_exit_s'] = round(time.time() - close_t0, 1)
results['run1_cache'] = cache_diag('run1')
results['ini_after_run1'] = ini_text()

# --- Run 2: restart, verify persistence + menu opens + warm-up reuse.
p2 = probe('run2', 240)
route()
key('f1')
results['run2_panel_open_mean'] = region(shot('run2-f1-open.png'), PANEL)
key('f1')
results['ini_after_run2'] = ini_text()
run2_log = (EV / 'run2' / 'native.log').read_text(encoding='utf-8', errors='replace') \
    if (EV / 'run2' / 'native.log').is_file() else ''
results['run2_overlay_line'] = next((l for l in run2_log.splitlines()
                                    if l.startswith('Overlay:')), None)
results['run2_warmup_line'] = next((l for l in run2_log.splitlines()
                                   if 'Pipeline warm-up:' in l), None)
hwnd = sd.ev.runtime_window(RT)
close_t0 = time.time()
if hwnd:
    user32.PostMessageW(hwnd, 0x0010, 0, 0)
p2.wait(timeout=420)
results['run2_close_to_exit_s'] = round(time.time() - close_t0, 1)
results['run2_cache'] = cache_diag('run2')

(EV / 'f1gate-candidate-results.json').write_text(json.dumps(results, indent=1), encoding='utf-8')
print(json.dumps(results, indent=1))
