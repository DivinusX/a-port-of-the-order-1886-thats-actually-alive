"""Issue #92: synthetic metadata and tiny ELF files, never proprietary game data.

Native Windows path folding is conditional; mixed-case Linux folders use real paths.
Native DLC compatibility is exercised separately by test_content.ContentTests.
"""
from contextlib import redirect_stderr, redirect_stdout
import io
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from test_content import sfo_fixture
import order1886
from launcher import order1886_common as common
from launcher import order1886_worker as worker


EDITIONS = ('CUSA00076', 'CUSA00035', 'CUSA00070', 'CUSA00100', 'CUSA00670', 'CUSA00785')
BASE = {'TITLE': 'The Order: 1886', 'TITLE_ID': 'CUSA00785', 'CATEGORY': 'gd',
        'APP_VER': '01.00', 'VERSION': '01.00'}
DLC = {'TITLE': "The Knight's Endurance DLC", 'TITLE_ID': 'CUSA00035', 'CATEGORY': 'ac',
       'CONTENT_ID': 'UP9000-CUSA00035_00-TO1886GAMEDLC200', 'VERSION': '01.00'}


def module_fixture():
    """A minimal unpacked PS4 ELF with no imports, exports or relocations.

    Load/dynamic/process-parameter headers and the required tags let cache tests
    execute both preparation tools, rather than replacing them with mock output.
    """
    data = bytearray(0x300)
    struct.pack_into('<16sHHIQQQIHHHHHH', data, 0,
                     b'\x7fELF\x02\x01\x01\x09', 0xfe10, 62, 1, 0, 64, 0, 0,
                     64, 56, 4, 0, 0, 0)
    struct.pack_into('<IIQQQQQQ', data, 64, 1, 5, 0x200, 0, 0, 16, 16, 16)
    struct.pack_into('<IIQQQQQQ', data, 120, 0x61000000, 4, 0x220, 0, 0, 16, 0, 16)
    tags = ((0x61000035, 0), (0x61000037, 1), (0x61000039, 0), (0x6100003f, 0),
            (0x61000029, 0), (0x6100002d, 0), (0x6100002f, 0), (0x61000031, 0), (0, 0))
    struct.pack_into('<IIQQQQQQ', data, 176, 2, 4, 0x240, 0, 0, len(tags) * 16, 0, 8)
    struct.pack_into('<IIQQQQQQ', data, 232, 0x61000001, 4, 0x200, 0, 0, 8, 8, 8)
    data[0x200] = 0xc3
    for index, tag in enumerate(tags):
        struct.pack_into('<QQ', data, 0x240 + index * 16, *tag)
    return bytes(data)


class ContentFixture(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix='order-issue92-')
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.game = self.root / 'GaMe Files renamed CUSA00785'
        self.state = self.root / 'isolated state'
        self.installation = self.root / 'package' / 'bin' / 'launcher'
        self.installation.mkdir(parents=True)
        for owner, key in ((order1886, 'INSTALL_ROOT'), (common, 'ROOT')):
            self.addCleanup(setattr, owner, key, getattr(owner, key))
            setattr(owner, key, self.installation)
        self.write_game(self.game)

    def write_sfo(self, folder, metadata):
        path = folder / 'sce_sys' / 'param.sfo'
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(sfo_fixture(metadata))

    def write_game(self, folder, metadata=None):
        for name in order1886.REQUIRED_FILES:
            path = folder / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b'synthetic placeholder: ' + name.encode())
        (folder / '_data').mkdir(exist_ok=True)
        (folder / 'archivemap.bin').write_bytes(b'synthetic archive map')
        self.write_sfo(folder, BASE if metadata is None else metadata)

    def assert_rejected(self, game, *details):
        with self.assertRaises(ValueError) as raised:
            order1886.inspect_game(game)
        text = str(raised.exception)
        self.assertIn(str(game.resolve()), text)
        for detail in details:
            self.assertIn(detail.lower(), text.lower())
        self.assertRegex(text.lower(), r'select|base|extract|merge|restore|valid')
        return text

    def prepare(self, out):
        with redirect_stdout(io.StringIO()):
            return order1886.prepare_game(self.game, out)

    def write_elf_modules(self):
        for name in ('eboot.bin', 'sce_module/libc.prx', 'sce_module/libSceFios2.prx'):
            (self.game / name).write_bytes(module_fixture())

    def create_worker(self):
        self.state.mkdir(exist_ok=True)
        common.save_settings(self.state / 'settings.json', {'game_dir': str(self.game)})
        app = worker.Worker(self.state, self.installation)
        self.addCleanup(app.close)
        return app


