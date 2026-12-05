"""Parse the tracerpt XML export and map events onto frame-trace stall windows.

    python scripts/etw_analyze_xml.py <capture_dir> <run_dir>

Produces <run>/stall_analysis.json + console verdict lines. Streaming (bounded
memory); symbolizes SampledProfile IPs through llvm-addr2line; guest-JIT IPs are
labeled unresolved.
"""
import ctypes
import glob
import json
import re
import subprocess
import sys
import time as _t
import xml.etree.ElementTree as ET
from bisect import bisect_right
from collections import Counter, defaultdict
from pathlib import Path

CAP = Path(sys.argv[1])
RUN = CAP / sys.argv[2]
STALL_MS = 150.0
A2 = Path(r'C:\msys64\clang64\bin\llvm-addr2line.exe')
EXE = Path(r'C:\Projects\a-port-of-the-order-1886-thats-actually-alive\out\order1886-runtime.exe')
IMAGE_BASE = 0x140000000

# ---------- boot alignment ----------
k32 = ctypes.windll.kernel32
k32.GetTickCount64.restype = ctypes.c_ulonglong
up_ms = k32.GetTickCount64()
fq, qv = ctypes.c_int64(), ctypes.c_int64()
k32.QueryPerformanceFrequency(ctypes.byref(fq))
k32.QueryPerformanceCounter(ctypes.byref(qv))
QPC_AT_BOOT = qv.value - int(up_ms * 1e3 * 1e6 / fq.value)
FT_AT_BOOT = int((_t.time() + 11644473600) * 1e7) - int(up_ms * 1e4)

def ft_of(qns):
    return FT_AT_BOOT + int((qns - QPC_AT_BOOT) / (fq.value / 1e9) / 100)

# ---------- stall windows ----------
guest = []
for row in open(RUN / 'probe/frame-trace.csv', encoding='utf-8'):
    p = row.split(',')
    if p[0] == 'guest_flip':
        guest.append(int(p[1]))
iv = [(guest[i] - guest[i - 1]) / 1e6 for i in range(1, len(guest))]
stalls = [(guest[i], v) for i, v in enumerate(iv, 1) if v > STALL_MS]
PAD = int(0.10 * 1e7)
wins = sorted((ft_of(t - int(v * 1e6)) - PAD, ft_of(t) + PAD, v) for t, v in stalls)
w_starts = [w[0] for w in wins]
print(f'guest flips {len(guest)}, stalls >{STALL_MS:.0f} ms: {len(wins)}')

def which(t):
    i = bisect_right(w_starts, t) - 1
    if 0 <= i and t <= wins[i][1]:
        return i
    return None

RE_TS = re.compile(r'(\d{4})-(\d\d)-(\d\d)T(\d\d):(\d\d):(\d\d)\.(\d+)')

def to_ft(m):
    import calendar
    y, mo, d, h, mi, s, frac = m.groups()
    epoch = calendar.timegm((int(y), int(mo), int(d), int(h), int(mi), int(s), 0, 0, 0))
    return epoch * 10**7 + int((frac + '0000000')[:7]) + 11644473600 * 10**7

# ---------- streaming XML pass ----------
w_samp_tid = defaultdict(Counter)     # win -> tid -> samples
w_samp_ip = defaultdict(Counter)      # win -> (tid, ip) -> samples
w_frames = defaultdict(Counter)       # win -> (tid, top frame ip) -> samples
w_csw = defaultdict(Counter)          # win -> (old_tid, reason) -> count
w_ready_delay = defaultdict(Counter)  # win -> tid -> accumulated 100ns delay
w_files = defaultdict(Counter)        # win -> (name, op) -> count
w_file_max_ms = defaultdict(dict)     # win -> name -> max ms
w_hard = defaultdict(Counter)         # win -> tid -> count
n_ev = 0
kinds = Counter()

def event_fields(el):
    d = {}
    ed = el.find('EventData')
    if ed is not None:
        for c in ed:
            name = c.get('Name') or c.get('name') or ''
            d[name] = (c.text or '').strip()
    return d

files = sorted(glob.glob(str(CAP / 'csv' / 'dump*.xml')))
if not files:
    sys.exit('no dump*.xml - export still running?')
