"""Native Windows validation of the #76 overlay code on synthetic game folders (no game assets).

Volumes: D: (runner work drive, NTFS), C: (system drive, NTFS), R: (64 MB NTFS VHD),
X: (512 MB exFAT VHD). Prints PASS/FAIL lines; exits 1 on any failure.
"""
import hashlib, json, os, shutil, stat, subprocess, sys, tempfile, uuid
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'scripts'))
import order1886_mods as mods  # noqa: E402
import importlib.util  # noqa: E402

spec = importlib.util.spec_from_file_location('mods_v0266', Path(__file__).with_name('order1886_mods_v0266.py'))
old = importlib.util.module_from_spec(spec)
spec.loader.exec_module(old)

ok = True
REPLACED = '_data/ps4/primary/a/v1/0001'
MB = 1 << 20


def check(cond, text):
    global ok
    ok &= bool(cond)
    print(('PASS ' if cond else 'FAIL ') + text, flush=True)


def make_game(root, readonly=False, sizes=(20, 20, 40)):
    game = Path(root) / f'The Order {uuid.uuid4().hex[:6]} ü 日本'
    folders = {'_data/ps4/primary/a/v1': sizes[0], '_data/ps4/primary/b/v1': sizes[1], '_data/ps4/GPU/c/v1': sizes[2]}
    for folder, count in folders.items():
        (game / folder).mkdir(parents=True)
        for i in range(count):
            (game / folder / f'{i + 1:04d}').write_bytes(os.urandom(MB))
    for name in ('eboot.bin', 'archivemap.bin', 'sce_sys/param.sfo'):
        (game / name).parent.mkdir(parents=True, exist_ok=True)
        (game / name).write_bytes(os.urandom(4096))
    if readonly:
        for path in game.rglob('*'):
            if path.is_file():
                path.chmod(stat.S_IREAD)
    return game


def inventory(game):
    return {p.relative_to(game).as_posix(): (hashlib.sha256(p.read_bytes()).hexdigest(), p.stat().st_mode,
                                             p.stat().st_file_attributes & stat.FILE_ATTRIBUTE_READONLY)
            for p in sorted(game.rglob('*')) if p.is_file()}


def make_mod(root):
    mod_root = Path(root) / f'mods {uuid.uuid4().hex[:6]}'
    target = mod_root / 'One' / REPLACED
    target.parent.mkdir(parents=True)
    target.write_bytes(b'modded asset')
    return mod_root


def is_junction(path):
    info = path.lstat()
    return getattr(info, 'st_reparse_tag', 0) == stat.IO_REPARSE_TAG_MOUNT_POINT


def native_hash(path):
    """SHA-256 read by Windows programs that are not Python: certutil, then PowerShell.
    Returns (hash or None, diagnostics)."""
    notes = []
    run = subprocess.run(['certutil', '-hashfile', str(path), 'SHA256'], capture_output=True, text=True,
                         encoding='utf-8', errors='replace')
    lines = [line.strip().replace(' ', '') for line in run.stdout.splitlines()]
    found = next((line.lower() for line in lines if len(line) == 64 and all(c in '0123456789abcdefABCDEF' for c in line)), None)
    notes.append(f'certutil exit {run.returncode}: {run.stdout.strip()[-200:]} {run.stderr.strip()[-200:]}')
    shell = subprocess.run(['powershell', '-NoProfile', '-Command',
                            f"(Get-FileHash -Algorithm SHA256 -LiteralPath '{path}').Hash"],
                           capture_output=True, text=True, encoding='utf-8', errors='replace')
    notes.append(f'powershell exit {shell.returncode}: {shell.stdout.strip()} {shell.stderr.strip()[-300:]}')
    if shell.returncode == 0 and not found:
        found = shell.stdout.strip().lower()
    return found, notes


def free(path):
    return shutil.disk_usage(path).free


def build(game, state, mod_root, enabled=True, log=None):
    return mods.build_overlay(game, state, mod_root, enabled, ['One'] if enabled else [], log=log)