class ContentSelectionTests(ContentFixture):
    def test_all_six_editions_accept_renamed_mixed_case_folders_and_localized_titles(self):
        for title_id in EDITIONS:
            for category in ('gd', 'gp'):
                with self.subTest(title_id=title_id, category=category):
                    metadata = {**BASE, 'TITLE_ID': title_id, 'CATEGORY': category,
                                'TITLE': 'ジ・オーダー DLC is only title text',
                                'CONTENT_ID': f'EP9000-{title_id}_00-THEORDER18860000'}
                    self.write_sfo(self.game, metadata)
                    self.assertEqual(order1886.inspect_game(self.game), metadata)

    def test_folder_title_id_and_dlc_title_text_do_not_classify_content(self):
        renamed = self.game.with_name('CUSA00785')
        self.game.rename(renamed)
        metadata = {**BASE, 'TITLE_ID': 'CUSA00035', 'TITLE': "The Knight's Endurance DLC"}
        self.write_sfo(renamed, metadata)
        self.assertEqual(order1886.inspect_game(renamed), metadata)
        self.write_sfo(renamed, DLC)
        self.assert_rejected(renamed, 'ac', 'CUSA00035', "The Knight's Endurance DLC")

    def test_dlc_only_root_rejected_before_missing_executable_and_overwritten_base_rejected(self):
        folder = self.root / 'CUSA00785'
        self.write_sfo(folder, DLC)
        for complete in (False, True):
            with self.subTest(complete_base_files=complete):
                if complete:
                    self.write_game(folder, DLC)
                text = self.assert_rejected(folder, 'ac', 'DLC', 'CUSA00035')
                self.assertNotIn('Missing or empty game file', text)

    def test_nested_dlc_is_ignored_but_cannot_replace_invalid_root_metadata(self):
        self.write_sfo(self.game / 'DLC' / 'CUSA00035' / 'endurance', DLC)
        self.assertEqual(order1886.inspect_game(self.game), BASE)
        (self.game / 'sce_sys/param.sfo').unlink()
        self.assert_rejected(self.game, 'param.sfo')

    def test_complete_gp_merged_install_accepted_and_separate_update_rejected(self):
        metadata = {**BASE, 'CATEGORY': 'gp', 'APP_VER': '01.02'}
        self.write_sfo(self.game, metadata)
        self.assertEqual(order1886.inspect_game(self.game), metadata)
        for missing in ('eboot.bin', 'sce_module/libc.prx', 'sce_module/libSceFios2.prx',
                        '_data', 'archivemap.bin'):
            with self.subTest(missing=missing):
                update = self.root / ('update-' + missing.replace('/', '-'))
                self.write_game(update, metadata)
                path = update / missing
                path.rmdir() if path.is_dir() else path.unlink()
                self.assert_rejected(update, 'gp', 'update', 'merge')

    def test_gd_preserves_required_files_and_archive_completeness(self):
        for missing in ('eboot.bin', 'sce_module/libc.prx', 'sce_module/libSceFios2.prx',
                        '_data', 'archivemap.bin'):
            with self.subTest(missing=missing):
                folder = self.root / ('base-' + missing.replace('/', '-'))
                self.write_game(folder)
                path = folder / missing
                path.rmdir() if path.is_dir() else path.unlink()
                self.assert_rejected(folder, missing)
        (self.game / 'eboot.bin').write_bytes(b'')
        self.assert_rejected(self.game, 'eboot.bin')

    def test_missing_empty_and_malformed_root_sfo_have_actionable_errors(self):
        path = self.game / 'sce_sys/param.sfo'
        valid = sfo_fixture(BASE)
        bad_offset = bytearray(valid)
        struct.pack_into('<I', bad_offset, 12, 0xfffffff0)
        for value in (None, b'', b'not a PSF', valid[:19], bytes(bad_offset)):
            with self.subTest(value=value):
                if value is None:
                    path.unlink()
                else:
                    path.write_bytes(value)
                self.assert_rejected(self.game, 'param.sfo')

    def test_missing_and_unsupported_category_are_not_assumed_to_be_a_base(self):
        for category in (None, '', 'gD', 'zz', 'sd'):
            with self.subTest(category=category):
                metadata = {**BASE}
                if category is None:
                    metadata.pop('CATEGORY')
                else:
                    metadata['CATEGORY'] = category
                self.write_sfo(self.game, metadata)
                self.assert_rejected(self.game, 'CATEGORY')

    def test_base_missing_app_ver_is_compatible_but_update_requires_it(self):
        metadata = {key: value for key, value in BASE.items() if key != 'APP_VER'}
        self.write_sfo(self.game, metadata)
        self.assertEqual(order1886.inspect_game(self.game), metadata)
        self.write_sfo(self.game, {**metadata, 'CATEGORY': 'gp'})
        self.assert_rejected(self.game, 'APP_VER', 'gp')
        self.write_sfo(self.game, {key: value for key, value in metadata.items() if key != 'VERSION'})
        self.assertNotIn('VERSION', order1886.inspect_game(self.game))

    def test_optional_versions_require_nn_dot_nn_text(self):
        for key in ('APP_VER', 'VERSION'):
            for value in ('', '1.00', '01.0', '01.000', '01x00', ' 01.00', '01.00\n', 100):
                with self.subTest(key=key, value=value):
                    self.write_sfo(self.game, {**BASE, key: value})
                    self.assert_rejected(self.game, key)

    def test_optional_content_id_requires_standard_form_and_matching_metadata_title_id(self):
        self.assertNotIn('CONTENT_ID', order1886.inspect_game(self.game))
        for content_id in ('UP9000-CUSA00035_00-THEORDER18860000', '', 'CUSA00785',
                           'UP9000-CUSA00785_00-SHORT', 'up9000-CUSA00785_00-THEORDER18860000',
                           'UP9000-CUSA00785_00-THEORDER18860000\n', 123):
            with self.subTest(content_id=content_id):
                self.write_sfo(self.game, {**BASE, 'CONTENT_ID': content_id})
                self.assert_rejected(self.game, 'CONTENT_ID')

    def test_identity_and_classification_fields_must_be_nonempty_text(self):
        for key in ('TITLE', 'TITLE_ID', 'CATEGORY'):
            values = (None, '', '   ', 1886) if key == 'TITLE' else (None, 1886)
            for value in values:
                with self.subTest(key=key, value=value):
                    metadata = {**BASE}
                    if value is None:
                        metadata.pop(key)
                    else:
                        metadata[key] = value
                    self.write_sfo(self.game, metadata)
                    self.assert_rejected(self.game, key)

    def test_default_discovery_skips_invalid_canonical_and_renamed_candidates(self):
        invalid = self.installation / 'ShadPs4Plus-PkgExtractor-1.1-windows' / 'CUSA00076'
        self.write_game(invalid, DLC)
        self.write_game(self.installation / 'aaa invalid renamed game', {**BASE, 'CATEGORY': 'zz'})
        valid = self.installation / 'zZ VaLiD renamed base'
        self.write_game(valid)
        self.assertEqual(order1886.default_game_dir(), valid)

    @unittest.skipUnless(os.name == 'nt', 'native Windows case-insensitive path coverage unavailable locally')
    def test_native_windows_case_insensitive_selected_path(self):
        folded = self.game.parent / self.game.name.swapcase()
        self.assertTrue(folded.is_dir(), 'test requires a native case-insensitive Windows volume')
        self.assertEqual(order1886.inspect_game(folded), BASE)


