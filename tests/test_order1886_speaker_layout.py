"""PROJECT AUDIO (AUDIO-CP-002): the launcher's Speakers setting.

One persistent value, settings.json "speaker_layout" (auto | stereo | 5.1 | 7.1), owned by the
launcher and edited in place by F1 (gpu/shim/ps4_settings.cpp StoreLauncherString). Only an
explicit layout reaches the runtime, as ORDER1886_AUDIO_SPEAKERS=2|6|8, the override
src/runtime_audio.c speakers_for() already honours. Auto exports nothing, so the runtime keeps
reporting the host device's layout (#69).
"""
import json
import os
from pathlib import Path
import tempfile
import time
import unittest

import order1886
from launcher import order1886_common as common
from launcher.order1886_options import FIELDS

ROOT = Path(__file__).resolve().parents[1]


def environment(settings, inherited=None):
    with tempfile.TemporaryDirectory() as state:
        return order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', Path(state), settings, inherited or {})


class SpeakerLayoutValuesTests(unittest.TestCase):
    def test_values_match_the_runtime_override(self):
        # speakers_for() accepts exactly 2, 6 and 8 (src/runtime_audio.c).
        self.assertEqual(order1886.SPEAKER_LAYOUTS, {'auto': None, 'stereo': 2, '5.1': 6, '7.1': 8})
        source = (ROOT / 'src/runtime_audio.c').read_text(encoding='utf-8')
        self.assertIn('if (n==2 || n==6 || n==8) return n;', source)

    def test_invalid_values_fall_back_to_auto(self):
        for value in ('auto', None, '', 'quad', 2, '2', 'STEREO', ['stereo'], {'a': 1}):
            with self.subTest(value=value):
                expected = value if value == 'auto' else 'auto'
                self.assertEqual(order1886.speaker_layout(value), expected)
        for value in ('stereo', '5.1', '7.1'):
            self.assertEqual(order1886.speaker_layout(value), value)


class SpeakerLayoutEnvironmentTests(unittest.TestCase):
    def test_auto_and_missing_export_nothing(self):
        for settings in ({}, {'speaker_layout': 'auto'}, {'speaker_layout': 'bogus'}):
            with self.subTest(settings=settings):
                self.assertNotIn('ORDER1886_AUDIO_SPEAKERS', environment(settings))

    def test_explicit_layouts_export_the_override(self):
        for layout, speakers in (('stereo', '2'), ('5.1', '6'), ('7.1', '8')):
            with self.subTest(layout=layout):
                self.assertEqual(environment({'speaker_layout': layout})['ORDER1886_AUDIO_SPEAKERS'], speakers)

    def test_an_inherited_override_is_still_filtered(self):
        # The launcher environment keeps stripping inherited ORDER1886_* (order1886.py):
        # a stale shell value must not override the player's Auto.
        self.assertNotIn('ORDER1886_AUDIO_SPEAKERS', order1886.DIAGNOSTIC_ENVIRONMENT)
        env = environment({'speaker_layout': 'auto'}, {'ORDER1886_AUDIO_SPEAKERS': '8', 'PATH': ''})
        self.assertNotIn('ORDER1886_AUDIO_SPEAKERS', env)
        env = environment({'speaker_layout': 'stereo'}, {'ORDER1886_AUDIO_SPEAKERS': '8', 'PATH': ''})
        self.assertEqual(env['ORDER1886_AUDIO_SPEAKERS'], '2')


class SpeakerLayoutLauncherTests(unittest.TestCase):
    def test_field_offers_the_four_choices_with_auto_default(self):
        field = next(f for f in FIELDS if f['key'] == 'speaker_layout')
        self.assertEqual(field['kind'], 'select')
        self.assertEqual(field['default'], 'auto')
        self.assertEqual([c['value'] for c in field['choices']], ['auto', 'stereo', '5.1', '7.1'])
        self.assertEqual([c['label'] for c in field['choices']],
                         ['Auto (default)', 'Stereo (2.0)', 'Surround (5.1)', 'Surround (7.1)'])
        self.assertTrue(all(c['available'] for c in field['choices']))
        self.assertEqual((field['page'], field['section']), ('game', 'Audio'))
        self.assertIn('distant or echoey', field['description'])
        # The centre-channel cause is a hypothesis (AUDIO-CP-001a): the UI must not state it as fact.
        self.assertNotIn('puts voices on the centre speaker', field['description'])

    def test_load_defaults_and_normalises(self):
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            self.assertEqual(common.load_launch_settings(state, {})['speaker_layout'], 'auto')
            self.assertEqual(common.load_launch_settings(state, {'speaker_layout': 'nonsense'})['speaker_layout'], 'auto')
            self.assertEqual(common.load_launch_settings(state, {'speaker_layout': 7.1})['speaker_layout'], 'auto')
            self.assertEqual(common.load_launch_settings(state, {'speaker_layout': '5.1'})['speaker_layout'], '5.1')

    def test_backend_command_carries_the_layout(self):
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            for layout in ('auto', 'stereo', '5.1', '7.1'):
                values = common.load_launch_settings(state, {'game_dir': str(state / 'game'), 'speaker_layout': layout})
                command = common.backend_command(values, state=state)
                at = command.index('--speaker-layout')
                self.assertEqual(command[at + 1], layout)

    def test_backend_parser_accepts_every_layout_and_falls_back_on_junk(self):
        parser = order1886.argument_parser()
        base = ['--game-dir', 'g', '--state-dir', 's']
        self.assertEqual(parser.parse_args(base).speaker_layout, 'auto')
        for layout in ('auto', 'stereo', '5.1', '7.1'):
            self.assertEqual(parser.parse_args(base + ['--speaker-layout', layout]).speaker_layout, layout)
        self.assertEqual(parser.parse_args(base + ['--speaker-layout', 'quad']).speaker_layout, 'auto')


