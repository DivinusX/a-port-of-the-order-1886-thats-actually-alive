#!/usr/bin/env python3
"""Pkg-1A runtime driver (adapted from order1886-issue91-evidence/drive_f1.py).

Runs tools/order1886_graphics_probe.py from the Pkg-1A worktree against a staged runtime with its
own state directory (savedata copied in, never the player's), then plays a list of OPS:
  wait S | tap BUTTON [HOLD] | key KEYSYM [N] (XTest, gamescope's Xwayland only)
  gshot NAME (gamescopectl screenshot: composited game output only, never the desktop)
  resize N INTERVAL (KDE: N window geometry changes of the runtime's window via a KWin script)
  touch PATH | mark TEXT | quit (SIGTERM to the runtime)
"""
import argparse
import ctypes
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

EVID = Path(__file__).resolve().parent
WT = Path.home() / 'Projects/order1886-pkg1a'
SAVES = Path.home() / 'Downloads/Compressed/The Order 1886/user/order1886/savedata'
GAME = Path.home() / 'Documents/PS4/CUSA00785'
SIZES = [(1280, 720), (1600, 900), (1024, 576), (1920, 1080), (1366, 768), (800, 450),
         (1440, 600), (1700, 1000)]
_x = {}
STATE_DIR = []


def xkey(name):
    if not _x:
        x11 = ctypes.CDLL('libX11.so.6'); xtst = ctypes.CDLL('libXtst.so.6')
        x11.XOpenDisplay.restype = ctypes.c_void_p; x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
        x11.XStringToKeysym.restype = ctypes.c_ulong; x11.XStringToKeysym.argtypes = [ctypes.c_char_p]
        x11.XKeysymToKeycode.restype = ctypes.c_ubyte
        x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
        x11.XFlush.argtypes = [ctypes.c_void_p]
        xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
        _x.update(x11=x11, xtst=xtst, dpy=x11.XOpenDisplay(None))
    x11, xtst, dpy = _x['x11'], _x['xtst'], _x['dpy']
    code = x11.XKeysymToKeycode(dpy, x11.XStringToKeysym(name.encode()))
    xtst.XTestFakeKeyEvent(dpy, code, 1, 0); x11.XFlush(dpy); time.sleep(0.08)
    xtst.XTestFakeKeyEvent(dpy, code, 0, 0); x11.XFlush(dpy); time.sleep(0.25)
    return code


def runtime_pid(runtime):
    """The process whose executable is the staged runtime (not the probe or this driver, whose
    command lines also name it)."""
    for entry in Path('/proc').iterdir():
        if entry.name.isdigit():
            try:
                if Path(os.readlink(entry / 'exe')) == Path(runtime):
                    return int(entry.name)
            except OSError:
                continue
    return None


def kwin_resize(pid, w, h, work, step):
    script = work / f'kwin-resize-{step}.js'
    script.write_text(
        'var ws = workspace.windowList();\n'
        'for (var i = 0; i < ws.length; ++i) {\n'
        f'  var c = ws[i]; if (c.pid !== {pid} || !c.normalWindow) continue;\n'
        '  if (c.maximizable) c.setMaximize(false, false);\n'
        f'  var g = c.frameGeometry; c.frameGeometry = {{x: g.x, y: g.y, width: {w}, height: {h}}};\n'
        f'  print("PKG1A-RESIZE {step} {w}x{h} pid {pid}");\n'
        '}\n')
    name = f'pkg1a-resize-{step}'
    loaded = subprocess.run(['qdbus6', 'org.kde.KWin', '/Scripting', 'org.kde.kwin.Scripting.loadScript',
                             str(script), name], capture_output=True, text=True).stdout.strip()
    subprocess.run(['qdbus6', 'org.kde.KWin', f'/Scripting/Script{loaded}', 'org.kde.kwin.Script.run'],
                   capture_output=True)
    subprocess.run(['qdbus6', 'org.kde.KWin', '/Scripting', 'org.kde.kwin.Scripting.unloadScript', name],
                   capture_output=True)
    script.unlink()


