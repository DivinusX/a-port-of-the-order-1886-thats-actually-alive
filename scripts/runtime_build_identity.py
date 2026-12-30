#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Write a hash-bound receipt after a successful local native runtime build."""
from __future__ import annotations

import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
# Share of the profile's counts that changed functions may discard. Measured: 0.7% for a small
# change, 13% and 21% where a hot function changed.
PGO_STALE_PERCENT = 2.0


def command(*args):
    return subprocess.check_output(args, cwd=ROOT, text=True, encoding='utf-8').strip()


def gpu_build(out):
    """LTO and PGO of the GPU library, from the generated commands, not from the request."""
    ninja = (out / 'gpu/build.ninja').read_text(encoding='utf-8')
    flags = re.findall(r'^build CMakeFiles/ps4gpu\.dir/\S+\.o(?:bj)?: .*\n(?:  .*\n)*?  FLAGS = (.*)$',
                       ninja, re.M)

    def one(pattern):
        found = {(m[1] or 'full') if (m := re.search(pattern, line)) else 'off' for line in flags}
        if len(found) != 1:
            raise SystemExit(f'ps4gpu objects do not agree on {pattern}: {sorted(found)}')
        return found.pop()

    build = {'lto': one(r'-flto=?(\S*)'), 'pgo': one(r'-fprofile-(use|generate)='),
             'pgo_profile_sha256': None, 'pgo_applied_sha256': None,
             'pgo_mismatched_functions': None, 'pgo_discarded_percent': None}
    applied = one(r'-fprofile-use=(.+?\.profdata)')
    if applied == 'off':
        return build
    build['pgo_profile_sha256'] = Path(applied).stem.removeprefix('pgo-')
    build['pgo_applied_sha256'] = hashlib.sha256(Path(applied).read_bytes()).hexdigest()
    log = (out / 'gpu-build.log').read_text(encoding='utf-8', errors='replace')
    # Ninja repeats no warnings for files it did not compile: only a full build can be counted.
    if len(re.findall(r'^\[\d+/\d+\] Building CXX object CMakeFiles/ps4gpu\.dir/', log, re.M)) < len(flags):
        print('PGO: incremental build, profile mismatches not counted')
        return build
    lost = dict(re.findall(r'\(hash mismatch\) (.+?) Hash = \d+ up to (\d+) count discarded', log))
    total = int(re.search(r'Total count: (\d+)', command('llvm-profdata', 'show', '--detailed-summary', applied))[1])
    percent = round(100 * sum(map(int, lost.values())) / total, 3)
    print(f'PGO: {len(lost)} functions changed since training, {percent}% of the profile discarded')
    if percent > PGO_STALE_PERCENT:
        raise SystemExit(f'The PGO profile is stale (limit {PGO_STALE_PERCENT}%); see out/gpu-build.log')
    build.update(pgo_mismatched_functions=len(lost), pgo_discarded_percent=percent)
    return build


def main():
    runtime = Path(sys.argv[1]).resolve()
    compiler = 'clang' if sys.platform == 'win32' else os.environ.get('CC', 'cc')
    build = gpu_build(runtime.parent)
    with runtime.open('rb') as stream:
        digest = hashlib.file_digest(stream, 'sha256').hexdigest()
    paths = command('git', 'ls-files', '--cached', '--others', '--exclude-standard',
                    '--', 'src', 'gpu', 'build.sh', 'msys2-env.sh').splitlines()
    sources = hashlib.sha256()
    for name in sorted(set(paths)):
        path = ROOT / name
        if path.is_file():
            sources.update(name.encode('utf-8') + b'\0')
            sources.update(hashlib.sha256(path.read_bytes()).digest())
    receipt = {
        'game_profile': 'order1886',
        'runtime_abi': 'order1886-native-1',
        'prepared_format': 'PS4BOOT5',
        'renderer_profile': 'native-ps4',
        'shader_cache_abi': 'native-ps4-v1',
        'readback_policies': ['relaxed','precise','selective'],
        'performance_capture': True,
        'input_remapping': True,
        'htile_control': True,
        'effect_toggles': True,
        'runtime_sha256': digest,
        'source_revision': command('git', 'rev-parse', 'HEAD'),
        'source_dirty': bool(command('git', 'status', '--porcelain', '--untracked-files=normal')),
        'source_files_sha256': sources.hexdigest(),
        'submodules': command('git', 'submodule', 'status', '--recursive').splitlines(),
        'compiler': command(compiler, '--version').splitlines()[0],
        'compiler_target': command(compiler, '-dumpmachine'),
        **build,
        'build_command': ['C:/msys64/usr/bin/bash.exe' if sys.platform == 'win32' else 'bash',
                          'build.sh'],
        'built_utc': dt.datetime.now(dt.timezone.utc).isoformat(),
    }
    output = runtime.with_name('runtime-build.json')
    output.write_text(json.dumps(receipt, indent=2) + '\n', encoding='utf-8')
    print(f'Build identity: {output} | SHA256 {digest}')


if __name__ == '__main__':
    main()