def no_symlinks():
    return mock.patch.object(mods.os, 'symlink', side_effect=OSError(1314, 'A required privilege is not held by the client'))


def scenario(name, game_root, state_root, readonly=False, symlinks=True, expect_junctions=True, expect_copies=None):
    print(f'== {name}', flush=True)
    game = make_game(game_root, readonly)
    mod_root = make_mod(state_root)
    state = Path(state_root) / f'state {uuid.uuid4().hex[:6]}'
    state.mkdir()
    before = inventory(game)
    logged = []
    space = free(state)
    patcher = no_symlinks() if not symlinks else mock.patch.object(mods, '_none', None, create=True)
    with patcher:
        overlay = build(game, state, mod_root, log=logged.append)
    used = space - free(state)
    print('   log:', logged[-1])
    print(f'   free-space change on the state volume: {used / MB:.1f} MB')
    check((overlay / REPLACED).read_bytes() == b'modded asset', f'{name}: the replacement is read through the overlay')
    for folder in ('_data/ps4/primary/b', '_data/ps4/GPU', 'sce_sys'):
        link = overlay / folder
        if expect_junctions:
            check(is_junction(link), f'{name}: {folder} is a directory junction')
        sample = next(p for p in (game / folder).rglob('*') if p.is_file())
        through = overlay / sample.relative_to(game)
        check(hashlib.sha256(through.read_bytes()).hexdigest() == before[sample.relative_to(game).as_posix()][0],
              f'{name}: Python (CreateFileW) reads {through.relative_to(overlay).as_posix()} through the overlay')
        native, notes = native_hash(through)
        if native != before[sample.relative_to(game).as_posix()][0]:
            print('   ' + '\n   '.join(notes))
        check(native == before[sample.relative_to(game).as_posix()][0],
              f'{name}: a Windows program (certutil/PowerShell) reads {through.relative_to(overlay).as_posix()} through the overlay')
    sibling = overlay / '_data/ps4/primary/a/v1/0002'
    check(hashlib.sha256(sibling.read_bytes()).hexdigest() == before['_data/ps4/primary/a/v1/0002'][0],
          f'{name}: a file beside the replacement reads the original bytes')
    def independent(path):
        original = game / path.relative_to(overlay)
        return not original.exists() or not os.path.samefile(path, original)
    # Count real files only: folder links (junctions, symbolic links) are not descended.
    copies = 0
    for directory, folders, files in os.walk(overlay):
        folders[:] = [f for f in folders if not is_junction(Path(directory) / f) and not (Path(directory) / f).is_symlink()]
        copies += sum(1 for f in files if not (Path(directory) / f).is_symlink() and independent(Path(directory) / f))
    if expect_copies is not None:
        check(copies == expect_copies, f'{name}: {copies} files copied (expected {expect_copies})')
    with patcher:
        again = build(game, state, mod_root, log=logged.append)
    check(again == overlay and 'reusing' in logged[-1], f'{name}: an identical configuration reuses the overlay')
    with patcher:
        build(game, state, mod_root, enabled=False, log=logged.append)
    check(not overlay.exists(), f'{name}: disabling mods removes the overlay (junctions removed as links)')
    check(inventory(game) == before, f'{name}: every original byte, mode and read-only attribute unchanged')
    return game, state, mod_root, before


