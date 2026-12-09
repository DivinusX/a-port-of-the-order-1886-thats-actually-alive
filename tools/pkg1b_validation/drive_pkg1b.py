"""Pkg-1B evidence driver: a real launcher Play (launcher.order1886_worker, the backend the Go
launcher runs) in an isolated state directory, inside gamescope headless.

  drive_pkg1b.py STATE WORK OPS...
  OPS: wait S | key KEYSYM [N] (XTest on gamescope's Xwayland) | gshot NAME (gamescopectl: the
       composited game output only, never the desktop) | ini NAME (copy STATE/runtime.ini and
       settings.json) | stop (the launcher's own session.stop) | exit (wait for the session)

The state directory must not be the player's user/order1886. Runs that need the default game folder
(no settings.json) need it to resolve from the installation (order1886.default_game_dir).
"""
import ctypes
import json
import shutil
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from launcher import order1886_worker as worker  # noqa: E402


def xkey(name, count=1):
    x11 = ctypes.CDLL('libX11.so.6')
    xtst = ctypes.CDLL('libXtst.so.6')
    x11.XOpenDisplay.restype = ctypes.c_void_p
    x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
    x11.XStringToKeysym.restype = ctypes.c_ulong
    x11.XFlush.argtypes = [ctypes.c_void_p]
    xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
    dpy = x11.XOpenDisplay(None)
    code = x11.XKeysymToKeycode(dpy, x11.XStringToKeysym(name.encode()))
    for _ in range(count):
        xtst.XTestFakeKeyEvent(dpy, code, 1, 0); x11.XFlush(dpy); time.sleep(0.08)
        xtst.XTestFakeKeyEvent(dpy, code, 0, 0); x11.XFlush(dpy); time.sleep(0.25)


def main():
    state, work, ops = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(), sys.argv[3:]
    assert 'user/order1886' not in str(state), 'never the player state'
    (work / 'shots').mkdir(parents=True, exist_ok=True)
    log = (work / 'driver.log').open('a')

    def note(text):
        log.write(f'{time.time():.3f} {text}\n'); log.flush()

    app = worker.Worker(state, ROOT)
    note(f'settings.json before Play: {(state / "settings.json").exists()}')
    note(f'start {json.dumps(app.dispatch("session.start", {"mode": "play"}))}')
    i = 0
    while i < len(ops):
        op = ops[i]; i += 1
        if op == 'wait':
            time.sleep(float(ops[i])); i += 1
        elif op == 'key':
            name, count = ops[i], 1; i += 1
            if i < len(ops) and ops[i].isdigit():
                count = int(ops[i]); i += 1
            note(f'key {name} x{count}'); xkey(name, count)
        elif op == 'gshot':
            out = work / 'shots' / f'{ops[i]}.png'; i += 1
            r = subprocess.run(['gamescopectl', 'screenshot', str(out)], capture_output=True, text=True)
            time.sleep(1.5); note(f'gshot {out.name} rc={r.returncode}')
        elif op == 'ini':
            name = ops[i]; i += 1
            for source in ('runtime.ini', 'settings.json'):
                if (state / source).exists():
                    shutil.copy2(state / source, work / f'{source}.{name}')
            note(f'ini {name}')
        elif op == 'stop':
            note(f'stop {json.dumps(app.dispatch("session.stop", {}))}')
        elif op == 'exit':
            break
        if not app.busy:
            note('session ended early'); break
    deadline = time.time() + 120
    while app.busy and time.time() < deadline:
        time.sleep(0.5)
    note(f'session busy={app.busy} last_exit={app.last_exit} log={app.logfile}')
    for source in ('runtime.ini', 'settings.json'):
        if (state / source).exists():
            shutil.copy2(state / source, work / f'{source}.after')
    return 0 if not app.busy else 1


if __name__ == '__main__':
    raise SystemExit(main())
