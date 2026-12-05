"""Passive key markers + on-screen status box for the live profiling session.

Install a WH_KEYBOARD_LL hook (events are passed through untouched - the game never sees
F7/F8/F10 differently and focus is never taken) and show a click-through topmost status
box (WS_EX_TRANSPARENT + WS_EX_NOACTIVATE) confirming what each key did.

    python scripts/live_marker.py <markers.txt> [<session_dir>]

    F8   start / stop the measurement window (logged as F8 lines)
    F7   stutter mark (logged as F7 lines)
    F10  "capture this frame": logs a CAPTURE line and saves a client-area window shot
         into <session_dir>/captures/ (for UI-glitch classification during gameplay)
"""
import ctypes
import sys
import threading
import time
from ctypes import wintypes
from pathlib import Path

user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32
gdi32 = ctypes.windll.gdi32
user32.DefWindowProcW.restype = ctypes.c_ssize_t
user32.DefWindowProcW.argtypes = [wintypes.HWND, wintypes.UINT,
                                  wintypes.WPARAM, wintypes.LPARAM]

out = open(sys.argv[1], 'a', buffering=1)
CAPTURES = Path(sys.argv[2]) / 'captures' if len(sys.argv) > 2 else None
RUNTIME_HINT = 'order1886-runtime'


def qpc_ns():
    c = ctypes.c_int64()
    kernel32.QueryPerformanceFrequency(ctypes.byref(c))
    v = ctypes.c_int64()
    kernel32.QueryPerformanceCounter(ctypes.byref(v))
    return int(v.value * 1_000_000_000 / c.value)


state = {'run_t0': None, 'last_f7': 0.0, 'marks': 0, 'done_s': None, 'last_cap': 0.0}
capture_evt = threading.Event()

# ---- window shot (client area only, in-front enforced by window_shot) ----
def find_runtime_exe():
    """Lowercased exe path of the visible order1886-runtime window, via its PID."""
    found = []
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    kernel32.OpenProcess.restype = wintypes.HANDLE
    kernel32.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]

    CB = ctypes.WINFUNCTYPE(ctypes.c_bool, wintypes.HWND, wintypes.LPARAM)

    def cb(hwnd, _):
        if not user32.IsWindowVisible(hwnd):
            return True
        pid = wintypes.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
        if pid.value == 0:
            return True
        h = kernel32.OpenProcess(0x1000, False, pid.value)  # QUERY_LIMITED_INFORMATION
        if not h:
            return True
        try:
            buf = ctypes.create_unicode_buffer(1024)
            size = wintypes.DWORD(len(buf))
            if kernel32.QueryFullProcessImageNameW(h, 0, buf, ctypes.byref(size)):
                if 'order1886-runtime' in buf.value.lower():
                    found.append((hwnd, buf.value.lower()))
        finally:
            kernel32.CloseHandle(h)
        return True

    cb_fn = CB(cb)
    user32.EnumWindows(cb_fn, 0)
    if not found:
        return None
    # largest visible window wins
    def area(item):
        r = wintypes.RECT()
        user32.GetWindowRect(item[0], ctypes.byref(r))
        return max(0, r.right - r.left) * max(0, r.bottom - r.top)
    return max(found, key=area)[1]


def shot_worker():
    if CAPTURES is None:
        return
    try:
        sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
        import order1886_step1_evidence as ev
    except Exception as e:
        out.write(f'CAPTURE-UNAVAILABLE,{e}\n')
        return
    CAPTURES.mkdir(parents=True, exist_ok=True)
    exe = None
    while True:
        if not capture_evt.wait(1.0):
            continue
        capture_evt.clear()
        if exe is None:
            exe = find_runtime_exe()
        if exe is None:
            out.write(f'CAPTURE,NO-WINDOW,{qpc_ns()}\n')
            continue
        name = CAPTURES / f'cap-{time.time_ns()}.png'
        # The status box is topmost and would veto the shot: hide it for the capture.
        user32.ShowWindow(wnd, 0)  # SW_HIDE
        time.sleep(0.15)
        try:
            ev.window_shot(exe, str(name))
            out.write(f'CAPTURE,{qpc_ns()},{time.time_ns()},{name.name}\n')
        except Exception as e:
            out.write(f'CAPTURE-ERROR,{e}\n')
        finally:
            user32.ShowWindow(wnd, 4)  # SW_SHOWNOACTIVATE


# ---- status window ----
class WNDCLASS(ctypes.Structure):
    _fields_ = [('style', wintypes.UINT), ('lpfnWndProc', ctypes.c_void_p),
                ('cbClsExtra', ctypes.c_int), ('cbWndExtra', ctypes.c_int),
                ('hInstance', wintypes.HINSTANCE), ('hIcon', ctypes.c_void_p),
                ('hCursor', ctypes.c_void_p), ('hbrBackground', ctypes.c_void_p),
                ('lpszMenuName', wintypes.LPCWSTR), ('lpszClassName', wintypes.LPCWSTR)]


WNDPROC = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, wintypes.HWND, wintypes.UINT,
                             wintypes.WPARAM, wintypes.LPARAM)


class PAINTSTRUCT(ctypes.Structure):
    _fields_ = [('hdc', wintypes.HDC), ('fErase', wintypes.BOOL),
                ('rcLeft', ctypes.c_long), ('rcTop', ctypes.c_long),
                ('rcRight', ctypes.c_long), ('rcBottom', ctypes.c_long),
                ('fRestore', wintypes.BOOL), ('rcUpdate_l', ctypes.c_long),
                ('rcUpdate_t', ctypes.c_long), ('rcUpdate_r', ctypes.c_long),
                ('rcUpdate_b', ctypes.c_long)]