def run_ops(ops, pad, work, proc, log, runtime):
    i = 0
    def note(text):
        log.write(f'{time.time():.3f} {text}\n'); log.flush()
    while i < len(ops) and proc.poll() is None:
        op = ops[i]; i += 1
        if op == 'wait':
            time.sleep(float(ops[i])); i += 1
        elif op == 'tap':
            button = ops[i]; i += 1
            hold = 0.15
            if i < len(ops) and ops[i].replace('.', '', 1).isdigit():
                hold = float(ops[i]); i += 1
            pad.write_text(button + '\n'); time.sleep(hold); pad.write_text('\n'); time.sleep(0.15)
            note(f'tap {button}')
        elif op == 'key':
            name = ops[i]; i += 1
            n = 1
            if i < len(ops) and ops[i].isdigit():
                n = int(ops[i]); i += 1
            for _ in range(n):
                code = xkey(name)
            note(f'key {name} x{n} (keycode {code})')
        elif op == 'gshot':
            name = ops[i]; i += 1
            out = work / 'shots' / f'{name}.png'
            r = subprocess.run(['gamescopectl', 'screenshot', str(out)], capture_output=True, text=True)
            note(f'gshot {name} rc={r.returncode}'); time.sleep(1.5)
        elif op == 'resize':
            n, interval = int(ops[i]), float(ops[i + 1]); i += 2
            pid = runtime_pid(runtime)
            note(f'resize start n={n} interval={interval} pid={pid}')
            for step in range(n):
                if proc.poll() is not None or pid is None:
                    break
                w, h = SIZES[step % len(SIZES)]
                kwin_resize(pid, w, h, work, step)
                note(f'resize {step} {w}x{h}')
                time.sleep(interval)
            note('resize end')
        elif op == 'touch':
            Path(ops[i]).touch(); note(f'touch {ops[i]}'); i += 1
        elif op == 'saveini':
            name = ops[i]; i += 1
            shutil.copy2(STATE_DIR[0] / 'runtime.ini', work / f'runtime.ini.{name}')
            note(f'saveini {name}')
        elif op == 'mark':
            note(f'mark {ops[i]}'); i += 1
        elif op == 'quit':
            pid = runtime_pid(runtime)
            note(f'quit (SIGTERM to runtime pid {pid})')
            if pid:
                os.kill(pid, 15)
            return
        else:
            raise SystemExit(f'unknown op {op}')


def main():
    p = argparse.ArgumentParser()
    p.add_argument('run_dir', type=Path)
    p.add_argument('--runtime', type=Path, required=True)
    p.add_argument('--state', type=Path, required=True)
    p.add_argument('--fresh-saves', action='store_true', help='copy savedata in (first run of a state)')
    p.add_argument('--script', required=True)
    p.add_argument('--timeout', type=float, default=300)
    p.add_argument('--env', action='append', default=[])
    p.add_argument('--setting', action='append', default=[])
    p.add_argument('--probe-arg', action='append', default=[])
    p.add_argument('--cache-seed', type=Path)
    a = p.parse_args()
    runtime = a.runtime.resolve()
    run = a.run_dir.resolve()
    work = run.with_name(run.name + '-work')
    (work / 'shots').mkdir(parents=True)
    state = a.state.resolve()
    state.mkdir(parents=True, exist_ok=True)
    STATE_DIR.append(state)
    if a.fresh_saves:
        assert not (state / 'savedata').exists()
        shutil.copytree(SAVES, state / 'savedata')
    pad = work / 'pad.txt'; pad.write_text('')
    cmd = [sys.executable, str(WT / 'tools/order1886_graphics_probe.py'), '--game-dir', str(GAME),
           '--runtime', str(runtime), '--state-dir', str(state), '--output-dir', str(run),
           '--timeout', str(a.timeout), '--env', f'ORDER1886_PAD_FILE={pad}']
    for e in a.env:
        cmd += ['--env', e]
    for s in a.setting:
        cmd += ['--setting', s]
    if a.cache_seed:
        cmd += ['--cache-seed', str(a.cache_seed)]
    cmd += a.probe_arg
    with open(work / 'driver.log', 'w') as log:
        log.write(f'{time.time():.3f} start {" ".join(cmd)}\n'); log.flush()
        proc = subprocess.Popen(cmd, cwd=WT)
        try:
            run_ops(a.script.split(), pad, work, proc, log, runtime)
            rc = proc.wait()
        finally:
            if proc.poll() is None:
                proc.terminate()
        log.write(f'{time.time():.3f} probe exit {rc}\n')
        if (state / 'runtime.ini').exists():
            shutil.copy2(state / 'runtime.ini', work / 'runtime.ini.after')
    print('probe exit', rc)


if __name__ == '__main__':
    main()
