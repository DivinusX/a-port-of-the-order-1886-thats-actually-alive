"""ETW stall analyzer: correlate the WPR trace with the frame trace and classify
where forward progress stopped for each >150 ms gameplay stall.

Inputs (in the capture dir): stalls.etl (WPR), run1/probe/frame-trace.csv,
run1/probe/native.log, run1/metrics.json.
Run: python scripts/etw_analyze.py <capture_dir>
Exports CSVs via tracerpt (built-in), then classifies. Symbolizes runtime
addresses via llvm-addr2line when available; guest JIT IPs are reported honestly
as unresolved guest execution.
"""
import csv
import json
import re
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

CAP = Path(sys.argv[1])
RUN = CAP / (sys.argv[2] if len(sys.argv) > 2 else 'run1')
STALL_MS = 150.0

# ---------- boot-time alignment: QPC-ns (trace) <-> 100ns-since-1601 (ETL) ----------
import ctypes
k32 = ctypes.windll.kernel32
qpc = ctypes.c_int64(); freq = ctypes.c_int64()
k32.QueryPerformanceFrequency(ctypes.byref(freq))
k32.QueryPerformanceCounter(ctypes.byref(qpc))
up_ms = ctypes.c_uint64()
k32.GetTickCount64.restype = ctypes.c_ulonglong
up_ms = k32.GetTickCount64()
QPC_AT_BOOT = qpc.value - int(up_ms * 1e3 * 1e6 / freq.value)   # qpc ticks at boot
import time
FILETIME_AT_NOW = int((time.time() + 11644473600) * 1e7)
FT_AT_BOOT = FILETIME_AT_NOW - int(up_ms * 1e4)                  # +- ms drift, fine for 150ms windows

def qpc_to_ft(qns):  # trace ns -> ETL FILETIME 100ns
    ticks = (qns - QPC_AT_BOOT) / (freq.value / 1e9)  # qpc ticks
    return FT_AT_BOOT + int(ticks / 100)

# ---------- frame trace: stall windows ----------
guest = []
for row in open(RUN / 'probe/frame-trace.csv', encoding='utf-8'):
    p = row.split(',')
    if p[0] == 'guest_flip':
        guest.append(int(p[1]))
marks = []
mfile = RUN / 'markers.txt'
if mfile.is_file():
    for l in mfile.read_text().splitlines():
        if l.startswith(('F7', 'F8')):
            marks.append(l)
stalls = []
for i in range(1, len(guest)):
    v = (guest[i] - guest[i - 1]) / 1e6
    if v > STALL_MS:
        stalls.append((guest[i - 1], guest[i], v))
print(f'guest flips {len(guest)}, stalls >{STALL_MS:.0f} ms: {len(stalls)}')

# ---------- export ETL ----------
etl = next(CAP.glob('stalls*.etl'), None)
if etl is None:
    sys.exit('no stalls*.etl in capture dir')
dump = CAP / 'csv'
if not (dump / 'dump.csv').is_file():
    dump.mkdir(exist_ok=True)
    subprocess.run(['tracerpt', str(etl), '-o', str(dump / 'dump.csv'),
                    '-of', 'CSV'], check=False)
    for f in dump.glob('*summary*'):
        print(f.name, f.read_text(errors='replace')[:600])

# ---------- parse ----------
rows = []
with open(dump / 'dump.csv', encoding='utf-8', errors='replace') as f:
    rd = csv.reader(f)
    head = next(rd)
    for r in rd:
        if len(r) == len(head):
            rows.append(dict(zip(head, r)))
print('events parsed:', len(rows))
def col(row, *names):
    for n in names:
        if n in row and row[n]:
            return row[n]
    return None
def ts_ft(row):
    v = col(row, 'Timestamp', 'System: Utc Time', '#Timestamp')
    try:
        return int(v)
    except (TypeError, ValueError):
        return None

by_kind = Counter((row.get('Provider'), row.get('Event')) for row in rows)
print('top event kinds:', by_kind.most_common(12))

