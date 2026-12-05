"""Raw-block ETW stall analyzer (no WPT needed).

Scans the tracerpt XML export as text blocks. Verified formats (capture 3):
- SampleProf: Opcode 46, decoded EventData InstructionPointer + ThreadId.
- CSwitch: Opcode 36, BinaryEventData 28 bytes: NewTid u32@0, OldTid u32@4,
  NewPrio i8@8, OldPrio i8@9, CState u8@10, OldWaitReason i8@11,
  Ideal u8@13 (non-idle rows), u32@16, ReadyTime/aux u64@20.
  Rows with NewTid==0 are switch-to-idle (aux field carries 2^35 marker).
- Wall anchor: frame-trace.csv LastWriteTime == last guest flip; QPC scale 1e7.

    python scripts/etw_analyze_raw.py <capture_dir> <run_dir_name>
"""
import re
import struct
import subprocess
import sys
import datetime
from collections import Counter, defaultdict
from pathlib import Path

CAP = Path(sys.argv[1])
RUN = CAP / sys.argv[2]
STALL_MS = 150.0
A2 = Path(r'C:\msys64\clang64\bin\llvm-addr2line.exe')
EXE = Path(r'C:\Projects\a-port-of-the-order-1886-thats-actually-alive\out\order1886-runtime.exe')
IMAGE_BASE = 0x140000000
REASONS = {0: 'Executive', 1: 'Alertable', 2: 'Unknown', 3: 'UserRequest',
           4: 'EventPair', 5: 'Mutant', 6: 'Semaphore', 7: 'LPC', 8: 'ThreadDelay',
           9: 'UserRequest', 10: 'EventPair', 11: 'Mutant', 12: 'Queue',
           13: 'LpcReceive', 14: 'LpcReply', 15: 'VirtualMemory', 16: 'PageIn',
           17: 'Terminate', 18: 'WaitWindow', 19: 'MethodCall', 20: 'Volume',
           21: 'Pipe'}

# ---------- stall windows ----------
guest = []
for row in open(RUN / 'probe/frame-trace.csv', encoding='utf-8'):
    q = row.split(',')
    if q[0] == 'guest_flip':
        guest.append(int(q[1]))
iv = [(guest[i] - guest[i - 1]) / 1e6 for i in range(1, len(guest))]
stalls = [(guest[i], v) for i, v in enumerate(iv, 1) if v > STALL_MS]
ANCHOR = datetime.datetime.fromtimestamp(
    (RUN / 'probe/frame-trace.csv').stat().st_mtime)  # last flip ~ file mtime
Q0, Q1 = guest[1], guest[-1]
t0 = ANCHOR - datetime.timedelta(seconds=(Q1 - Q0) / 1e9)  # first flip wall time


def wall(qns):
    return t0 + datetime.timedelta(seconds=(qns - Q0) / 1e9)


PAD = 0.15
wins = sorted(((wall(t - int(v * 1e6)) - datetime.timedelta(seconds=PAD),
                wall(t) + datetime.timedelta(seconds=PAD), v) for t, v in stalls))
print(f'guest flips {len(guest)}, stalls >{STALL_MS:.0f} ms: {len(wins)}')
for a, b, v in wins:
    print(f'  {v:8.1f} ms  {a.strftime("%H:%M:%S.%f")[:-3]} .. {b.strftime("%H:%M:%S.%f")[:-3]}')

