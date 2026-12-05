"""ETW stall analyzer: map WPR trace events onto frame-trace stall windows and
classify where forward progress stopped. Streaming single pass (bounded memory).

    python scripts/etw_analyze.py <capture_dir> [run_dir]

Inputs: <capture>/stalls*.etl (WPR), <run>/probe/frame-trace.csv, <run>/markers.txt.
Outputs: <run>/stall_analysis.json + console summary. Symbolizes runtime IPs with
llvm-addr2line; guest JIT IPs stay unresolved and are labeled as such.
"""
import bisect
import csv
import json
import subprocess
import sys
from collections import Counter, defaultdict
from ctypes import POINTER  # noqa: F401  (kept minimal)
from pathlib import Path

CAP = Path(sys.argv[1])
RUN = CAP / (sys.argv[2] if len(sys.argv) > 2 else 'run1')
STALL_MS = 150.0
A2 = Path(r'C:\msys64\clang64\bin\llvm-addr2line.exe')
EXE = Path(r'C:\Projects\a-port-of-the-order-1886-thats-actually-alive\out\order1886-runtime.exe')
IMAGE_BASE = 0x140000000

# ---------- boot alignment: trace QPC-ns <-> ETL FILETIME (100 ns) ----------
import ctypes
import time as _t
k32 = ctypes.windll.kernel32
u64 = ctypes.c_uint64()
k32.GetTickCount64.restype = ctypes.c_ulonglong
up_ms = k32.GetTickCount64()
i64 = ctypes.c_int64()
fq = ctypes.c_int64()
k32.QueryPerformanceFrequency(ctypes.byref(fq))
k32.QueryPerformanceCounter(ctypes.byref(i64))
QPC_AT_BOOT = i64.value - int(up_ms * 1e3 * 1e6 / fq.value)
FT_AT_BOOT = int((_t.time() + 11644473600) * 1e7) - int(up_ms * 1e4)

def ft_of(qns):
    return FT_AT_BOOT + int((qns - QPC_AT_BOOT) / (fq.value / 1e9) / 100)

# ---------- stall windows from the frame trace ----------
guest = []
for row in open(RUN / 'probe/frame-trace.csv', encoding='utf-8'):
    p = row.split(',')
    if p[0] == 'guest_flip':
        guest.append(int(p[1]))
iv = [(guest[i] - guest[i - 1]) / 1e6 for i in range(1, len(guest))]
stalls = [(guest[i], v) for i, v in enumerate(iv, 1) if v > STALL_MS]
print(f'guest flips {len(guest)}, stalls >{STALL_MS:.0f} ms: {len(stalls)}')

PAD = int(0.10 * 1e7)  # 100 ms of context before/after
wins = sorted((ft_of(t - int(v * 1e6)) - PAD, ft_of(t) + PAD, v) for t, v in stalls)
w_starts = [w[0] for w in wins]
# control windows: 3 x 300 ms spans with no stall nearby
controls = []
for probe_i in (2000, 5000, 8000):
    if probe_i < len(guest):
        a, b = ft_of(guest[probe_i]), ft_of(guest[probe_i]) + 3_000_000  # 300 ms in 100ns
        if all(b < w0 or a > w1 for w0, w1, _ in wins):
            controls.append((a, b))

def which(t):
    i = bisect.bisect_right(w_starts, t) - 1
    if 0 <= i and t <= wins[i][1]:
        return i
    return None

# ---------- export ETL ----------
etl = next(CAP.glob('stalls*.etl'), None)
if etl is None:
    sys.exit('no stalls*.etl in capture dir')
dump = CAP / 'csv'
if not (dump / 'dump.csv').is_file():
    dump.mkdir(exist_ok=True)
    subprocess.run(['tracerpt', str(etl), '-o', str(dump / 'dump.csv'), '-of', 'CSV'],
                   check=False)
    for f in dump.glob('*summary*'):
        print('SUMMARY:', f.read_text(errors='replace')[:800].replace('\n', ' | '))

# ---------- single streaming pass ----------
w_tid_samples = defaultdict(Counter)      # win -> tid -> count
w_tid_ips = defaultdict(Counter)          # win -> (tid, ip) -> count
w_csw = defaultdict(Counter)              # win -> (tid, reason) -> count
w_ready = defaultdict(Counter)            # win -> tid -> ready-delay 100ns accumulated
w_files = defaultdict(Counter)            # win -> file basename -> count (slow ops)
w_hard = defaultdict(int)
c_tid_samples = Counter()
kinds = Counter()
n_rows = 0

