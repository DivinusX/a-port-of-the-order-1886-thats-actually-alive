import json
import os
from pathlib import Path
import shutil
import stat
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))
import order1886
from scripts import order1886_cache


class ShaderCacheTests(unittest.TestCase):
    def setUp(self):
        self.cache_module = order1886_cache
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.state = self.root / 'state'
        self.cache = self.state / 'gpu' / order1886.SHADER_CACHE_ABI / 'cache' / order1886.TITLE_ID
        self.cache.mkdir(parents=True)
        self.shader = self.cache / '0x0000000000000001_0.spv'
        self.shader.write_bytes(b'cached shader')

    def clear(self, state=None):
        return self.cache_module.clear_shader_cache(state or self.state)

    def link_directory(self, link, destination):
        try:
            link.symlink_to(destination, target_is_directory=True)
        except OSError:
            if os.name != 'nt':
                raise
            import _winapi
            _winapi.CreateJunction(str(destination), str(link))

    def test_removes_only_selected_title_shader_cache(self):
        preserved = [
            self.cache.parent / 'CUSA99999' / 'shader.bin',
            self.state / 'gpu' / 'previous-abi' / 'cache' / order1886.TITLE_ID / 'shader.bin',
            self.state / 'gpu' / order1886.SHADER_CACHE_ABI / 'config.toml',
            self.state / 'settings.json', self.state / 'runtime.ini',
            self.state / 'saves' / 'save.dat', self.state / 'mods' / 'mod.bin',
            self.state / 'backups' / 'save.dat', self.state / 'prepared' / 'eboot.bin',
            self.root / 'game' / 'eboot.bin',
        ]
        for path in preserved:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'preserve me')
        for name in ('0x0000000000000002.meta', 'g_0x0000000000000003.key', 'c_0x0000000000000004.key',
                     'profile.bin', '0x0000000000000005_12.spv.tmp', 'pipeline-binaries/00112233445566ff.bin',
                     'pipeline-binaries/00112233445566ff.bin.159425.3.tmp', 'pipeline-binaries/0000000000000001_00112233445566ff.bin'):
            path = self.cache / name
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(b'engine')

        self.assertTrue(self.clear())
        self.assertFalse(self.cache.exists())
        for path in preserved:
            self.assertEqual(path.read_bytes(), b'preserve me', str(path))

    def test_removes_the_cache_of_every_edition(self):
        other = self.cache.parent / 'CUSA00785' / self.shader.name
        other.parent.mkdir()
        other.write_bytes(b'cached shader')
        self.assertTrue(self.clear())
        self.assertFalse(self.cache.exists())
        self.assertFalse(other.parent.exists())
        self.assertFalse(self.clear())

    def test_missing_cache_is_idempotent(self):
        self.assertTrue(self.clear())
        self.assertFalse(self.clear())

    def test_missing_state_is_idempotent_without_creating_it(self):
        missing = self.root / 'missing-state'
        self.assertFalse(self.clear(missing))
        self.assertFalse(missing.exists())

    def test_active_session_refuses_and_preserves_cache(self):
        with order1886.session_lock(self.state):
            with self.assertRaisesRegex(RuntimeError, 'already running|in use'):
                self.clear()
        self.assertEqual(self.shader.read_bytes(), b'cached shader')

    def test_holds_session_lock_through_deletion(self):
        original = os.unlink

        def checked_remove(path, *args, **kwargs):
            with self.assertRaisesRegex(RuntimeError, 'already running|in use'):
                with order1886.session_lock(self.state):
                    self.fail('Clearing released the session lock before deletion')
            return original(path, *args, **kwargs)

        with patch.object(self.cache_module.os, 'unlink', side_effect=checked_remove) as unlink:
            self.assertTrue(self.clear())
        self.assertTrue(unlink.called)

    def test_manual_clear_removes_build_caches_but_not_unrelated_gpu_data(self):
        gpu = self.state / 'gpu'
        abi = order1886.SHADER_CACHE_ABI
        for key in ('a' * 24, 'b' * 24, 'custom'):
            home = gpu / f'{abi}-{key}'
            cache = home / 'cache' / order1886.TITLE_ID
            cache.mkdir(parents=True)
            (cache / self.shader.name).write_bytes(b'shader')
            (home / 'screenshot.png').write_bytes(b'image')
        self.assertTrue(self.clear())
        for key in ('a' * 24, 'b' * 24):
            home = gpu / f'{abi}-{key}'
            self.assertFalse((home / 'cache' / order1886.TITLE_ID).exists())
            self.assertEqual((home / 'screenshot.png').read_bytes(), b'image')
        self.assertTrue((gpu / f'{abi}-custom' / 'cache' / order1886.TITLE_ID /
                         self.shader.name).is_file())

    def test_folder_name_follows_the_engine_switches(self):
        # Same names as DataBase::Open in cache_storage.cpp (tests/test_blob_index.cpp).
        name = self.cache_module.engine_cache_name
        self.assertEqual(name('CUSA00785', {}), 'CUSA00785-vs1077pi-vs5c48pi-unorm8n1')
        self.assertEqual(name('CUSA00785', {'ORDER1886_UNORM8_DECODE_N1': ''}),
                         'CUSA00785-vs1077pi-vs5c48pi-unorm8n1')
        self.assertEqual(name('CUSA00785', {'ORDER1886_UNORM8_DECODE_N1': '0'}),
                         'CUSA00785-vs1077pi-vs5c48pi')
        self.assertEqual(name('CUSA00785', {'ORDER1886_VS1077_PER_INVOCATION': 'off',
                                            'ORDER1886_VS5C48_PER_INVOCATION': 'no',
                                            'ORDER1886_UNORM8_DECODE_N1': 'False'}),
                         'CUSA00785-vs1077pi')

    def test_clear_removes_every_folder_the_engine_can_use(self):
        other = self.cache.parent / 'CUSA99999-vs1077pi' / 'shader.bin'
        folders = [self.cache.with_name(self.cache.name + suffix)
                   for suffix in ('-vs1077pi-vs5c48pi', '-vs1077pi-vs5c48pi-unorm8n1')]
        for path in (other, *(folder / 'g_0x0000000000000001.key' for folder in folders)):
            path.parent.mkdir()
            path.write_bytes(b'blob')
        shutil.rmtree(self.cache)
        self.assertTrue(self.clear())
        self.assertEqual([folder.exists() for folder in folders], [False, False])
        self.assertTrue(other.is_file())

    def test_clear_leaves_what_the_player_put_beside_the_cache(self):
        folder = self.cache.with_name(self.cache.name + '-my backup')
        folder.mkdir()
        (folder / 'g_0x0000000000000001.key').write_bytes(b'mine')
        archive = self.cache.with_name(self.cache.name + '-backup.zip')
        archive.write_bytes(b'mine')
        engine = self.cache.with_name(self.cache.name + '-vs1077pi-vs5c48pi-unorm8n1')
        engine.mkdir()
        self.assertTrue(self.clear())
        self.assertFalse(engine.exists() or self.cache.exists())
        self.assertEqual((folder / 'g_0x0000000000000001.key').read_bytes(), b'mine')
        self.assertEqual(archive.read_bytes(), b'mine')

    def test_clear_leaves_what_the_player_put_inside_the_cache(self):
        mine = [self.cache / name for name in (
            'notes.txt', 'my shaders.key', 'backup.bin', 'copy of 0x0000000000000001_0.spv',
            'backup/0x0000000000000001_0.spv', 'pipeline-binaries/readme.txt',
            '0x0000000000000001.spv', '0x0000000000000001_1.meta', 'pipeline-binaries/2026_12_01.bin',
            'pipeline-binaries/2026.bin', 'pipeline-binaries/cafe.bin', 'pipeline-binaries/_.bin')]
        for path in mine:
            path.parent.mkdir(exist_ok=True)
            path.write_bytes(b'mine')
        engine = [self.shader] + [self.cache / name for name in (
            '0x0000000000000001.meta', '0x0000000000000001_12.spv', 'c_0x0000000000000001.key',
            'g_0x0000000000000001.key.tmp', 'profile.bin', 'pipeline-binaries/00112233445566ff.bin',
            f'pipeline-binaries/{"ab" * 32}.bin', 'pipeline-binaries/00112233445566ff.bin.12.3.tmp',
            'pipeline-binaries/0123456789abcdef_00112233445566ff.bin')]
        for path in engine:
            path.write_bytes(b'engine')
        self.assertTrue(self.clear())
        self.assertEqual([path.name for path in engine if path.exists()], [])
        for path in mine:
            self.assertEqual(path.read_bytes(), b'mine', str(path))

    def test_a_file_named_like_a_cache_folder_is_left_alone(self):
        odd = self.cache.with_name(self.cache.name + '-vs1077pi')
        build = self.state / 'gpu' / f'{order1886.SHADER_CACHE_ABI}-{"a" * 24}'
        for path in (odd, build):
            path.write_bytes(b'mine')
        self.assertTrue(self.clear())
        self.assertFalse(self.cache.exists())
        for path in (odd, build):
            self.assertEqual(path.read_bytes(), b'mine')

    def test_one_refused_folder_does_not_stop_the_others(self):
        outside = self.root / 'other-drive'
        outside.mkdir()
        (outside / self.shader.name).write_bytes(b'elsewhere')
        self.link_directory(self.cache.with_name(self.cache.name + '-vs1077pi-vs5c48pi-unorm8n1'), outside)
        with self.assertRaisesRegex(ValueError, 'link|reparse|redirect'):
            self.clear()
        self.assertFalse(self.cache.exists())
        self.assertEqual((outside / self.shader.name).read_bytes(), b'elsewhere')

    def test_redirected_state_refuses_and_preserves_cache(self):
        alias = self.root / 'state-link'
        self.link_directory(alias, self.state)
        with self.assertRaisesRegex(ValueError, 'link|reparse|redirect'):
            self.clear(alias)
        self.assertEqual(self.shader.read_bytes(), b'cached shader')

    def test_redirected_state_ancestor_refuses_and_preserves_cache(self):
        alias = self.root / 'root-link'
        self.link_directory(alias, self.root)
        with self.assertRaisesRegex(ValueError, 'link|reparse|redirect'):
            self.clear(alias / 'state')
        self.assertEqual(self.shader.read_bytes(), b'cached shader')

    def test_redirected_cache_ancestors_refuse_without_deleting(self):
        for relative in ('gpu', 'gpu/' + order1886.SHADER_CACHE_ABI,
                         'gpu/' + order1886.SHADER_CACHE_ABI + '/cache'):
            with self.subTest(relative=relative):
                target = self.state / relative
                outside = self.root / ('outside-' + relative.replace('/', '-'))
                target.rename(outside)
                self.link_directory(target, outside)
                try:
                    with self.assertRaisesRegex(ValueError, 'link|reparse|redirect'):
                        self.clear()
                    self.assertEqual(self.shader.read_bytes(), b'cached shader')
                finally:
                    if target.is_symlink():
                        target.unlink()
                    else:
                        target.rmdir()
                    outside.rename(target)

    def test_redirected_title_refuses_without_deleting_external_data(self):
        outside = self.root / 'outside-cache'
        self.cache.rename(outside)
        self.link_directory(self.cache, outside)
        with self.assertRaisesRegex(ValueError, 'link|reparse|redirect'):
            self.clear()
        self.assertEqual((outside / self.shader.name).read_bytes(), b'cached shader')

    def test_link_inside_the_cache_is_neither_followed_nor_removed(self):
        outside = self.root / 'save-data'
        outside.mkdir()
        (outside / 'save.dat').write_bytes(b'precious save')
        (outside / '00112233445566ff.bin').write_bytes(b'precious too')
        for name in ('redirect', 'pipeline-binaries'):
            self.link_directory(self.cache / name, outside)
        self.assertTrue(self.clear())
        self.assertFalse(self.shader.exists())
        self.assertEqual((self.cache / 'redirect' / 'save.dat').read_bytes(), b'precious save')
        self.assertEqual((outside / '00112233445566ff.bin').read_bytes(), b'precious too')

    @unittest.skipUnless(os.name == 'nt', 'Windows junction behavior')
    def test_junction_target_refuses_without_deleting_external_data(self):
        import _winapi
        outside = self.root / 'junction-cache'
        self.cache.rename(outside)
        _winapi.CreateJunction(str(outside), str(self.cache))
        with self.assertRaisesRegex(ValueError, 'link|reparse|redirect'):
            self.clear()
        self.assertEqual((outside / self.shader.name).read_bytes(), b'cached shader')

    def test_io_failure_is_reported_and_lock_released(self):
        with patch.object(self.cache_module.os, 'unlink', side_effect=OSError('device unavailable')):
            with self.assertRaisesRegex(OSError, 'device unavailable'):
                self.clear()
        self.assertEqual(self.shader.read_bytes(), b'cached shader')
        with order1886.session_lock(self.state):
            pass

    @unittest.skipUnless(os.name == 'nt', 'Windows read-only file behavior')
    def test_read_only_shader_failure_is_reported(self):
        self.shader.chmod(stat.S_IREAD)
        try:
            with self.assertRaises(PermissionError):
                self.clear()
            self.assertEqual(self.shader.read_bytes(), b'cached shader')
        finally:
            self.shader.chmod(stat.S_IWRITE | stat.S_IREAD)