# control windows: 3 x 300 ms steady spans (median inter-flip) far from stalls
controls = []
for probe in (len(guest) // 4, len(guest) // 2, 3 * len(guest) // 4):
    a = wall(guest[probe])
    b = a + datetime.timedelta(seconds=0.3)
    if all(b < w0 or a > w1 for w0, w1, _ in wins):
        controls.append((a, b))


def win_of(dt):
    for i, (a, b, _) in enumerate(wins):
        if a <= dt <= b:
            return i
    return None


def ctl_of(dt):
    for i, (a, b) in enumerate(controls):
        if a <= dt <= b:
            return i
    return None


# ---------- streaming block scan ----------
pat_blk = re.compile(rb'<Event (?:xmlns="[^"]*"|Name="([A-Za-z]+)")[^>]*>(.*?)</Event>', re.S)
pat_op = re.compile(rb'<Opcode>(\d+)</Opcode>')
pat_bin = re.compile(rb'<BinaryEventData>([0-9A-Fa-f]+)</BinaryEventData>')
pat_ed = re.compile(rb'<EventData>(.*?)</EventData>', re.S)
pat_data = re.compile(rb'<Data Name="([^"]+)">([^<]*)</Data>')
pat_ts = re.compile(rb'SystemTime="([^"]+)"')
pat_cpu = re.compile(rb'ProcessorID="(\d+)"')
pat_en = re.compile(rb'<EventName[^>]*>([A-Za-z]+)</EventName>')

w_samp = defaultdict(Counter)        # win -> tid -> n
w_samp_ip = defaultdict(Counter)     # win -> (tid, ip) -> n
c_samp = defaultdict(Counter)        # ctl -> tid -> n
w_csw = defaultdict(Counter)         # win -> (tid, reason) -> n
w_idle = defaultdict(Counter)        # win -> reason-of-switched-out -> n
w_file = defaultdict(Counter)        # win -> (name, op) -> n
w_fileslow = defaultdict(Counter)    # win -> (name, ms) -> n
w_ev = Counter()
n_blocks = 0
kinds = Counter()

xml = CAP / 'csv' / 'dump.xml'
buf = b''
with open(xml, 'rb') as f:
    while True:
        chunk = f.read(96 << 20)
        if not chunk:
            break
        buf += chunk
        pos = 0
        for m in pat_blk.finditer(buf):
            pos = m.end()
            blk = m.group(2)
            n_blocks += 1
            mt = pat_ts.search(blk)
            if not mt:
                continue
            dt = datetime.datetime.fromisoformat(mt.group(1).decode()[:26])
            wi, ci = win_of(dt), ctl_of(dt)
            if wi is None and ci is None:
                continue
            mo = pat_op.search(blk)
            op = int(mo.group(1)) if mo else -1
            me = pat_en.search(blk)
            en = me.group(1).decode() if me else '?'
            kinds[(en, op)] += 1
            if op == 46:                      # SampleProf (decoded)
                md = dict(pat_data.findall(pat_ed.search(blk).group(1))) \
                    if pat_ed.search(blk) else {}
                ip = md.get(b'InstructionPointer', b'?').decode()
                tid = md.get(b'ThreadId', b'?').decode().strip()
                if wi is not None:
                    w_samp[wi][tid] += 1
                    w_samp_ip[wi][(tid, ip)] += 1
                elif ci is not None:
                    c_samp[ci][tid] += 1
            elif op == 36:                    # CSwitch (binary)
                mb = pat_bin.search(blk)
                if not mb or len(mb.group(1)) != 56:
                    continue
                b = bytes.fromhex(mb.group(1).decode())
                new, old = struct.unpack_from('<II', b, 0)
                owr = struct.unpack('b', b[11:12])[0]
                r = REASONS[owr] if 0 <= owr < len(REASONS) else str(owr)
                if wi is None:
                    continue
                if new == 0:
                    w_idle[wi][(f'{old:x}', r)] += 1
                else:
                    w_csw[wi][(f'{new:x}', r)] += 1
            elif op in (64, 65, 66, 67, 68, 69, 70, 71, 76) and en == 'FileIo':
                meb = pat_ed.search(blk)
                md = dict(pat_data.findall(meb.group(1))) if meb else {}
                if wi is not None:
                    nm = md.get(b'FileName', b'?').decode()[:60]
                    w_file[wi][(Path(nm).name if nm != '?' else '?', en + '/' + str(op))] += 1
                    mx = 0
                    for k2, v2 in md.items():
                        if b'TimeDelta' in k2:
                            try:
                                ms = int(v2) / 1e4  # 100ns units
                                mx = max(mx, ms)
                            except ValueError:
                                pass
                    if mx >= 5:
                        w_fileslow[wi][(Path(nm).name if nm != '?' else '?',
                                         round(mx, 1))] += 1
        buf = buf[pos:]
        if n_blocks % 5_000_000 < 20000:
            print(f'scanned {n_blocks:,} blocks', flush=True)

print('blocks:', n_blocks)
print('kinds in windows:', kinds.most_common(12))

# ---------- symbolize ----------
all_ips = {ip for c in w_samp_ip.values() for (_t, ip) in c if ip.startswith('0x')}
sym = {}
if all_ips and A2.is_file():
    ips = sorted(all_ips)
    for i in range(0, len(ips), 300):
        chunk = ips[i:i + 300]
        args = [str(A2), '-f', '-C', '-e', str(EXE)] + \
               [hex(IMAGE_BASE + int(x, 16)) for x in chunk]
        try:
            res = subprocess.run(args, capture_output=True, text=True,
                                 timeout=240).stdout.splitlines()
            for ip, fn in zip(chunk, res[0::2]):
                sym[ip] = fn if fn and fn != '??' else ''
        except Exception:
            pass


def classify(ip):
    if ip in sym and sym[ip]:
        return sym[ip]
    try:
        v = int(ip, 16)
    except ValueError:
        return '?'
    if IMAGE_BASE <= v < IMAGE_BASE + 0x09000000:
        return 'runtime (unresolved)'
    if 0x7FF0_0000_0000 <= v < 0x8000_0000_0000:
        return 'system DLL (ntdll/krnflt wait path)'
    return 'guest JIT / other'


# ---------- report ----------
out = []
for k, (a, b, v) in enumerate(wins):
    tops = w_samp[k].most_common(5)
    stacks = [{'tid': t, 'ip': ip, 'n': n, 'sym': classify(ip)}
              for (t, ip), n in w_samp_ip[k].most_common(12)]
    out.append({
        'stall_ms': round(v, 1),
        'window': [a.isoformat(timespec='milliseconds'),
                   b.isoformat(timespec='milliseconds')],
        'samples_by_tid': tops,
        'top_ips': stacks,
        'cswitch_woken_by_reason': w_csw[k].most_common(8),
        'switch_to_idle_reasons': w_idle[k].most_common(6),
        'fileio': w_file[k].most_common(5),
        'fileio_slow_5ms': w_fileslow[k].most_common(5),
    })
(RUN / 'stall_analysis.json').write_text(
    __import__('json').dumps(out, indent=1, default=str), encoding='utf-8')

ctrl_note = [c.most_common(4) for c in c_samp.values()]
print('control window samples (tid->n):', ctrl_note)
for r in out:
    print(f"\n== stall {r['stall_ms']} ms  {r['window'][0][11:]} ==")
    print('  cpu samples/tid:', r['samples_by_tid'])
    print('  switch-to-idle reasons:', r['switch_to_idle_reasons'])
    print('  wakeups (tid,reason):', r['cswitch_woken_by_reason'][:4])
    if r['fileio']:
        print('  fileio:', r['fileio'][:3])
    for s in r['top_ips'][:5]:
        print(f"   tid {s['tid']} {s['n']}x {s['ip']} -> {s['sym'][:100]}")