with open(dump / 'dump.csv', encoding='utf-8', errors='replace') as f:
    rd = csv.reader(f)
    head = next(rd)
    hidx = {h: i for i, h in enumerate(head)}

    def g(r, *names):
        for n in names:
            i = hidx.get(n)
            if i is not None and i < len(r) and r[i]:
                return r[i]
        return None

    def num(s):
        try:
            return int(s)
        except (TypeError, ValueError):
            return None

    for r in rd:
        if len(r) < 2:
            continue
        n_rows += 1
        ev = (g(r, 'Event') or g(r, 'EventName') or g(r, 'Keywords') or '?').strip()
        kinds[ev] += 1
        if ev not in ('SampledProfile', 'CSwitch', 'Create', 'Read', 'Write',
                      'Query', 'SetDelete', 'HardFault', 'PageFault'):
            continue
        t = num(g(r, 'Timestamp', 'System: Utc Time', '#Timestamp',
                  'System: Time Clock'))
        if t is None:
            continue
        wi = which(t)
        ci = None
        for k, (ca, cb) in enumerate(controls):
            if ca <= t <= cb:
                ci = k
                break
        if wi is None and ci is None:
            continue
        tid = g(r, 'Thread ID', 'TID', 'System: Thread Id') or '?'
        if ev == 'SampledProfile':
            ip = g(r, 'InstructionPtr', 'Instruction Pointer', 'Address')
            if wi is not None:
                w_tid_samples[wi][tid] += 1
                if ip:
                    w_tid_ips[wi][(tid, ip)] += 1
            elif ci is not None:
                c_tid_samples[ci][tid] += 1
        elif ev == 'CSwitch':
            reason = (g(r, 'WaitReason', 'NewThread Wait Reason', 'NewThreadWaitReason')
                      or '?')
            ready = num(g(r, 'ReadyTime', 'WaitTime', 'Ready Time'))
            if wi is not None:
                w_csw[wi][(tid, reason)] += 1
                if ready and 1000 < ready < 10**8:
                    w_ready[wi][tid] += ready
        elif wi is not None and ev in ('Create', 'Read', 'Write', 'Query', 'SetDelete'):
            delta = num(g(r, 'TimeDelta', 'IoTimeDelta', 'IOPacket_TimeDeltaCreate',
                          'IOPacket_TimeDeltaRead', 'IOPacket_TimeDeltaWrite'))
            if delta and 50_000 < delta < 10**9:  # 5 ms .. 100 s in 100 ns units
                nm = g(r, 'Filename', 'Name') or '?'
                w_files[wi][Path(nm).name[:60] if nm != '?' else '?'] += 1
        elif ev in ('HardFault', 'PageFault') and wi is not None:
            w_hard[wi] += 1

print(f'csv rows scanned: {n_rows}')
print('event kinds:', [k for k, _ in kinds.most_common(10)])

# ---------- symbolize ----------
def symbolize(ipset):
    out = {}
    ips = sorted(ipset)
    for i in range(0, len(ips), 200):
        chunk = ips[i:i + 200]
        args = [str(A2), '-f', '-C', '-e', str(EXE)]
        args += [hex(IMAGE_BASE + int(x, 16)) for x in chunk]
        try:
            res = subprocess.run(args, capture_output=True, text=True, timeout=180).stdout.splitlines()
            for ip, fn in zip(chunk, res[0::2]):
                out[ip] = fn if fn and fn != '??' else 'UNRESOLVED (guest JIT / driver)'
        except Exception as exc:  # noqa: BLE001
            for ip in chunk:
                out[ip] = f'SYMBOLIZE-FAILED ({exc})'
    return out

all_ips = {ip for c in w_tid_ips.values() for (_t, ip) in c}
sym = symbolize(all_ips) if all_ips and A2.is_file() else {}

report = []
for k, (a, b, v) in enumerate(wins):
    tops = w_tid_samples[k].most_common(4)
    stacks = []
    for (tid, ip), n in w_tid_ips[k].most_common(8):
        stacks.append({'tid': tid, 'ip': ip, 'n': n,
                       'symbol': sym.get(ip, 'unresolved/not-in-exe')})
    report.append({
        'window_ft': [a, b], 'stall_ms': round((b - a) * 100 / 1e6, 1),
        'cpu_samples_by_tid': tops,
        'top_stacks': stacks,
        'wait_reasons': w_csw[k].most_common(6),
        'ready_delay_100ns': w_ready[k].most_common(3),
        'slow_file_ops': w_files[k].most_common(6),
        'hard_faults': w_hard[k],
        'control_threads': [c_tid_samples[c].most_common(3) for c in range(len(controls))],
    })

(RUN / 'stall_analysis.json').write_text(json.dumps(report, indent=1, default=str),
                                         encoding='utf-8')
for r in report:
    print(f"\n== stall {r['stall_ms']} ms ==")
    print('  cpu samples by tid:', r['cpu_samples_by_tid'])
    print('  waits:', r['wait_reasons'][:4])
    print('  ready delay:', r['ready_delay_100ns'][:2], '| slow files:', r['slow_file_ops'][:3],
          '| hard faults:', r['hard_faults'])
    for s in r['top_stacks'][:4]:
        print(f"   tid {s['tid']} {s['n']}x {s['symbol'][:100]}")