class SpeakerLayoutPersistenceTests(unittest.TestCase):
    """The launch makes sure settings.json holds the key F1 edits in place."""

    def write(self, state, value):
        (state / 'settings.json').write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')

    def read(self, state):
        return json.loads((state / 'settings.json').read_text(encoding='utf-8'))

    def test_adds_a_missing_key_and_keeps_everything_else(self):
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            saved = {'game_dir': '/games/x', 'hdr': True, 'aspect_ratio': '16:9', 'future': {'keep': [1, 2]}}
            self.write(state, saved)
            self.assertTrue(order1886.ensure_speaker_layout_setting(state, 'auto'))
            self.assertEqual(self.read(state), {**saved, 'speaker_layout': 'auto'})

    def test_repairs_an_invalid_value_to_the_launch_value(self):
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            self.write(state, {'speaker_layout': 6, 'other': 'x'})
            self.assertTrue(order1886.ensure_speaker_layout_setting(state, 'auto'))
            self.assertEqual(self.read(state), {'speaker_layout': 'auto', 'other': 'x'})

    def test_leaves_a_valid_file_untouched(self):
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            self.write(state, {'speaker_layout': 'stereo'})
            path = state / 'settings.json'
            before = path.read_bytes()
            old = time.time() - 100
            os.utime(path, (old, old))
            self.assertFalse(order1886.ensure_speaker_layout_setting(state, 'stereo'))
            self.assertEqual(path.read_bytes(), before)
            self.assertAlmostEqual(path.stat().st_mtime, old, places=3)

    def test_never_creates_or_rewrites_unreadable_files(self):
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            self.assertFalse(order1886.ensure_speaker_layout_setting(state, 'auto'))
            self.assertFalse((state / 'settings.json').exists())
            for text in ('not json', '[1, 2]', ''):
                (state / 'settings.json').write_text(text, encoding='utf-8')
                self.assertFalse(order1886.ensure_speaker_layout_setting(state, 'auto'))
                self.assertEqual((state / 'settings.json').read_text(encoding='utf-8'), text)

    def test_an_f1_change_survives_the_launcher_reload_and_save(self):
        # F1 rewrites the quoted value in settings.json; the launcher's next load and save keep it.
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            self.write(state, {'game_dir': str(state / 'game'), 'speaker_layout': 'auto', 'hdr': True})
            text = (state / 'settings.json').read_text(encoding='utf-8').replace('"auto"', '"stereo"')
            (state / 'settings.json').write_text(text, encoding='utf-8')
            values = common.load_launch_settings(state)
            self.assertEqual(values['speaker_layout'], 'stereo')
            self.assertTrue(values['hdr'])
            common.save_settings(state / 'settings.json', values)
            self.assertEqual(self.read(state)['speaker_layout'], 'stereo')

    def test_launcher_worker_saves_refuses_and_resets(self):
        from launcher.order1886_worker import Worker
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            worker = Worker(state, ROOT)
            snapshot = worker.dispatch('settings.set', {'values': {'speaker_layout': '5.1'}})
            self.assertEqual(snapshot['settings']['speaker_layout'], '5.1')
            self.assertEqual(self.read(state)['speaker_layout'], '5.1')
            with self.assertRaises(ValueError):
                worker.dispatch('settings.set', {'values': {'speaker_layout': 'quad'}})
            self.assertEqual(self.read(state)['speaker_layout'], '5.1')
            worker.dispatch('settings.reset', {'page': 'game'})
            self.assertEqual(self.read(state)['speaker_layout'], 'auto')

    def test_menu_import_never_touches_the_layout(self):
        # The layout is not a runtime.ini key: an F1 runtime.ini save cannot revert it.
        self.assertNotIn('speaker_layout', order1886.MENU_SETTING_MAP)
        with tempfile.TemporaryDirectory() as state:
            state = Path(state)
            self.write(state, {'speaker_layout': 'stereo'})
            old = time.time() - 100
            os.utime(state / 'settings.json', (old, old))
            (state / 'runtime.ini').write_text('speaker_layout=7.1\nhdr=1\n', encoding='utf-8')
            imported = order1886.menu_settings_import(state, {'speaker_layout': 'stereo', 'hdr': False})
            self.assertNotIn('speaker_layout', imported)
            self.assertEqual(imported, {'hdr': True})


if __name__ == '__main__':
    unittest.main()