if __name__ == '__main__':
    unittest.main()


class SeedBundleTests(unittest.TestCase):
    """Issue #17: shipped seed bundles fill a fresh install's pipeline cache."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.install = Path(self.temp.name) / 'The Order 1886'
        self.state = self.install / 'user' / 'order1886'
        self.state.mkdir(parents=True)
        self.source = self.target()

    def seed(self, abi=None, files=None):
        self.source.mkdir(parents=True, exist_ok=True)
        for name, data in (files or {'g_0x0000000000000001.key': b'key', '0x0000000000000002_0.spv': b'spv',
                                     'profile.bin': b'device',
                                     'x_legacy.bin': b'driver'}).items():
            (self.source / name).write_bytes(data)
        bundle = self.install / 'shader-cache' / order1886.TITLE_ID
        order1886_cache.export_shader_cache_seed(self.source, bundle, order1886.TITLE_ID,
                                                 log=lambda *_: None)
        if abi:
            manifest = bundle / 'bundle.json'
            manifest.write_text(manifest.read_text().replace(
                order1886.SHADER_CACHE_ABI, abi), encoding='utf-8')
        return bundle

    def target(self):
        return order1886_cache.title_cache_dir(self.state, order1886.TITLE_ID)

    def test_export_ships_profile_but_not_driver_binaries(self):
        bundle = self.seed()
        self.assertTrue((bundle / 'blobs' / 'profile.bin').is_file())
        self.assertFalse((bundle / 'blobs' / 'x_legacy.bin').exists())

    def test_import_fills_a_fresh_cache(self):
        self.seed()
        shutil.rmtree(self.source)  # fresh install: nothing captured locally
        receipts = order1886_cache.import_shader_cache_seeds(self.state, self.install,
                                                             log=lambda *_: None)
        self.assertEqual(receipts[0]['imported'], 3)
        self.assertEqual((self.target() / 'g_0x0000000000000001.key').read_bytes(), b'key')

    def test_a_read_only_bundle_leaves_nothing_behind_and_can_be_cleared(self):
        bundle = self.seed()
        shutil.rmtree(self.source)
        blobs = sorted((bundle / 'blobs').iterdir())
        good = blobs[-1].read_bytes()
        blobs[-1].write_bytes(b'damaged')
        for blob in blobs:
            blob.chmod(stat.S_IREAD)
            self.addCleanup(blob.chmod, stat.S_IREAD | stat.S_IWRITE)
        run = lambda: order1886_cache.import_shader_cache_seeds(self.state, self.install, log=lambda *_: None)
        self.assertIn('failed verification', run()[0]['skipped'])
        self.assertEqual(list(self.target().parent.iterdir()), [])
        blobs[-1].chmod(stat.S_IREAD | stat.S_IWRITE)
        blobs[-1].write_bytes(good)
        blobs[-1].chmod(stat.S_IREAD)
        self.assertEqual(run()[0]['imported'], 3)
        self.assertTrue(order1886_cache.clear_shader_cache(self.state))
        self.assertFalse(self.target().exists())

    def test_import_never_touches_a_cache_with_a_session(self):
        self.seed()
        (self.target() / 'profile.bin').parent.mkdir(parents=True, exist_ok=True)
        (self.target() / 'profile.bin').write_bytes(b'this device')
        receipts = order1886_cache.import_shader_cache_seeds(self.state, self.install,
                                                             log=lambda *_: None)
        self.assertEqual(receipts[0]['skipped'], 'cache already in use')
        self.assertEqual((self.target() / 'profile.bin').read_bytes(), b'this device')

    def test_seeds_carry_only_engine_files(self):
        bundle = self.seed(files={'profile.bin': b'device', 'notes.txt': b'private'})
        self.assertEqual([p.name for p in (bundle / 'blobs').iterdir()], ['profile.bin'])
        shutil.rmtree(self.source)
        (bundle / 'evil.key').write_bytes(b'evil')
        manifest = bundle / 'bundle.json'
        data = json.loads(manifest.read_text())
        data['files'] = {'../evil.key': order1886_cache._sha256(bundle / 'evil.key')}
        manifest.write_text(json.dumps(data))
        receipts = order1886_cache.import_shader_cache_seeds(self.state, self.install,
                                                             log=lambda *_: None)
        self.assertIn('does not write', receipts[0]['skipped'])
        self.assertEqual(list(self.target().parent.iterdir()), [])

    def test_import_never_replaces_a_folder_that_holds_something(self):
        self.seed()
        shutil.rmtree(self.source)
        self.target().mkdir(parents=True)
        (self.target() / 'notes.txt').write_bytes(b'mine')
        receipts = order1886_cache.import_shader_cache_seeds(self.state, self.install,
                                                             log=lambda *_: None)
        self.assertEqual(receipts[0]['skipped'], 'cache folder is not empty')
        self.assertEqual([p.name for p in self.target().iterdir()], ['notes.txt'])

    def test_export_never_replaces_a_foreign_blobs_folder(self):
        photos = self.install / 'my files' / 'blobs'
        photos.mkdir(parents=True)
        (photos / 'photo.jpg').write_bytes(b'mine')
        self.source.mkdir(parents=True)
        with self.assertRaisesRegex(ValueError, 'blobs'):
            order1886_cache.export_shader_cache_seed(self.source, photos.parent, order1886.TITLE_ID,
                                                     log=lambda *_: None)
        self.assertEqual((photos / 'photo.jpg').read_bytes(), b'mine')

    def test_export_never_replaces_an_earlier_export_or_its_own_source(self):
        bundle = self.seed()
        (bundle / 'blobs' / 'photo.jpg').write_bytes(b'mine')
        before = {p: p.read_bytes() for p in bundle.rglob('*') if p.is_file()}
        for source, out in ((self.source, bundle), (self.source / 'typo', bundle),
                            (bundle / 'blobs', bundle), (self.source / 'typo', self.install / 'new')):
            with self.assertRaises(ValueError):
                order1886_cache.export_shader_cache_seed(source, out, order1886.TITLE_ID,
                                                         log=lambda *_: None)
        self.assertEqual({p: p.read_bytes() for p in bundle.rglob('*') if p.is_file()}, before)
        self.assertFalse((self.install / 'new').exists())

    def test_tampered_bundle_is_refused_wholesale(self):
        bundle = self.seed()
        shutil.rmtree(self.source)
        (bundle / 'blobs' / 'g_0x0000000000000001.key').write_bytes(b'tampered')
        receipts = order1886_cache.import_shader_cache_seeds(self.state, self.install,
                                                             log=lambda *_: None)
        self.assertIn('failed verification', receipts[0]['skipped'])
        self.assertFalse(self.target().exists())

    def test_abi_mismatch_is_refused(self):
        self.seed(abi='native-ps4-v0')
        shutil.rmtree(self.source)
        receipts = order1886_cache.import_shader_cache_seeds(self.state, self.install,
                                                             log=lambda *_: None)
        self.assertIn('native-ps4-v0', receipts[0]['skipped'])

    def test_prepare_cache_for_launch_creates_the_package_cache_home(self):
        home = self.state / 'gpu' / order1886.SHADER_CACHE_ABI
        self.assertFalse(home.exists())
        order1886_cache.prepare_cache_for_launch(self.state, self.install, log=lambda *_: None)
        self.assertTrue((home / 'cache').is_dir())
