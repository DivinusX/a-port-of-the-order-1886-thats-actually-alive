"""F1 regression gate on the deferred-flush build (60 FPS, continue route).

Text-based checks only (region luminance, ini contents, log lines) — no image uploads.
Sequence: F1 open/close x3 -> Insert alias check -> tab navigation + FPS toggle ->
F9 overlay -> exit with the menu open -> restart and verify persistence.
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
EV = Path(r'C:/Projects/order1886-perf-evidence/f1gate-defer2')
RT = str((ROOT / 'out' / 'order1886-runtime.exe').resolve())  # backslashes: window matching
STATE = Path(r'C:/Projects/order1886-perf-evidence/state-head')
SNAP = Path(r'C:/Projects/order1886-perf-evidence/save-snapshot')
SEED = Path(r'C:/Projects/order1886-perf-evidence/head60-guard1-warm/probe/gpu')
GAME = Path(r'C:/Users/jcipa/Downloads/Compressed/CUSA00785')

sd.ev.SCANCODES.update(insert=0x52, f1=0x3B, f9=0x43)
sd.ev.EXTENDED.add('insert')

if EV.exists():
    sys.exit(f'{EV} exists')
EV.mkdir(parents=True)

PANEL = (0.68, 0.06, 0.99, 0.94)  # the F1 menu occupies the right side
PILL = (0.78, 0.02, 0.99, 0.16)   # the F9 performance pill: top-right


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
           '--runtime', RT, '--timeout', str(timeout), '--frame-rate', '60',
           '--render-width', '1920', '--setting', 'vsync=1', '--setting', 'in_game_menu=true',
           '--env', 'ORDER1886_FRAME_STATS=1', '--cache-seed', str(SEED)]
    return subprocess.Popen(cmd, cwd=ROOT)


def route():
    sd.main([RT, 'wait', '40', 'menu', 'wait', '2', 'key', 'space', '0.5', 'wait', '50',
             'until', '120', '25'])


def ini_text():
    for cand in (STATE / 'runtime-menu.ini', STATE / 'user' / 'runtime-menu.ini'):
        if cand.is_file():
            return cand.read_text(encoding='utf-8', errors='replace').splitlines()[:14]
    return 'MISSING'


results = {}

# --- Run 1: gameplay, full F1 sequence, exit with the menu open.
if (STATE / 'savedata').exists():
    shutil.rmtree(STATE / 'savedata')
shutil.copytree(SNAP, STATE / 'savedata')
p1 = probe('run1', 330)
route()
results['base_right_mean'] = region(shot('base.png'), PANEL)
opens, closes = [], []
for i in range(3):
    key('f1')
    opens.append(region(shot(f'f1-open-{i}.png'), PANEL))
    key('f1')
    closes.append(region(shot(f'f1-close-{i}.png'), PANEL))
key('insert')  # documented alias
results['insert_open_mean'] = region(shot('insert-open.png'), PANEL)
key('insert')
results['panel_open_mean'] = opens
results['panel_close_mean'] = closes
# Navigate: open, move through settings, toggle one, close.
key('f1')
for k in ['k', 'k', 'l', 'l', 'space']:
    key(k)
shot('f1-after-nav.png')
key('f1')
# F9 overlay toggle.
pre_f9 = region(shot('pre-f9.png'), PILL)
key('f9')
time.sleep(2)
post_f9 = region(shot('post-f9.png'), PILL)
results['f9_region'] = [pre_f9, post_f9]
# Exit with the menu open.
key('f1')
time.sleep(1.5)
shot('exit-with-menu.png')
user32 = ctypes.windll.user32
hwnd = sd.ev.runtime_window(RT)
results['hwnd_found'] = bool(hwnd)
if hwnd:
    user32.PostMessageW(hwnd, 0x0010, 0, 0)  # WM_CLOSE, like clicking the X
p1.wait(timeout=420)
results['ini_after_run1'] = ini_text()
r1 = json.loads((EV / 'run1' / 'run.json').read_text(encoding='utf-8'))
results['run1_exit'] = [r1.get('exit_code'), r1.get('status')]

# --- Run 2: restart, verify persistence and the menu still opens.
p2 = probe('run2', 220)
route()
key('f1')
results['run2_panel_open_mean'] = region(shot('run2-f1-open.png'), PANEL)
key('f1')
results['ini_after_run2'] = ini_text()
hwnd = sd.ev.runtime_window(RT)
if hwnd:
    user32.PostMessageW(hwnd, 0x0010, 0, 0)
p2.wait(timeout=420)
r2 = json.loads((EV / 'run2' / 'run.json').read_text(encoding='utf-8'))
results['run2_exit'] = [r2.get('exit_code'), r2.get('status')]

(EV / 'f1gate-results.json').write_text(json.dumps(results, indent=1), encoding='utf-8')
print(json.dumps(results, indent=1))
