"""Shader-cache seeds (issue #17): import guards, export round trip, migration.

Temporary directories and a stubbed `order1886` module only; no game files.
"""
import contextlib
import json
import os
from pathlib import Path
import sys
import tempfile
import types
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))

_STUB = types.ModuleType('order1886')
_STUB.SHADER_CACHE_ABI = 'native-ps4-v1'
_STUB.editions = types.SimpleNamespace(TITLE_IDS=['CUSA00035'])
sys.modules.setdefault('order1886', _STUB)

import order1886_cache as cache


def _seed_bundle(root, title='CUSA00035', abi='native-ps4-v1', files=None):
    bundle = root / 'shader-cache' / title
    blobs = bundle / 'blobs'
    blobs.mkdir(parents=True)
    manifest = {'title_id': title, 'shader_cache_abi': abi, 'files': {}}
    for name, data in (files or {'g_0x0000000000000001.key': b'key', '0x0000000000000002_0.spv': b'spv'}).items():
        (blobs / name).write_bytes(data)
        import hashlib
        manifest['files'][name] = hashlib.sha256(data).digest().hex()
    (bundle / 'bundle.json').write_text(json.dumps(manifest), encoding='utf-8')
    return bundle


class CacheHomeTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.state = Path(temp.name) / 'user' / 'order1886'
        self.state.mkdir(parents=True)

    def test_ensure_creates_gpu_home(self):
        home = cache.ensure_cache_home(self.state)
        self.assertTrue((home / 'cache').is_dir())
        self.assertEqual(home.name, 'native-ps4-v1')

    def test_shared_cache_is_never_adopted(self):
        # Foreign pipeline keys crash RADV during WarmUp (v0.2.28 hotfix).
        xdg = self.state.parent / 'xdg'
        shared = xdg / 'shadPS4' / 'cache' / 'CUSA00035'
        shared.mkdir(parents=True)
        (shared / 'profile.bin').write_bytes(b'device')
        (shared / 'g_0x0000000000000001.key').write_bytes(b'key')
        with _xdg(xdg):
            self.assertEqual(cache.migrate_shared_caches(self.state, lambda *_: None), 0)
            cache.prepare_cache_for_launch(self.state, log=lambda *_: None)
        self.assertFalse((cache.title_cache_dir(self.state, 'CUSA00035') / 'g_0x0000000000000001.key').exists())
        self.assertEqual((shared / 'g_0x0000000000000001.key').read_bytes(), b'key')  # old folder untouched


_WARMUP_FAULT = """GPU [Common.Filesystem] <Error> io_file.cpp:202 Open: Failed to open the file
Host fault (signal 11) in /usr/lib/libvulkan_radeon.so+0x177830 (?), address 0x196
  #2 /usr/lib/libvulkan_radeon.so+0x177830 (?)
  #5 bin/gpu/libps4gpu.so+0x1b70ae (_ZN6Vulkan28CreateCachedGraphicsPipelineEN2vk6Device)
  #8 bin/gpu/libps4gpu.so+0x1bf135 (_ZN6Vulkan13PipelineCache20LoadGraphicsPipelineERN13Serialization7ArchiveE)
  #11 bin/gpu/libps4gpu.so+0x1c102c (_ZN6Vulkan13PipelineCache6WarmUpERKSt8functionIFvjjEE)
  #15 bin/order1886-runtime.bin+0x9b96 (main)
"""

_OTHER_FAULT = """Host fault (signal 11) in bin/gpu/libps4gpu.so+0x1234 (?), address 0x0
  #2 bin/gpu/libps4gpu.so+0x1234 (_ZN6AmdGpu9Liverpool11ProcessGfxE)
  #3 bin/order1886-runtime.bin+0x9b96 (main)
"""

_WINDOWS_REPLAY_FAILURE = """GPU [Debug] <Critical> GraphicsPipeline: Assertion Failed!
Failed to create graphics pipeline: ErrorInitializationFailed
STOP: GPU library assertion failed (see GPU log above)
"""



KEY = 'g_0x0000000000000001.key'  # a name the engine really writes


class CrashQuarantineTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.state = Path(temp.name) / 'user' / 'order1886'
        (self.state / 'logs').mkdir(parents=True)
        self.cache = cache.title_cache_dir(self.state, 'CUSA00035')
        self.cache.mkdir(parents=True)
        (self.cache / 'profile.bin').write_bytes(b'device')
        (self.cache / KEY).write_bytes(b'key')

    def _last_run(self, log_text, status='failed', started='20261117T065753.878866Z',
                  exit_code=139, abi='native-ps4-v1', environment={}):
        log = self.state / 'logs' / f'{started}-boot.log'
        log.write_text(log_text, encoding='utf-8')
        report = {'status': status, 'exit_code': exit_code, 'log': str(log), 'title_id': 'CUSA00035',
                  'shader_cache_abi': abi, 'started_utc': started}
        if environment is not None:
            report['runtime_environment'] = environment
        (self.state / 'logs' / 'last-run.json').write_text(json.dumps(report), encoding='utf-8')

    def test_warmup_crash_moves_the_cache_aside_once(self):
        self._last_run(_WARMUP_FAULT)
        moved = cache.quarantine_crashed_cache(self.state, log=lambda *_: None)
        self.assertEqual(moved.name, 'CUSA00035.crashed-20261117T065753878866Z')
        self.assertEqual((moved / KEY).read_bytes(), b'key')
        self.assertFalse(self.cache.exists())
        self.cache.mkdir()  # the next boot rebuilds; the same report must not move it again
        (self.cache / 'fresh.key').write_bytes(b'new')
        self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
        self.assertTrue((self.cache / 'fresh.key').exists())

    def test_the_crashed_sessions_folder_is_set_aside_after_a_switch_change(self):
        with patch.dict('os.environ', {'ORDER1886_UNORM8_DECODE_N1': '0'}):
            healthy = cache.title_cache_dir(self.state, 'CUSA00035')
            healthy.mkdir()
            (healthy / KEY).write_bytes(b'healthy')
            self._last_run(_WARMUP_FAULT)
            moved = cache.quarantine_crashed_cache(self.state, log=lambda *_: None)
        self.assertEqual((moved / KEY).read_bytes(), b'key')
        self.assertFalse(self.cache.exists())
        self.assertEqual((healthy / KEY).read_bytes(), b'healthy')

    def test_a_report_without_the_crashed_switches_moves_nothing(self):
        for environment in (None, 'ORDER1886_UNORM8_DECODE_N1=0', [], {'ORDER1886_UNORM8_DECODE_N1': None},
                            {'ORDER1886_PIPELINE_CACHE': '0'}):  # that session replayed no cache at all
            self._last_run(_WARMUP_FAULT, environment=environment)
            self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
        (self.state / 'logs' / 'last-run.json').write_text('[]', encoding='utf-8')
        self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
        self.assertEqual((self.cache / KEY).read_bytes(), b'key')

    def test_an_incomplete_report_moves_nothing_and_does_not_stop_the_launch(self):
        mine = self.cache.with_name(self.cache.name.replace('CUSA00035', 'backup'))
        mine.mkdir()
        report = self.state / 'logs' / 'last-run.json'
        for change in ({'shader_cache_abi': None}, {'log': 5}, {'log': ['a']}, {'title_id': 'backup'},
                       {'title_id': ['CUSA00035']}):
            self._last_run(_WARMUP_FAULT)
            report.write_text(json.dumps(json.loads(report.read_text(encoding='utf-8')) | change),
                              encoding='utf-8')
            self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None), change)
        self.assertEqual((self.cache / KEY).read_bytes(), b'key')
        self.assertTrue(mine.is_dir())

    def test_repeated_crashes_under_changing_switches_each_retire_their_own_folder(self):
        off = {'ORDER1886_UNORM8_DECODE_N1': '0'}
        for run, environment in enumerate(({}, off, {}, off, off)):
            crashed = cache.title_cache_dir(self.state, 'CUSA00035', environ=environment)
            other = cache.title_cache_dir(self.state, 'CUSA00035', environ={} if environment else off)
            for folder in (crashed, other):
                folder.mkdir(exist_ok=True)
                (folder / KEY).write_bytes(folder.name.encode())
            self._last_run(_WARMUP_FAULT, started=f'20261222T01000{run}.000001Z', environment=environment)
            with patch.dict('os.environ', off if run % 2 else {}):
                moved = cache.quarantine_crashed_cache(self.state, log=lambda *_: None)
                self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
            self.assertEqual((moved / KEY).read_bytes(), crashed.name.encode())
            self.assertFalse(crashed.exists())
            self.assertEqual((other / KEY).read_bytes(), other.name.encode())
        self.assertEqual([p for p in self.cache.parent.glob('*.crashed-*')], [moved])

    def test_cleaning_older_quarantines_leaves_the_players_files(self):
        mine = [self.cache.parent / name for name in (
            'CUSA00035.crashed-keep/' + KEY, 'CUSA00035.crashed-20261117T010000Z - copy/' + KEY,
            'CUSA00035.crashed-20261117T010000Z/notes.txt')]
        for path in mine:
            path.parent.mkdir()
            path.write_bytes(b'mine')
        old = mine[2].with_name(KEY)
        old.write_bytes(b'old')
        self._last_run(_WARMUP_FAULT)
        self.assertTrue(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
        self.assertFalse(old.exists())
        for path in mine:
            self.assertEqual(path.read_bytes(), b'mine', str(path))

    def test_an_older_quarantine_that_cannot_be_removed_does_not_stop_recovery(self):
        old = self.cache.parent / 'CUSA00035.crashed-20261117T010000Z'
        old.mkdir()
        (old / KEY).write_bytes(b'old')
        self._last_run(_WARMUP_FAULT)
        with patch.object(cache.os, 'unlink', side_effect=PermissionError('in use')):
            moved = cache.quarantine_crashed_cache(self.state, log=lambda *_: None)
        self.assertEqual((moved / KEY).read_bytes(), b'key')
        self.assertFalse(self.cache.exists())

    def test_windows_startup_assertion_only_retires_the_affected_build(self):
        old = 'native-ps4-v1-' + 'a' * 24
        new = 'native-ps4-v1-' + 'b' * 24
        old_cache = cache.title_cache_dir(self.state, 'CUSA00035', old)
        new_cache = cache.title_cache_dir(self.state, 'CUSA00035', new)
        old_cache.mkdir(parents=True)
        new_cache.mkdir(parents=True)
        (old_cache / 'profile.bin').write_bytes(b'old profile')
        (new_cache / 'profile.bin').write_bytes(b'new profile')
        self._last_run(_WINDOWS_REPLAY_FAILURE, exit_code=23, abi=old)
        cache.prepare_cache_for_launch(self.state, abi=new, log=lambda *_: None)
        self.assertEqual((old_cache / 'profile.bin').read_bytes(), b'old profile')
        self.assertEqual((new_cache / 'profile.bin').read_bytes(), b'new profile')
        moved = cache.quarantine_crashed_cache(self.state, abi=old, log=lambda *_: None)
        self.assertEqual((moved / 'profile.bin').read_bytes(), b'old profile')
        self.assertFalse(old_cache.exists())
        self.assertEqual((self.cache / KEY).read_bytes(), b'key')

    def test_live_graphics_assertion_does_not_retire_the_cache(self):
        ready = 'GPU: window and Vulkan presenter ready; SDK 0x12345678\n'
        self._last_run(ready + _WINDOWS_REPLAY_FAILURE, exit_code=23)
        self.assertIsNone(cache.quarantine_crashed_cache(self.state))
        self.assertEqual((self.cache / KEY).read_bytes(), b'key')

    def test_a_newer_crash_replaces_the_older_quarantine(self):
        self._last_run(_WARMUP_FAULT, started='20261117T010000Z')
        first = cache.quarantine_crashed_cache(self.state, log=lambda *_: None)
        self.cache.mkdir()
        self._last_run(_WARMUP_FAULT, started='20261117T020000Z')
        second = cache.quarantine_crashed_cache(self.state, log=lambda *_: None)
        self.assertFalse(first.exists())
        self.assertTrue(second.is_dir())

    def test_other_crashes_and_clean_exits_leave_the_cache_alone(self):
        for text, status in ((_OTHER_FAULT, 'failed'), (_WARMUP_FAULT, 'process_exited'),
                             ('no fault here', 'failed')):
            self._last_run(text, status=status)
            self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
            self.assertTrue((self.cache / KEY).exists())

    def test_missing_or_broken_report_is_ignored(self):
        self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
        for text in ('{not json', '[' * 200000):
            (self.state / 'logs' / 'last-run.json').write_text(text, encoding='utf-8')
            self.assertIsNone(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
        self.assertTrue(self.cache.is_dir())

    def test_the_players_files_inside_a_crashed_cache_are_kept_across_crashes(self):
        mine = self.cache / 'my backup' / KEY
        mine.parent.mkdir()
        mine.write_bytes(b'mine')
        for run in range(3):
            self._last_run(_WARMUP_FAULT, started=f'20261222T01000{run}.000001Z')
            self.assertTrue(cache.quarantine_crashed_cache(self.state, log=lambda *_: None))
            self.cache.mkdir()
            (self.cache / KEY).write_bytes(b'rebuilt')
        kept = self.cache.parent / 'CUSA00035.crashed-20261222T010000000001Z'
        self.assertEqual({p.relative_to(kept).as_posix() for p in kept.rglob('*') if p.is_file()},
                         {'my backup/' + KEY})
        self.assertEqual((kept / 'my backup' / KEY).read_bytes(), b'mine')

    def test_prepare_skips_seeds_after_a_quarantine(self):
        _seed_bundle(self.state.parent.parent)
        self._last_run(_WARMUP_FAULT)
        self.assertEqual(cache.prepare_cache_for_launch(self.state, log=lambda *_: None), [])
        self.assertFalse(self.cache.exists())


class SeedImportTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.install = Path(temp.name)
        self.state = self.install / 'user' / 'order1886'
        self.state.mkdir(parents=True)

    def test_round_trip_then_never_touches_an_active_cache(self):
        _seed_bundle(self.install)
        receipts = cache.import_shader_cache_seeds(self.state, log=lambda *_: None)
        target = cache.title_cache_dir(self.state, 'CUSA00035')
        self.assertEqual(receipts[0]['imported'], 2)
        self.assertEqual((target / 'g_0x0000000000000001.key').read_bytes(), b'key')
        (target / 'profile.bin').write_bytes(b'device')  # a real session ran
        receipts = cache.import_shader_cache_seeds(self.state, log=lambda *_: None)
        self.assertEqual(receipts[0]['skipped'], 'cache already in use')

    def test_tampered_blob_refuses_the_whole_bundle(self):
        bundle = _seed_bundle(self.install)
        (bundle / 'blobs' / 'g_0x0000000000000001.key').write_bytes(b'tampered')
        receipts = cache.import_shader_cache_seeds(self.state, log=lambda *_: None)
        self.assertIn('failed verification', receipts[0]['skipped'])
        self.assertFalse(cache.title_cache_dir(self.state, 'CUSA00035').exists())

    def test_import_leaves_a_folder_named_like_its_staging_folder(self):
        bundle = _seed_bundle(self.install)
        target = cache.title_cache_dir(self.state, 'CUSA00035')
        mine = target.with_name(target.name + '.importing') / 'mine.txt'
        mine.parent.mkdir(parents=True)
        mine.write_bytes(b'mine')
        good = (bundle / 'blobs' / KEY).read_bytes()
        (bundle / 'blobs' / KEY).write_bytes(b'tampered')
        self.assertIn('skipped', cache.import_shader_cache_seeds(self.state, log=lambda *_: None)[0])
        (bundle / 'blobs' / KEY).write_bytes(good)
        self.assertEqual(cache.import_shader_cache_seeds(self.state, log=lambda *_: None)[0]['imported'], 2)
        self.assertEqual(mine.read_bytes(), b'mine')
        self.assertEqual({p.name for p in target.parent.iterdir()}, {target.name, mine.parent.name})

    def test_a_broken_or_unknown_bundle_does_not_stop_the_next_one(self):
        for name, text in (('A1', '{not json'), ('A2', '[]'), ('A3', '{"files": 3}'), ('B1', None)):
            if text is None:
                _seed_bundle(self.install, title=name)
            else:
                (self.install / 'shader-cache' / name).mkdir(parents=True)
                (self.install / 'shader-cache' / name / 'bundle.json').write_text(text, encoding='utf-8')
        _seed_bundle(self.install)
        with patch('order1886_editions.TITLE_IDS', ('CUSA00035', 'A1', 'A2', 'A3')):
            receipts = cache.import_shader_cache_seeds(self.state, log=lambda *_: None)
        self.assertEqual(['imported' in r for r in receipts], [False, False, False, False, True])
        self.assertEqual([p.name for p in cache.title_cache_dir(self.state, 'CUSA00035').parent.iterdir()],
                         [cache.title_cache_dir(self.state, 'CUSA00035').name])

    def test_abi_mismatch_is_refused(self):
        _seed_bundle(self.install, abi='native-ps4-v0')
        receipts = cache.import_shader_cache_seeds(self.state, log=lambda *_: None)
        self.assertIn('native-ps4-v0', receipts[0]['skipped'])

    def test_export_then_import(self):
        source = cache.title_cache_dir(self.state, 'CUSA00035')
        source.mkdir(parents=True)
        (source / 'g_0x0000000000000001.key').write_bytes(b'key')
        (source / '0x0000000000000002_0.spv').write_bytes(b'spv')
        (source / 'profile.bin').write_bytes(b'device')  # ships: replay gate for the device
        (source / '0000000000000001_legacy.bin').write_bytes(b'driver')  # stays behind
        out = self.install / 'bundle'
        cache.export_shader_cache_seed(source, out, 'CUSA00035', log=lambda *_: None)
        self.assertTrue((out / 'blobs' / 'profile.bin').exists())
        self.assertFalse((out / 'blobs' / '0000000000000001_legacy.bin').exists())
        (source / 'g_0x0000000000000001.key').write_bytes(b'changed after export')
        (self.install / 'shader-cache').mkdir()
        out.rename(self.install / 'shader-cache' / 'CUSA00035')
        fresh = self.install / 'pkg2' / 'user' / 'order1886'
        fresh.mkdir(parents=True)
        receipts = cache.import_shader_cache_seeds(fresh, self.install, log=lambda *_: None)
        self.assertEqual(receipts[0]['imported'], 3)  # keys, spv, profile
        self.assertEqual(
            (cache.title_cache_dir(fresh, 'CUSA00035') / 'g_0x0000000000000001.key').read_bytes(), b'key')

    def test_seed_from_other_shader_switches_is_not_replayed(self):
        capture = cache.title_cache_dir(self.state, 'CUSA00035')
        capture.mkdir(parents=True)
        (capture / 'g_0x0000000000000001.key').write_bytes(b'key')
        cache.export_shader_cache_seed(capture, self.install / 'shader-cache' / 'CUSA00035',
                                       'CUSA00035', log=lambda *_: None)
        fresh = self.install / 'pkg2' / 'user' / 'order1886'
        with patch.dict('os.environ', {'ORDER1886_UNORM8_DECODE_N1': '0'}):
            receipts = cache.import_shader_cache_seeds(fresh, self.install, log=lambda *_: None)
            self.assertIn('-unorm8n1', receipts[0]['skipped'])
            self.assertFalse(cache.title_cache_dir(fresh, 'CUSA00035').exists())

    def test_seed_from_another_build_is_not_replayed(self):
        old = 'native-ps4-v1-' + 'a' * 24
        new = 'native-ps4-v1-' + 'b' * 24
        capture = cache.title_cache_dir(self.state, 'CUSA00035', old)
        capture.mkdir(parents=True)
        (capture / 'g_0x0000000000000001.key').write_bytes(b'key')
        cache.export_shader_cache_seed(capture, self.install / 'shader-cache' / 'CUSA00035',
                                       'CUSA00035', log=lambda *_: None)
        cache.prepare_cache_for_launch(self.state, self.install, abi=new, log=lambda *_: None)
        self.assertFalse(cache.title_cache_dir(self.state, 'CUSA00035', new).exists())
        fresh = self.install / 'pkg2' / 'user' / 'order1886'
        cache.prepare_cache_for_launch(fresh, self.install, abi=old, log=lambda *_: None)
        self.assertEqual((cache.title_cache_dir(fresh, 'CUSA00035', old) /
                          'g_0x0000000000000001.key').read_bytes(), b'key')

    def test_prepare_survives_a_broken_seed(self):
        bundle = _seed_bundle(self.install)
        (bundle / 'bundle.json').write_text('{not json', encoding='utf-8')
        receipts = cache.prepare_cache_for_launch(self.state, log=lambda *_: None)
        self.assertEqual([sorted(r) for r in receipts], [['bundle', 'skipped', 'title_id']])


@contextlib.contextmanager
def _xdg(path):
    old = os.environ.get('XDG_DATA_HOME')
    os.environ['XDG_DATA_HOME'] = str(path)
    try:
        yield
    finally:
        if old is None:
            os.environ.pop('XDG_DATA_HOME', None)
        else:
            os.environ['XDG_DATA_HOME'] = old


if __name__ == '__main__':
    unittest.main()
