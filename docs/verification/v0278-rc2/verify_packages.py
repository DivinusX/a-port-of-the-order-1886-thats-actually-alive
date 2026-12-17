#!/usr/bin/env python3
"""V278-CP-011/013: verify v0.2.78 candidate packages against V0278_RC_BUILD_PLAN.md (offline, read-only).

usage: verify_packages.py linux "<…/The Order 1886>" | windows "<…/The Order 1886>"
"""
import hashlib, json, sys
from pathlib import Path

SRC = Path('/home/pixel/Projects/order1886-v078-int')
import os
FROZEN = os.environ.get('ORDER1886_EXPECTED_REVISION', '6016cf4358b53886f66614325419e2efeb88d947')
FSR4_MANIFEST = Path('/home/pixel/Projects/order1886-v0278-docs/docs/verification/fsr4-bundle-v0277-expected.sha256')
RETIRED_BUNDLE = b'index-CcEk6dZW.js'

def sha(p):
    h = hashlib.sha256()
    with open(p, 'rb') as f:
        for b in iter(lambda: f.read(1 << 20), b''):
            h.update(b)
    return h.hexdigest()

results = []
def check(name, ok, detail=''):
    results.append((name, bool(ok), detail))

def main(platform, pkg):
    pkg = Path(pkg)
    bin_ = pkg / 'bin'
    exe = '.exe' if platform == 'windows' else ''
    # Runtime provenance + ABI
    rb = json.loads((bin_ / 'runtime-build.json').read_text())
    check('runtime source_revision == frozen', rb.get('source_revision') == FROZEN, rb.get('source_revision'))
    check('runtime source_dirty false', rb.get('source_dirty') is False, str(rb.get('source_dirty')))
    runtime = bin_ / f'order1886-runtime{exe}'
    check('runtime sha matches identity', sha(runtime) == rb.get('runtime_sha256'), f'{runtime.name} {sha(runtime)[:16]}')
    if platform == 'linux' and rb.get('runtime_elf_sha256'):
        elf = bin_ / 'order1886-runtime.bin'
        check('runtime ELF sha matches identity (runtime_elf_sha256)', sha(elf) == rb['runtime_elf_sha256'], sha(elf)[:16])
    check('runtime ABI / prepared / shader cache',
          (rb.get('runtime_abi'), rb.get('prepared_format'), rb.get('shader_cache_abi')) ==
          ('order1886-native-1', 'PS4BOOT5', 'native-ps4-v1'),
          f"{rb.get('runtime_abi')} {rb.get('prepared_format')} {rb.get('shader_cache_abi')}")
    # Launcher: authentic frontend embedded, retired bundle absent
    candidates = [bin_ / 'order1886-launcher'] + [p for p in pkg.iterdir() if p.is_file() and
                  (p.name.startswith('The Order 1886') or p.name.startswith('Play The Order 1886'))]
    front = sorted(p for p in (SRC / 'launcher-go/order1886-frontend').rglob('*') if p.is_file())
    scored = []
    for c in candidates:
        if c.is_file():
            b = c.read_bytes()
            scored.append((sum(f.read_bytes() in b for f in front), c, b))
    embedded, launcher, blob = max(scored, key=lambda t: t[0]) if scored else (0, None, b'')
    check('authentic frontend files embedded', embedded == len(front) == 12, f'{embedded}/{len(front)} in {launcher.relative_to(pkg) if launcher else None}')
    check('retired sidebar bundle absent (all launchers)', all(RETIRED_BUNDLE not in b for _, _, b in scored))
    # F1 previews embedded in the GPU code (Linux .so; Windows static in runtime.exe)
    gpu_blob = (bin_ / 'gpu/libps4gpu.so').read_bytes() if platform == 'linux' else runtime.read_bytes()
    pngs = [SRC / 'gpu/shim/assets/framing-original.png', SRC / 'gpu/shim/assets/framing-vertplus.png']
    check('F1 framing previews embedded', all(p.read_bytes() in gpu_blob for p in pngs))
    check('F1 cinematic-fill visibility code present', b'Cinematic framing' in gpu_blob and b'Cinematic picture fills the window' in gpu_blob)
    # Providers
    ext = '.dll' if platform == 'windows' else '.so'
    check('FSR 3.1 provider present', (bin_ / f'order1886_fsr3{ext}').is_file())
    check('FSR 4 provider present', (bin_ / f'order1886_fsr4{ext}').is_file())
    fsr4 = bin_ / 'fsr4'
    expected = dict(reversed(l.split('  ', 1)) for l in FSR4_MANIFEST.read_text().splitlines())
    ok = sum(1 for rel, h in expected.items() if (fsr4 / rel).is_file() and sha(fsr4 / rel) == h)
    extra = sum(1 for p in fsr4.rglob('*') if p.is_file()) - len(expected) if fsr4.is_dir() else -1
    check('FSR 4 bundle 285/285, no extras', ok == 285 and extra == 0, f'{ok}/285 extra={extra}')
    if platform == 'windows':
        for dll in ('order1886_dlss.dll', 'nvngx_dlss.dll'):
            check(f'DLSS {dll}', (bin_ / dll).is_file())
        check('NVIDIA DLSS licence notice', (pkg / 'notices/NVIDIA-DLSS-LICENSE.txt').is_file())
        check('Zydis DLL bundled', (bin_ / 'libZydis.dll').is_file())
    else:
        import os, re, subprocess
        needed = set()
        for f in (runtime, bin_ / 'gpu/libps4gpu.so'):
            out = subprocess.run(['readelf', '-d', str(f)], capture_output=True, text=True).stdout
            needed |= {n for n in re.findall(r'Shared library: \[([^\]]+)\]', out) if 'Zy' in n}
        present = {n: (bin_ / 'gpu' / n).exists() for n in sorted(needed)}
        check('Zydis/Zycore NEEDED sonames bundled in bin/gpu', needed and all(present.values()), str(present))
        env = {k: v for k, v in os.environ.items() if k != 'LD_LIBRARY_PATH'}
        ldd = subprocess.run(['ldd', str(runtime)], capture_output=True, text=True, env=env).stdout
        missing = [l.split()[0] for l in ldd.splitlines() if 'not found' in l]
        check('runtime deps resolve (LD_LIBRARY_PATH unset)', not missing, f'missing={missing}')
    # Package manifest digests
    man = pkg / 'package-manifest.json'
    m = json.loads(man.read_text())
    bad = [f['path'] for f in m.get('files', []) if not (pkg / f['path']).is_file() or sha(pkg / f['path']) != f['sha256']]
    check('package-manifest digests', not bad and m.get('files'), f"{len(m.get('files', []))} files, bad={bad[:3]}")
    check('package-manifest source', m.get('source_revision') in (None, FROZEN) and m.get('source_dirty') in (None, False),
          f"{m.get('source_revision')} dirty={m.get('source_dirty')}")
    # Updater contract
    check('updater contract order1886-update-2', b'order1886-update-2' in blob or 'order1886-update-2' in man.read_text(),
          'launcher/manifest mention')
    width = max(len(n) for n, _, _ in results)
    for n, ok, d in results:
        print(f"{'PASS' if ok else 'FAIL'}  {n:<{width}}  {d}")
    print(f"SUMMARY {platform}: {sum(ok for _, ok, _ in results)}/{len(results)} PASS")
    return 0 if all(ok for _, ok, _ in results) else 1

if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