class PreparedContentTests(ContentFixture):
    def test_valid_cache_reuse_and_sfo_executable_module_and_output_invalidation(self):
        self.write_elf_modules()
        out = self.state / 'prepared'
        first = self.prepare(out)
        image = out / 'boot-linked.bin'
        marker = {**first, 'synthetic_reuse_marker': True}
        order1886.write_json(out / 'prepared.json', marker)
        old = 1_000_000_000
        os.utime(image, (old, old))
        self.assertTrue(self.prepare(out)['synthetic_reuse_marker'])
        self.assertEqual(image.stat().st_mtime_ns, old * 1_000_000_000)

        self.write_sfo(self.game, {**BASE, 'TITLE': 'Renamed metadata title'})
        changed_sfo = self.prepare(out)
        self.assertNotIn('synthetic_reuse_marker', changed_sfo)
        self.assertNotEqual(first['inputs']['sce_sys/param.sfo'], changed_sfo['inputs']['sce_sys/param.sfo'])
        self.assertNotEqual(image.stat().st_mtime_ns, old * 1_000_000_000)
        for name in ('eboot.bin', 'sce_module/libc.prx'):
            previous = self.prepare(out)
            source = self.game / name
            data = bytearray(source.read_bytes())
            data[0x201] ^= 1
            source.write_bytes(data)
            rebuilt = self.prepare(out)
            self.assertNotEqual(previous['inputs'][name], rebuilt['inputs'][name])
            self.assertNotEqual(previous['image_sha256'], rebuilt['image_sha256'])
        image.write_bytes(b'corrupted synthetic prepared image')
        rebuilt = self.prepare(out)
        self.assertEqual(rebuilt['image_sha256'], order1886.sha256(image))
        self.assertTrue(image.read_bytes().startswith(b'PS4BOOT5'))

    def test_invalid_metadata_blocks_even_an_otherwise_matching_prepared_cache(self):
        self.write_elf_modules()
        out = self.state / 'prepared'
        original = self.prepare(out)
        for metadata in (DLC, {**BASE, 'CATEGORY': 'gp', 'APP_VER': ''},
                         {**BASE, 'CONTENT_ID': 'UP9000-CUSA00035_00-THEORDER18860000'}):
            with self.subTest(metadata=metadata):
                self.write_sfo(self.game, metadata)
                manifest = {**original, 'inputs': {**original['inputs'],
                            'sce_sys/param.sfo': order1886.sha256(self.game / 'sce_sys/param.sfo')}}
                order1886.write_json(out / 'prepared.json', manifest)
                before = {path.name: path.read_bytes() for path in out.iterdir() if path.is_file()}
                with self.assertRaises(ValueError):
                    self.prepare(out)
                self.assertEqual({path.name: path.read_bytes() for path in out.iterdir() if path.is_file()}, before)

    def test_backend_rejects_invalid_metadata_before_preparation_prompts_overlay_or_process(self):
        out = self.state / 'prepared'
        out.mkdir(parents=True)
        (out / 'boot-linked.bin').write_bytes(b'previous prepared image')
        (out / 'prepared.json').write_text('{"previous": "keep"}', encoding='utf-8')
        before = {path.name: path.read_bytes() for path in out.iterdir()}
        invalid = (DLC, {key: value for key, value in BASE.items() if key != 'CATEGORY'},
                   {**BASE, 'CATEGORY': 'gp', 'APP_VER': ''},
                   {**BASE, 'CONTENT_ID': 'UP9000-CUSA00035_00-THEORDER18860000'})
        for metadata in invalid:
            self.write_sfo(self.game, metadata)
            reason = self.assert_rejected(self.game)
            for prepare_only in (False, True):
                with self.subTest(metadata=metadata, prepare_only=prepare_only), \
                        patch.object(subprocess, 'Popen', side_effect=AssertionError('invalid selection launched a process')) as spawn:
                    output = io.StringIO()
                    args = ['--game-dir', str(self.game), '--state-dir', str(self.state),
                            '--runtime', str(self.root / 'unavailable-runtime'), '--button-prompts', 'xbox']
                    if prepare_only:
                        args.append('--prepare-only')
                    with redirect_stdout(output), redirect_stderr(output):
                        self.assertEqual(order1886.main(args), 2)
                    spawn.assert_not_called()
                    self.assertIn(reason, output.getvalue())
                    self.assertEqual({path.name: path.read_bytes() for path in out.iterdir()}, before)
                    files = {path.relative_to(self.state).as_posix() for path in self.state.rglob('*') if path.is_file()}
                    self.assertLessEqual(files, {'prepared/boot-linked.bin', 'prepared/prepared.json',
                                                 'session.lock', 'logs/backend.log'})