def main():
    print('symbolic links without patching:', end=' ')
    probe = Path(tempfile.mkdtemp(dir='D:\\'))
    try:
        os.symlink(probe, str(probe) + '-link', target_is_directory=True)
        print('allowed (the runner is an administrator)')
        os.rmdir(str(probe) + '-link')
    except OSError as error:
        print('refused:', error)
    work_d, work_c = Path('D:/i76/work'), Path('C:/i76-work')
    for path in (work_d, work_c):
        path.mkdir(parents=True, exist_ok=True)

    scenario('same NTFS volume, writable originals', work_d, work_d, expect_copies=1)
    scenario('same NTFS volume, read-only originals, no symbolic links', work_d, work_d, readonly=True,
             symlinks=False, expect_copies=22)  # 19 beside the replacement + 2 root files + the replacement
    scenario('game on C:, installation on D:, no symbolic links', work_c, work_d, symlinks=False, expect_copies=22)
    scenario('installation on exFAT, no symbolic links', work_d, Path('X:/'), symlinks=False,
             expect_junctions=False, expect_copies=83)

    print('== insufficient space: installation on a 64 MB NTFS volume, copies needed', flush=True)
    game = make_game(work_d, readonly=True)
    mod_root = make_mod(work_d)
    state = Path('R:/state')
    state.mkdir()
    before, space = inventory(game), free('R:/')
    with no_symlinks():
        try:
            build(game, state, mod_root)
            raised = None
        except ValueError as error:
            raised = str(error)
    print('   error:', raised)
    check(raised and 'free' in raised and ('MB' in raised or 'GB' in raised) and 'read-only' in raised,
          'insufficient space stops the build with a size and a reason')
    leftovers = list((state / mods.STORE).glob('overlay-*')) if (state / mods.STORE).exists() else []
    check(not leftovers, 'no partial overlay left behind')
    check(free('R:/') >= space - MB, 'no space consumed on the small volume')
    check(inventory(game) == before, 'originals unchanged')

    print('== migration from v0.2.66 overlays (built natively by the v0.2.66 code)', flush=True)
    for label, readonly in (('hard links', False), ('copies of read-only originals', True)):
        game = make_game(work_d, readonly=readonly)
        mod_root = make_mod(work_d)
        state = work_d / f'state-legacy-{uuid.uuid4().hex[:6]}'
        state.mkdir()
        old.build_overlay(game, state, mod_root, True, ['One'])
        legacy = list((state / 'mod-overlays').glob('overlay-*'))
        before, space = inventory(game), free(state)
        logged = []
        overlay = build(game, state, mod_root, log=logged.append)
        print('   log:', [line for line in logged if 'earlier version' in line])
        check(len(legacy) == 1 and not legacy[0].exists(), f'v0.2.66 overlay ({label}) removed')
        check(overlay.parent.name == mods.STORE, f'v0.2.66 overlay ({label}) replaced by a v2 overlay')
        recovered = (free(state) - space) / MB
        print(f'   free space recovered: {recovered:.1f} MB')
        if readonly:
            check(recovered > 60, f'v0.2.66 copies ({label}) freed their space')
        check(inventory(game) == before, f'originals unchanged after migration ({label})')
    game = make_game(work_d)
    mod_root = make_mod(work_d)
    state = work_d / f'state-legacy-{uuid.uuid4().hex[:6]}'
    state.mkdir()
    old.build_overlay(game, state, mod_root, True, ['One'])
    (legacy,) = list((state / 'mod-overlays').glob('overlay-*'))
    (legacy / 'player notes.txt').write_text('mine')
    logged = []
    build(game, state, mod_root, log=logged.append)
    check((legacy / 'player notes.txt').read_text() == 'mine', 'a v0.2.66 overlay with a file of its own is kept')
    print('   log:', [line for line in logged if 'left' in line])

    print('== cleanup with a planted junction into the original game', flush=True)
    game = make_game(work_d)
    mod_root = make_mod(work_d)
    state = work_d / f'state-planted-{uuid.uuid4().hex[:6]}'
    state.mkdir()
    overlay = build(game, state, mod_root)
    import _winapi
    _winapi.CreateJunction(str(game / '_data'), str(overlay / 'planted'))
    before = inventory(game)
    build(game, state, mod_root, enabled=False)
    check(not overlay.exists(), 'the overlay with a planted junction is removed')
    check(inventory(game) == before, 'nothing behind the planted junction was touched')

    print('ALL PASS' if ok else 'SOME CHECKS FAILED', flush=True)
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