# index sampled profiles and cswitches by time
prof = defaultdict(list)     # ft -> (tid, ip)
csw = defaultdict(list)      # ft -> (tid, reason, ready_delta_100ns)
fileio = defaultdict(list)   # ft -> (tid, name, delta)
hard = defaultdict(list)
for row in rows:
    ev = (row.get('Event') or '').strip()
    t = ts_ft(row)
    if t is None:
        continue
    tid = col(row, 'TID', 'System: Thread Id', 'ThreadId') or '?'
    if ev == 'SampledProfile':
        ip = col(row, 'InstructionPtr', 'Address')
        prof[t] = (tid, ip)
    elif ev == 'CSwitch':
        reason = col(row, 'WaitReason', 'NewThreadWaitReason') or '?'
        ready = col(row, 'ReadyTime', 'WaitTime')
        try:
            ready = int(ready)
        except (TypeError, ValueError):
            ready = 0
        csw[t] = (tid, reason, ready)
    elif ev in ('Create', 'Read', 'Write', 'Query', 'SetDelete'):
        nm = col(row, 'Filename', 'Name') or ''
        delta = col(row, 'TimeDelta', 'IOPacket_TimeDeltaCreate', 'IoTimeDelta')
        try:
            delta = int(delta)
        except (TypeError, ValueError):
            delta = 0
        if delta > 5_000_000:  # >5 ms file ops only
            fileio[t] = (tid, nm[:80], delta)
    elif ev == 'Hardfault' or ev == 'HardFault':
        hard[t] = (tid,)

def symbolize(ips):
    """exe-relative IPs -> function names via llvm-addr2line; guest JIT -> honest label."""
    exe = Path(r'C:\Projects\a-port-of-the-order-1886-thats-actually-alive\out\order1886-runtime.exe')
    a2 = Path(r'C:\msys64\clang64\bin\llvm-addr2line.exe')
    out = {}
    if not a2.is_file():
        return {ip: 'unresolved' for ip in ips}
    # image base 0x140000000 (PE header); addresses inside the image range map to file VAs
    todo = [ip for ip in ips if ip and ip.startswith('0x')]
    args = [str(a2), '-f', '-C', '-e', str(exe)] + \
           [hex(0x140000000 + int(ip, 16)) for ip in todo]
    try:
        res = subprocess.run(args, capture_output=True, text=True, timeout=120).stdout.splitlines()
        for ip, line in zip(todo, res[0::2]):
            out[ip] = line if line != '??' else 'guest-jit-or-driver'
    except Exception:
        out = {ip: 'unresolved' for ip in todo}
    return out

report = []
for a, b, v in stalls:
    fa, fb = qpc_to_ft(a), qpc_to_ft(b)
    pad = int(0.05 * 1e7)
    lo, hi = fa - pad, fb + pad
    tid_samples = Counter()
    ips = Counter()
    for t, (tid, ip) in prof.items():
        if lo <= t <= hi:
            tid_samples[tid] += 1
            ips[(tid, ip)] += 1
    waits = Counter()
    ready_delay = Counter()
    for t, (tid, reason, ready) in csw.items():
        if lo <= t <= hi:
            waits[(tid, reason)] += 1
            if ready > 1000:  # >0.1 ms ready delay
                ready_delay[tid] += ready
    slow_files = [(t,) + tuple(v_) for t, v_ in fileio.items() if lo <= t <= hi]
    top_tid = tid_samples.most_common(4)
    report.append({'stall_ms': round(v, 1), 'top_threads': top_tid,
                   'waits': waits.most_common(6), 'ready_delay_100ns': ready_delay.most_common(3),
                   'slow_file_ops': len(slow_files), 'ips': ips.most_common(10)})

# symbolize the top IPs across all stalls
all_ips = {ip for r in report for (_t, ip) in dict(r['ips']).keys()}
sym = symbolize({ip for _, ip in all_ips if ip})
for r in report:
    r['top_stacks'] = [(tid, ip, sym.get(ip, '?'), n) for (tid, ip), n in r['ips'][:6]]
    del r['ips']

(RUN / 'stall_analysis.json').write_text(json.dumps(report, indent=1, default=str), encoding='utf-8')
for r in report[:12]:
    print(f"\n== stall {r['stall_ms']} ms ==")
    print('  sampled threads:', r['top_threads'])
    print('  waits:', r['waits'][:4])
    print('  slow file ops:', r['slow_file_ops'], '| ready delay:', r['ready_delay_100ns'][:2])
    for tid, ip, s, n in r['top_stacks'][:4]:
        print(f'   tid {tid} {n}x {ip} -> {s[:90]}')