class LauncherContentTests(ContentFixture):
    def test_worker_readiness_common_direct_play_and_all_start_modes_reject_same_metadata(self):
        app = self.create_worker()
        for metadata in (DLC, {**BASE, 'CATEGORY': 'zz'}, {key: value for key, value in BASE.items() if key != 'CATEGORY'},
                         {**BASE, 'CATEGORY': 'gp', 'APP_VER': ''}):
            with self.subTest(metadata=metadata):
                self.write_sfo(self.game, metadata)
                reason = self.assert_rejected(self.game)
                readiness = app.snapshot()['game']
                self.assertFalse(readiness['ready'])
                self.assertEqual(readiness['message'], reason)
                self.assertEqual(readiness['metadata'], {})
                with self.assertRaises(ValueError) as raised:
                    common.validate_launch_game(self.game, app.settings())
                self.assertEqual(str(raised.exception), reason)
                with patch.object(common, 'session_worker', side_effect=AssertionError('invalid worker launch')) as session:
                    for mode in ('play', 'prepare', 'verify'):
                        with self.subTest(mode=mode), self.assertRaises(ValueError) as raised:
                            app.start({'mode': mode})
                        self.assertEqual(str(raised.exception), reason)
                    session.assert_not_called()
                self.assertFalse(app.busy)
                self.assertIsNone(app.thread)
                self.assertIsNone(app.stop_file)
                self.assertEqual(list(self.state.glob('launcher-*.log')), [])

    def test_valid_base_and_merged_gp_are_ready_and_start_at_process_boundary(self):
        app = self.create_worker()
        for category in ('gd', 'gp'):
            with self.subTest(category=category):
                metadata = {**BASE, 'CATEGORY': category}
                self.write_sfo(self.game, metadata)
                readiness = app.snapshot()['game']
                self.assertTrue(readiness['ready'])
                self.assertEqual(readiness['metadata'], metadata)
                common.validate_launch_game(self.game, app.settings())
                def finish(command, logfile, sink, cancelled, stop_file, mode, cwd):
                    sink.put(('done', (0, mode, False)))
                with patch.object(common, 'session_worker', side_effect=finish) as session:
                    self.assertTrue(app.start({'mode': 'play'})['started'])
                    app.thread.join(timeout=2)
                    self.assertFalse(app.thread.is_alive())
                    session.assert_called_once()
                self.assertFalse(app.busy)

    def test_independently_configured_cross_edition_dlc_keeps_command_semantics(self):
        dlc = self.root / 'optional DLC' / 'CUSA00035' / 'endurance'
        self.write_sfo(dlc, DLC)
        self.assertEqual(order1886.inspect_game(self.game), BASE)
        common.validate_launch_game(self.game, {'dlc_dir': str(dlc)})
        command = order1886.build_command(self.root / 'runtime', self.state / 'image',
                                          self.game, self.state, dlc_dir=str(dlc))
        self.assertEqual(command[command.index('--app0') + 1], str(self.game.resolve()))
        self.assertEqual(command[command.index('--addcont') + 1], str(dlc.resolve()))
        self.assertEqual(order1886.dlc_folders(dlc.parent.parent), [dlc])
        imports = order1886.build_command(self.root / 'runtime', self.state / 'image',
                                          self.game, self.state, True, str(dlc))
        self.assertIn('--check-imports', imports)
        self.assertNotIn('--addcont', imports)



if __name__ == '__main__':
    unittest.main()