SW, SH = 430, 96
COLORS = {'armed': 0x00E5E5, 'run': 0x00FF66, 'mark': 0x0000FF, 'done': 0x00B3FF}


def fmt(s):
    m, sec = divmod(int(s), 60)
    return f'{m}:{sec:02d}'


wnd = None


def paint():
    ps = PAINTSTRUCT()
    hdc = user32.BeginPaint(wnd, ctypes.byref(ps))
    rect = wintypes.RECT(0, 0, SW, SH)
    brush = gdi32.CreateSolidBrush(0x14141E)
    user32.FillRect(hdc, ctypes.byref(rect), brush)
    gdi32.DeleteObject(brush)
    gdi32.SetBkMode(hdc, 1)  # TRANSPARENT
    font = gdi32.CreateFontW(-19, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 0, 49, 'Segoe UI')
    old = gdi32.SelectObject(hdc, font)
    now = time.time()
    if state['run_t0'] is None and state['done_s'] is None:
        gdi32.SetTextColor(hdc, COLORS['armed'])
        text = 'PROFILER ARMED\npress F8 to START the 5:00 window'
    elif state['run_t0'] is not None:
        gdi32.SetTextColor(hdc, COLORS['run'])
        el = now - state['run_t0']
        line2 = f'F7 marks: {state["marks"]}   F10 capture   F8 = stop'
        if now - state['last_f7'] < 1.2:
            gdi32.SetTextColor(hdc, COLORS['mark'])
            line2 = '>> STUTTER MARKED <<   ' + line2
        if now - state['last_cap'] < 2.0:
            gdi32.SetTextColor(hdc, COLORS['done'])
            line2 = 'FRAME CAPTURED   ' + line2
        text = f'RECORDING  {fmt(el)} / 5:00\n{line2}'
    else:
        gdi32.SetTextColor(hdc, COLORS['done'])
        text = (f'WINDOW SAVED {fmt(state["done_s"])} ({state["marks"]} marks)\n'
                'press F8 to record again')
    rect2 = wintypes.RECT(12, 8, SW - 6, SH)
    user32.DrawTextW(hdc, text, -1, ctypes.byref(rect2), 0)
    gdi32.SelectObject(hdc, old)
    gdi32.DeleteObject(font)
    user32.EndPaint(wnd, ctypes.byref(ps))


@WNDPROC
def wnd_proc(h, msg, w, l):
    if msg == 0x000F:  # WM_PAINT
        paint()
        return 0
    if msg == 0x0113:  # WM_TIMER
        user32.InvalidateRect(h, None, False)
        return 0
    return user32.DefWindowProcW(h, msg, w, l)


hinst = kernel32.GetModuleHandleW(None)
cls = WNDCLASS(0, ctypes.cast(wnd_proc, ctypes.c_void_p), 0, 0, hinst, None, None,
               None, None, 'OrderLiveStatus')
user32.RegisterClassW(ctypes.byref(cls))
WS_EX_LAYERED, WS_EX_TRANSPARENT, WS_EX_TOPMOST, WS_EX_NOACTIVATE = 0x080000, 0x20, 0x8, 0x08000000
WS_POPUP = 0x80000000
wnd = user32.CreateWindowExW(
    WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE,
    'OrderLiveStatus', 'live', WS_POPUP, 18, 64, SW, SH, None, None, hinst, None)
user32.SetLayeredWindowAttributes(wnd, 0, 232, 0x2)  # LWA_ALPHA
user32.ShowWindow(wnd, 4)  # SW_SHOWNOACTIVATE
user32.SetTimer(wnd, 1, 400, None)

# ---- keyboard hook ----
WM_KEYDOWN, WM_SYSKEYDOWN, HC_ACTION = 0x0100, 0x0104, 0
F7, F8, F10 = 0x76, 0x77, 0x79


class KBSTRUCT(ctypes.Structure):
    _fields_ = [('vkCode', wintypes.DWORD), ('scanCode', wintypes.DWORD),
                ('flags', wintypes.DWORD), ('time', wintypes.DWORD),
                ('dwExtraInfo', ctypes.c_void_p)]


HOOKPROC = ctypes.WINFUNCTYPE(ctypes.c_long, ctypes.c_int, wintypes.WPARAM,
                              wintypes.LPARAM)


def hook_cb(code, wparam, lparam):
    if code == HC_ACTION and wparam in (WM_KEYDOWN, WM_SYSKEYDOWN):
        vk = ctypes.cast(lparam, ctypes.POINTER(KBSTRUCT)).contents.vkCode
        if vk in (F7, F8, F10):
            key = 'F%d' % (vk - 0x6F)
            out.write('%s,%d,%d\n' % (key, qpc_ns(), time.time_ns()))
            now = time.time()
            if vk == F7:
                state['last_f7'] = now
                state['marks'] += 1
            elif vk == F10:
                state['last_cap'] = now
                if CAPTURES is not None:
                    capture_evt.set()
            else:
                if state['run_t0'] is None:
                    state['run_t0'] = now
                    state['done_s'] = None
                    state['marks'] = 0
                else:
                    state['done_s'] = now - state['run_t0']
                    state['run_t0'] = None
    return user32.CallNextHookEx(None, code, wparam, lparam)


hook_fn = HOOKPROC(hook_cb)
user32.SetWindowsHookExW(13, hook_fn, None, 0)
out.write('LISTENING,%d,%d\n' % (qpc_ns(), time.time_ns()))

if CAPTURES is not None:
    threading.Thread(target=shot_worker, daemon=True).start()

msg = wintypes.MSG()
while user32.GetMessageW(ctypes.byref(msg), None, 0, 0):
    user32.TranslateMessage(ctypes.byref(msg))
    user32.DispatchMessageW(ctypes.byref(msg))
