"""Validate the published old helper against a local candidate, not online discovery.

The existing packaged-helper e2e stages the real ZIP, runs the supplied old
launcher in helper mode, checks applied player bytes, then rolls back in-process.
Unlike the older legacy-launcher e2e, it accepts the Go-only v0.2.67 package.
This wrapper adds disposable player data, independent staging/rollback hashes,
and mandatory native Windows contract tests; skipped tests fail the gate.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import zipfile


WORKSPACE = '.order1886-update'
HELPER_TEST = 'TestPackagedHelperBinaryApplies'
CONTRACT_TESTS = (
    'TestStageVerifiedPackageAtUnicodePath',
    'TestRejectArchiveIntegrityOrProvenanceMismatch',
    'TestRejectWindowsArchiveAliasesAndLinks',
    'TestTransactionUpdatesAndRollsBackOnlyPackageFiles',
    'TestInterruptedTransactionRecoversAtEveryFileBoundary',
    'TestActualProcessTerminationReleasesLockAndRecovers',
    'TestCancellationRollsBackAndNewAttemptWorks',
    'TestTransactionRefusesModifiedFilesAndUnownedCollisions',
    'TestApplyRequiresTheRecordedPlayerState',
    'TestRetiredLauncherIsDeletedAfterReplacementsAndRestored',
    'TestLockedWindowsLibraryAutomaticallyRestoresPreviousVersion',
    'TestTransactionRejectsStageJunction',
    'TestGoSessionLockBlocksActualPythonBackendLock',
    'TestActualPythonBackendLockBlocksGoUntilRelease',
)


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def sha256(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def snapshot(root):
    return {
        path.relative_to(root).as_posix(): sha256(path)
        for path in sorted(root.rglob('*'))
        if path.is_file() and WORKSPACE not in path.relative_to(root).parts
    }


def write_json(path, value):
    path.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def seed_player(installation, game):
    # Same synthetic save/settings/legacy-overlay layout as issue76/player_data.py.
    state = installation / 'user' / 'order1886'
    saves = state / 'savedata' / '1' / 'CUSA00035'
    for name in ('Profile', 'Playthrough00', 'Playthrough01'):
        for folder, filename, size in (
            (saves / name, 'data.bin', 64 * 1024),
            (saves / (name + '.sce_sys'), 'param.bin', 1024),
        ):
            folder.mkdir(parents=True, exist_ok=True)
            (folder / filename).write_bytes(os.urandom(size))
    write_json(state / 'settings.json', {
        'game_dir': str(game), 'display_mode': 'windowed',
        'mods_dir': 'user/order1886/mods', 'mods_enabled': True,
        'mod_order': ['One'], 'button_prompts': 'xbox',
        'show_fps': False, 'game_menu': True,
    })
    (state / 'runtime.ini').write_text('display_mode=windowed\nshow_fps=0\n', encoding='utf-8')
    # An existing session file permits an exact byte-for-byte rollback comparison.
    (state / 'session.lock').touch(exist_ok=True)
    legacy = state / 'mod-overlays'
    generation = legacy / ('overlay-' + 'c' * 32)
    (generation / '_data').mkdir(parents=True, exist_ok=True)
    (legacy / '.order1886-owned').write_text('The Order: 1886 asset overlays v1\n', encoding='utf-8')
    (generation / '_data' / 'asset').write_bytes(os.urandom(4096))
    write_json(legacy / 'active.json', {'active': generation.name})
    # Profile-local mods are checked while applied by the existing helper e2e.
    # Root-level unowned mods are also included in the independent rollback hash.
    for root in (state / 'mods', installation / 'mods'):
        folder = root / 'One' / '_data'
        folder.mkdir(parents=True, exist_ok=True)
        (folder / 'asset').write_bytes(os.urandom(4096))
    game.mkdir(parents=True)
    (game / 'eboot.bin').write_bytes(os.urandom(4096))


def run_tests(repo, package, tests, evidence, env, tags=None):
    command = ['go', 'test', '-json', '-count=1', '-timeout=12m']
    if tags:
        command += ['-tags', tags]
    command += [package, '-run', '^(' + '|'.join(tests) + ')$']
    passed = set()
    skipped = []
    with evidence.open('w', encoding='utf-8') as log:
        with subprocess.Popen(
            command, cwd=repo / 'launcher-go', env=env,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, encoding='utf-8', errors='replace',
        ) as process:
            for line in process.stdout:
                log.write(line)
                log.flush()
                try:
                    event = json.loads(line)
                except json.JSONDecodeError:
                    print(line, end='', flush=True)
                    continue
                if event.get('Output'):
                    print(event['Output'], end='', flush=True)
                if event.get('Action') == 'pass' and event.get('Test'):
                    passed.add(event['Test'])
                if event.get('Action') == 'skip':
                    skipped.append(event.get('Test', package))
            result = process.wait()
    require(result == 0, f'{package} failed; see {evidence.name}')
    require(not skipped, f'Validation tests skipped: {skipped}')
    require(set(tests) <= passed, f'Tests did not pass: {sorted(set(tests) - passed)}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('old', 'candidate', 'work', 'evidence'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--source-revision', required=True)
    args = parser.parse_args()
    require(sys.platform == 'win32', 'This gate must run with native Windows Python and Go')
    repo = Path(__file__).resolve().parents[2]
    old, candidate, work, evidence = (
        path.resolve() for path in (args.old, args.candidate, args.work, args.evidence)
    )
    evidence.mkdir(parents=True, exist_ok=True)
    require((old / 'package-manifest.json').is_file(), 'Old package manifest missing')
    launcher = old / 'The Order 1886.exe'
    require(launcher.is_file(), 'Published old launcher missing')
    require(candidate.is_file(), 'Candidate ZIP missing')
    work.mkdir(parents=True, exist_ok=False)
    game = work / 'Disposable game CUSA00035'
    seed_player(old, game)
    before = snapshot(old)
    game_before = snapshot(game)
    write_json(evidence / 'old-installation-sha256.json', before)
    write_json(evidence / 'inputs.json', {
        'old_launcher_sha256': sha256(launcher),
        'candidate': candidate.name, 'candidate_sha256': sha256(candidate),
        'coverage': 'packaged helper only; no online release discovery or GUI relaunch',
    })
    env = os.environ.copy()
    env.update({
        'ORDER1886_E2E_OLD': str(old),
        'ORDER1886_E2E_CANDIDATE': str(candidate),
        'ORDER1886_E2E_WORK': str(work),
        'ORDER1886_E2E_LAUNCHER': str(launcher),
    })
    run_tests(repo, './internal/updatehost', [HELPER_TEST],
              evidence / 'packaged-helper.jsonl', env, tags='e2e')

    installation = work / 'helper-installation'
    stage = work / 'helper-stage'
    # Compare the actual stage with the actual candidate, including its manifest.
    with zipfile.ZipFile(candidate) as archive:
        candidate_files = {}
        prefix = 'The Order 1886/'
        manifest = json.loads(archive.read(prefix + 'package-manifest.json').decode('utf-8-sig'))
        require(manifest['product'] == 'The Order: 1886', 'Candidate product identity mismatch')
        require(manifest['platform'] == 'windows-x86_64', 'Candidate platform identity mismatch')
        require(manifest['source_revision'] == args.source_revision, 'Candidate source revision mismatch')
        require(manifest['update_abi'] == 'order1886-update-2', 'Candidate update ABI mismatch')
        for entry in archive.infolist():
            if entry.is_dir():
                continue
            require(entry.filename.startswith(prefix), 'Unexpected candidate ZIP root')
            with archive.open(entry) as stream:
                candidate_files[entry.filename[len(prefix):]] = hashlib.file_digest(stream, 'sha256').hexdigest()
    require(snapshot(stage) == candidate_files, 'Staged files do not match the candidate ZIP')
    write_json(evidence / 'staged-candidate-sha256.json', candidate_files)
    require(candidate_files['bin/order1886-runtime.exe'] == manifest['runtime_sha256'],
            'Candidate runtime hash does not match its manifest')
    shutil.copyfile(stage / 'package-manifest.json', evidence / 'candidate-manifest.json')

    workspace = installation / WORKSPACE
    journal_path = workspace / 'journal.json'
    result_path = workspace / 'last-result.json'
    for path in (journal_path, result_path):
        shutil.copyfile(path, evidence / path.name)
    journal = json.loads(journal_path.read_text(encoding='utf-8-sig'))
    result = json.loads(result_path.read_text(encoding='utf-8-sig'))
    require(journal['phase'] == 'rolled_back', 'Candidate transaction was not rolled back')
    require(result['action'] == 'rollback' and result['phase'] == 'rolled_back'
            and result['recovered'] and not result['recovery_failed'], 'Rollback result is not successful')
    old_manifest = json.loads((old / 'package-manifest.json').read_text(encoding='utf-8-sig'))
    old_owned = {entry['path'] for entry in old_manifest['files']} | {'package-manifest.json'}
    expected_changes = {
        name: (before.get(name, ''), candidate_files.get(name, ''))
        for name in before.keys() | candidate_files.keys()
        if (name in candidate_files or name in old_owned)
        and before.get(name, '') != candidate_files.get(name, '')
    }
    actual_changes = {
        entry['path']: (entry['old_sha256'], entry['new_sha256'])
        for entry in journal['files']
    }
    require(actual_changes == expected_changes, 'Transaction did not target exactly the candidate changes')
    restored = snapshot(installation)
    write_json(evidence / 'restored-installation-sha256.json', restored)
    require(restored == before, 'Rollback did not restore every package/player/mod byte')
    require(snapshot(game) == game_before, 'Disposable configured game directory changed')
    require(snapshot(old) == before, 'Source old installation was modified by the e2e')

    run_tests(repo, './internal/updates', CONTRACT_TESTS,
              evidence / 'windows-updater-contracts.jsonl', env)
    message = (
        'PASS: published v0.2.67 helper applied the real candidate; staging matched the ZIP, '
        'applied profile data was preserved, and rollback restored the complete installation. '
        'Native Windows updater contracts passed without skips. '
        'Helper-only gate: no full online discovery, GUI relaunch, gameplay, or real power-loss validation.\n'
    )
    (evidence / 'validation.txt').write_text(message, encoding='utf-8')
    print(message, end='')


if __name__ == '__main__':
    main()
