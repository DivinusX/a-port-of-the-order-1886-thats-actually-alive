#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""NM-5B diagnostic: decode ORDER1886_NATIVE_MOUSE_TRACE records (32 bytes, src/runtime_camera.c
TraceRecord). Research-branch tool only; never shipped.

flags: bit0 take-got, bit1 allowed, bit2 focus-blend hand-off ("seen" in trace mode), bit3 ads,
bit4 admitted blend, bit5 pending entry, bit6 blacksight hand-off, bit7 focus hand-off,
bits8-15 entry estimate x1000 (signed), bits16-31 a0=state+0xa0 x10000 (signed).
pad word: bits0-15 input+0x314, bits16-23 b[0]x200, bits24-31 b[1]x200.

Usage: python tools/nm5_trace_analyze.py trace.bin [--from=SEC] [--to=SEC] [--selftest]
"""
from __future__ import annotations
import struct
import sys
from collections import Counter

REC = struct.Struct('<dffffII')
GOT, ALLOWED, BLEND_HO, ADS, ADMIT_B, PENDING, BS, FOCUS = (1 << i for i in range(8))
HANDOFF = BLEND_HO | BS | FOCUS


def a0_of(flags: int) -> float:
    q = (flags >> 16) & 0xffff
    return (q - 65536 if q >= 32768 else q) / 10000.0


def flags_text(f: int) -> str:
    names = [n for n, bit in (('got', GOT), ('allowed', ALLOWED), ('focus_blend', BLEND_HO),
                              ('ads', ADS), ('blend', ADMIT_B), ('pending', PENDING),
                              ('blacksight', BS), ('focus', FOCUS)) if f & bit]
    return '+'.join(names) or 'rejected'


def analyze(path, t0=None, t1=None):
    out = {'records': 0, 'admitted': 0, 'took': 0, 'applied': 0, 'handoff': 0,
           'rejected_drain': 0, 'gaps_025': 0, 'rejected_profiles': Counter(),
           'admitted_profiles': Counter(), 'step_nonzero': 0, 'span': 0.0}
    base = last = None
    with open(path, 'rb') as f:
        while (buf := f.read(REC.size)) and len(buf) == REC.size:
            t, step, added, yaw, pitch, fl, pad = REC.unpack(buf)
            if base is None:
                base = t
            rel = t - base
            if last is not None and t - last > 0.25:
                out['gaps_025'] += 1
            last = t
            if t0 is not None and rel < t0:
                continue
            if t1 is not None and rel > t1:
                break
            out['records'] += 1
            out['span'] = rel
            prof = (pad & 0xffff, round(a0_of(fl), 4), fl & 0xff)
            if fl & ALLOWED:
                out['admitted'] += 1
                out['admitted_profiles'][prof] += 1
            elif fl & HANDOFF:
                out['handoff'] += 1
            else:
                out['rejected_drain'] += 1
                out['rejected_profiles'][prof] += 1
            out['took'] += bool(fl & GOT)
            out['applied'] += bool(fl & ALLOWED and fl & GOT)
            out['step_nonzero'] += abs(step) > 1e-6
    return out


def selftest():
    import tempfile
    import os
    recs = [
        (0.0, 0.01, 0.02, 1.0, 0.1, ALLOWED | GOT, 0x0c | (200 << 16)),          # admitted look
        (0.1, 0.01, 0.00, 1.0, 0.1, 0, 0x2c | (0 << 16) | (150 << 24)),          # rejected drain
        (0.2, 0.01, 0.00, 1.0, 0.1, 0, 0x2c | (0 << 16) | (150 << 24)),          # rejected again
        (0.3, 0.00, 0.00, 1.0, 0.1, BS, 0x1c),                                    # blacksight handoff
        (1.0, 0.01, 0.00, 1.0, 0.1, ALLOWED | GOT, 0x0c),                          # >0.25s gap
    ]
    fd, path = tempfile.mkstemp()
    with os.fdopen(fd, 'wb') as f:
        for t, s, a, y, p, fl, pad in recs:
            f.write(REC.pack(t, s, a, y, p, fl, pad))
    r = analyze(path)
    os.unlink(path)
    assert r['records'] == 5 and r['admitted'] == 2 and r['applied'] == 2, r
    assert r['rejected_drain'] == 2 and r['handoff'] == 1 and r['gaps_025'] == 1, r
    assert r['rejected_profiles'].most_common(1)[0][0][0] == 0x2c, r['rejected_profiles']
    print('nm5_trace_analyze selftest: OK')


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    if '--selftest' in argv:
        selftest()
        return 0
    path = argv[1]
    t0 = t1 = None
    for arg in argv[2:]:
        k, _, v = arg.lstrip('-').partition('=')
        if k == 'from':
            t0 = float(v)
        elif k == 'to':
            t1 = float(v)
    r = analyze(path, t0, t1)
    print(f'records={r["records"]} span={r["span"]:.1f}s admitted={r["admitted"]} applied={r["applied"]} '
          f'handoff={r["handoff"]} rejected-drain={r["rejected_drain"]} gaps>0.25s={r["gaps_025"]} '
          f'step_nonzero={r["step_nonzero"]}')
    for key in ('rejected_profiles', 'admitted_profiles'):
        print(f'{key}: (input+0x314, a0, gate-flags)')
        for (f0, a0, fl), n in r[key].most_common(10):
            print(f'  {n:6d}  flags=0x{f0:04x} a0={a0:+.4f}  [{flags_text(fl)}]')
    return 0


if __name__ == '__main__':
    raise SystemExit(main(sys.argv))