for fp in files:
    root = None

    def drop(e):
        e.clear()
        if root is not None:
            try:
                root.remove(e)
            except ValueError:
                pass

    for eev, el in ET.iterparse(fp, events=('start', 'end')):
        if eev == 'start':
            if root is None:
                root = el
            continue
        if el.tag != 'Event':
            continue
        n_ev += 1
        sysel = el.find('System')
        if sysel is None:
            drop(el)
            continue
        prov_el = sysel.find('Provider')
        prov = prov_el.get('Name') if prov_el is not None else '?'
        tsel = sysel.find('TimeCreated')
        ts = tsel.get('SystemTime') if tsel is not None else ''
        m = RE_TS.match(ts) if ts else None
        # event name: EventData sibling or RenderingInfo; classic events use
        # <EventName> child? tracerpt XML: System/EventID + opcode; name in
        # RenderingInfo/... fall back to opcode-based detection below.
        name_el = sysel.find('EventName') if hasattr(sysel, 'find') else None
        ename = name_el.text if name_el is not None and name_el.text else ''
        if not ename:
            ri = el.find('RenderingInfo')
            if ri is not None:
                tn = ri.find('Task')
                op = ri.find('Opcode')
                ename = ((tn.text if tn is not None else '') or '') + '/' + \
                        ((op.text if op is not None else '') or '')
        ft = to_ft(m) if m else None
        kinds[(prov, ename)] += 1
        if ft is None:
            drop(el)
            continue
        wi = which(ft)
        if wi is None:
            drop(el)
            continue
        d = event_fields(el)
        eid = ''
        eid_el = sysel.find('EventID')
        if eid_el is not None and eid_el.text:
            eid = eid_el.text.strip()
        tid = d.get('ThreadId') or d.get('NewThreadId') or d.get('Tid') or '?'
        low = (ename or '').lower()
        prov_low = (prov or '').lower()
        is_csw = 'switch' in low or (prov_low.startswith('{3d6fa8d1') and eid == '36')
        is_samp = ('sample' in low or eid == '46' and 'perfinfo' in prov_low)
        is_ready = 'ready' in low or (prov_low == 'thread' and eid == '50')
        if is_samp:
            ip = d.get('InstructionPointer') or d.get('Address') or ''
            w_samp_tid[wi][tid] += 1
            if ip:
                w_samp_ip[wi][(tid, ip)] += 1
            ri = el.find('RenderingInfo')
            if ri is not None:
                st = ri.find('Stack')
                if st is not None:
                    fr = st.find('Frame')
                    if fr is not None:
                        w_frames[wi][(tid, fr.get('Address', '?'))] += 1
        elif is_csw:
            reason = d.get('NewThreadWaitReason') or d.get('WaitReason') or '?'
            old = d.get('OldThreadId') or '?'
            w_csw[wi][(old, reason)] += 1
            rt = d.get('ReadyTime')
            try:
                rt = int(rt)
                if 0 < rt < 10**8:
                    w_ready_delay[wi][d.get('NewThreadId', '?')] += rt
            except (TypeError, ValueError):
                pass
        elif is_ready:
            w_csw[wi][(d.get('ThreadId', '?'), 'ready-by')] += 1
        elif 'file' in (prov or '').lower() or 'fileio' in (ename or '').lower():
            delta = d.get('TimeDelta') or d.get('IoTime')
            try:
                ms = int(delta) / 1e4
            except (TypeError, ValueError):
                ms = 0
            if ms >= 5:
                fn = (d.get('FileName') or d.get('Name') or '?')
                w_files[wi][Path(fn).name[:60]] += 1
                prev = w_file_max_ms[wi].get(Path(fn).name[:60], 0)
                w_file_max_ms[wi][Path(fn).name[:60]] = max(prev, ms)
        elif 'hardfault' in low or 'hard fault' in low:
            w_hard[wi][tid] += 1
        drop(el)

print('events:', n_ev)
print('kinds:', [(k, c) for k, c in kinds.most_common(15)])

# ---------- symbolize top frames ----------
all_ips = {ip for c in w_frames.values() for (_t, ip) in c}
all_ips |= {ip for c in w_samp_ip.values() for (_t, ip) in c}
def symbolize(ipset):
    out = {}
    ips = [x for x in ipset if x.startswith('0x')]
    for i in range(0, len(ips), 300):
        chunk = ips[i:i + 300]
        args = [str(A2), '-f', '-C', '-e', str(EXE)] + \
               [hex(IMAGE_BASE + int(x, 16)) for x in chunk]
        try:
            res = subprocess.run(args, capture_output=True, text=True,
                                 timeout=240).stdout.splitlines()
            for ip, fn in zip(chunk, res[0::2]):
                out[ip] = fn if fn and fn != '??' else 'UNRESOLVED (guest JIT / driver)'
        except Exception:
            pass
    return out
sym = symbolize(all_ips) if all_ips and A2.is_file() else {}

report = []
for k, (a, b, v) in enumerate(wins):
    stacks = []
    for (tid, ip), n in w_samp_ip[k].most_common(10):
        stacks.append({'tid': tid, 'ip': ip, 'n': n,
                       'symbol': sym.get(ip, 'unresolved/not-in-exe')})
    report.append({
        'stall_ms': round((b - a) * 100 / 1e6, 1),
        'samples_by_tid': w_samp_tid[k].most_common(5),
        'stacks': stacks,
        'cswitch_old_tid_reason': w_csw[k].most_common(8),
        'ready_delay_ms': [(t, round(d / 1e4, 1)) for t, d in
                           w_ready_delay[k].most_common(4)],
        'slow_files': [(f, c, round(w_file_max_ms[k].get(f, 0), 1))
                       for f, c in w_files[k].most_common(5)],
        'hard_faults_by_tid': w_hard[k].most_common(3),
    })

(RUN / 'stall_analysis.json').write_text(json.dumps(report, indent=1, default=str),
                                         encoding='utf-8')
for r in report:
    print(f"\n== stall {r['stall_ms']} ms ==")
    print('  samples/tid:', r['samples_by_tid'])
    print('  waits (old tid, reason):', r['cswitch_old_tid_reason'][:3])
    print('  ready delay ms:', r['ready_delay_ms'][:2], '| slow files:', r['slow_files'][:2])
    for s in r['stacks'][:3]:
        print(f"   tid {s['tid']} {s['n']}x {s['symbol'][:110]}")
