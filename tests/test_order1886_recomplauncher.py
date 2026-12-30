# SPDX-License-Identifier: GPL-2.0-or-later
"""recomplauncher.json (#85) against the settings, editions and state layout the port really uses.

RecompLauncher edits settings.json with the values this file lists and starts a session with it,
so a value the launcher refuses would stop Play. Values are decoded the way RecompLauncher's JSON
settings file does it (profile.rs File::set): parsed as JSON, otherwise kept as a string. The mouse
settings go to runtime.ini, their one authority, as whole numbers.
"""
import json
import os
from pathlib import Path
import tempfile
import time
import unittest
from unittest.mock import patch

import order1886
from launcher import order1886_common as legacy
from launcher import order1886_worker as worker
from tests import test_order1886_f1_persistence as f1

ROOT = Path(__file__).resolve().parents[1]
MANIFEST = json.loads((ROOT / 'recomplauncher.json').read_text(encoding='utf-8'))
STATE = '{install}/' + legacy.STATE.relative_to(legacy.ROOT).as_posix()


def decoded(text):
    try:
        return json.loads(text)
    except ValueError:
        return text


def slider_values(slider):
    low, high, step = slider['min'], slider['max'], slider.get('step', 1)
    return sorted({low, high, low + step, high - step})


def in_mouse_file(setting):
    return setting.get('in', 'main') == 'mouse'


class RecompLauncherSettingsTests(unittest.TestCase):
    def test_exactly_the_mouse_settings_go_to_runtime_ini(self):
        keys = {True: set(), False: set()}
        for setting in MANIFEST['settings']:
            keys[in_mouse_file(setting)].update(setting['defaults'])
        self.assertEqual(keys[True], set(order1886.mouse_controls.SCHEMA))
        self.assertFalse(keys[False] & set(order1886.mouse_controls.SCHEMA))

    def test_every_choice_and_slider_value_is_accepted_at_play(self):
        for setting in MANIFEST['settings']:
            with self.subTest(setting=setting['id']):
                if 'slider' in setting:
                    slider = setting['slider']
                    patches = [{slider['key']: decoded(slider['format'] % value)}
                               for value in slider_values(slider)]
                else:
                    patches = [{key: decoded(value) for key, value in choice['set'].items()}
                               for choice in setting['choices']]
                for values in patches:
                    if in_mouse_file(setting):
                        for key, value in values.items():
                            low, high, *_ = order1886.mouse_controls.SCHEMA[key]
                            self.assertIs(type(value), int)
                            self.assertTrue(low <= value <= high, (key, value))
                    else:
                        worker.validate_patch(values)

    def test_defaults_match_the_launchers_own(self):
        defaults = legacy.load_launch_settings(Path(tempfile.gettempdir()), {})
        for setting in MANIFEST['settings']:
            for key, value in setting['defaults'].items():
                with self.subTest(setting=setting['id'], key=key):
                    self.assertEqual(decoded(value), defaults[key])

    def test_a_settings_file_recomplauncher_wrote_starts_a_session(self):
        # Every setting on a non-default choice at once, as a player could leave them.
        values, mouse = {}, {}
        for setting in MANIFEST['settings']:
            target = mouse if in_mouse_file(setting) else values
            if 'slider' in setting:
                slider = setting['slider']
                target[slider['key']] = decoded(slider['format'] % slider['max'])
            else:
                target.update({key: decoded(value) for key, value in setting['choices'][-1]['set'].items()})
        with tempfile.TemporaryDirectory() as temp:
            state = Path(temp) / 'user'
            state.mkdir()
            (state / 'settings.json').write_text(json.dumps(values, indent=2) + '\n', encoding='utf-8')
            (state / 'runtime.ini').write_text(''.join(f'{key}={value}\n' for key, value in mouse.items()),
                                               encoding='utf-8')
            app = worker.Worker(state, worker.PROJECT_ROOT)
            loaded = app.settings()
            for key, value in {**values, **mouse}.items():
                self.assertEqual(loaded[key], value, key)
            worker.validate_patch({key: value for key, value in loaded.items()
                                   if key in worker.FIELD_BY_KEY and worker.FIELD_BY_KEY[key]['available']})
            legacy.backend_command({**loaded, 'game_dir': str(Path(temp) / 'game')}, state=state)


class RecompLauncherMouseTests(unittest.TestCase):
    """Mouse settings live in runtime.ini, which RecompLauncher edits beside settings.json."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.state = Path(temporary.name)
        self.settings, self.ini = self.state / 'settings.json', self.state / 'runtime.ini'
        self.clock = time.time()
        self.start_with_recomplauncher('1')

    def start_with_recomplauncher(self, value):
        environment = patch.dict(os.environ, {'RECOMPLAUNCHER': value})
        environment.start()
        self.addCleanup(environment.stop)

    def stamp(self, path):
        """Each write is later than the one before, also on a coarse file clock."""
        self.clock += 5
        os.utime(path, (self.clock, self.clock))

    def play(self):
        values = f1.play(worker.Worker(self.state, worker.PROJECT_ROOT), self.state)
        self.stamp(self.ini)
        return values, f1.read_ini(self.state)

    def end_session(self, **menu_changes):
        """F1 saves, the game ends, and direct play reads the state once (main.go playDirect)."""
        if menu_changes:
            f1.runtime_session(self.state, **menu_changes)
            self.stamp(self.ini)
        before = self.settings.stat().st_mtime if self.settings.exists() else None
        worker.Worker(self.state, worker.PROJECT_ROOT).settings()
        if self.settings.exists() and self.settings.stat().st_mtime != before:
            self.stamp(self.settings)

    def set_json(self, **values):
        saved = json.loads(self.settings.read_text(encoding='utf-8')) if self.settings.exists() else {}
        self.settings.write_text(json.dumps({**saved, **values}, indent=2) + '\n', encoding='utf-8')
        self.stamp(self.settings)

    def set_ini(self, key, value):
        """profile.rs File::set and save: the key's own line, or a new last one."""
        lines = self.ini.read_text(encoding='utf-8').splitlines() if self.ini.exists() else []
        changed = [f'{key}={value}' if line.startswith(key + '=') else line for line in lines]
        if changed == lines and f'{key}={value}' not in lines:
            changed.append(f'{key}={value}')
        self.ini.write_text(''.join(line + '\n' for line in changed), encoding='utf-8')
        self.stamp(self.ini)

    def test_a_mouse_change_arrives_at_the_next_play(self):
        self.set_ini('mouse_sensitivity', 250)  # before the first Play: no runtime.ini yet
        self.assertEqual(self.play()[1]['mouse_sensitivity'], '250')
        self.end_session()
        for key, value in (('mouse_sensitivity', '400'), ('mouse_look', '0'), ('mouse_invert_y', '1'),
                           ('native_mouse', '1'), ('mouse_ads_sensitivity', '85'), ('aim_assist', '2')):
            self.set_ini(key, value)
            self.assertEqual(self.play()[1][key], value, key)
            self.end_session()

    def test_a_menu_change_is_not_lost(self):
        self.set_json(vsync=True, hdr_peak=1000)
        self.play()
        self.end_session(vsync=0, mouse_sensitivity=180)
        self.set_ini('mouse_invert_y', 1)
        values, ini = self.play()
        self.assertIs(values['vsync'], False)
        self.assertEqual((ini['vsync'], ini['mouse_sensitivity'], ini['mouse_invert_y']), ('0', '180', '1'))
        # The launcher was closed before it could adopt the menu's change: the next start does.
        f1.runtime_session(self.state, hdr_peak=800)
        self.stamp(self.ini)
        self.set_ini('mouse_sensitivity', 200)
        values, ini = self.play()
        self.assertEqual((values['hdr_peak'], ini['hdr_peak'], ini['mouse_sensitivity']), (800, '800', '200'))

    def test_a_mouse_change_never_undoes_another_setting(self):
        for after_menu in (False, True):
            with self.subTest(after_menu=after_menu):
                self.set_json(vsync=True, sharpness=0)
                self.play()
                self.end_session(**({'show_fps': 0} if after_menu else {}))
                self.set_json(vsync=False, sharpness=40)
                self.set_ini('mouse_sensitivity', 300)
                values, ini = self.play()
                self.assertIs(values['vsync'], False)
                self.assertEqual((ini['vsync'], ini['rcas_strength'], ini['mouse_sensitivity']), ('0', '40', '300'))
                self.end_session()

    def test_switching_between_launchers_preserves_newer_settings(self):
        # Official launcher -> F1 change -> RecompLauncher edits settings.json AND mouse lines.
        self.start_with_recomplauncher('')
        self.set_json(vsync=True, hdr_peak=1000)
        self.play()
        self.end_session(hdr_peak=1400)
        self.assertTrue((self.state / order1886.RECOMPLAUNCHER_SEEN).exists())
        self.start_with_recomplauncher('1')
        self.set_json(hdr_peak=600)
        self.set_ini('mouse_sensitivity', 220)
        values, ini = self.play()
        self.assertEqual((values['hdr_peak'], ini['hdr_peak'], ini['mouse_sensitivity']), (600, '600', '220'))
        self.end_session()
        # RecompLauncher -> official launcher edits settings.json while only mouse lines changed.
        self.start_with_recomplauncher('')
        self.set_json(vsync=False)
        self.set_ini('mouse_sensitivity', 300)
        values, ini = self.play()
        self.assertIs(values['vsync'], False)
        self.assertEqual((ini['vsync'], ini['mouse_sensitivity']), ('0', '300'))

    def test_duplicate_key_reorder_is_not_masked(self):
        self.set_json(vsync=True)
        self.play()
        self.ini.write_text('vsync=1\nvsync=0\nmouse_sensitivity=100\n', encoding='utf-8')
        self.stamp(self.ini)
        order1886.remember_menu_lines(self.state, order1886.menu_lines_digest(self.state))
        # Flipping order changes the effective last-line-wins value from 0 to 1.
        self.ini.write_text('vsync=0\nvsync=1\nmouse_sensitivity=100\n', encoding='utf-8')
        self.stamp(self.ini)
        self.assertFalse(order1886.only_mouse_lines_changed(self.state))
        self.assertEqual(order1886.menu_settings_import(self.state, {'vsync': False}), {'vsync': True})

    def test_corrupt_seen_digest_and_atomic_write_failures(self):
        self.set_json(vsync=True)
        self.play()
        seen = self.state / order1886.RECOMPLAUNCHER_SEEN
        valid_digest = seen.read_text(encoding='ascii').strip()
        seen.write_text('not-a-valid-sha256', encoding='ascii')
        self.assertIsNone(order1886.seen_menu_lines(self.state))
        self.end_session(vsync=0)
        self.assertIs(json.loads(self.settings.read_text(encoding='utf-8'))['vsync'], False)
        # Simulated interrupted rename preserves existing seen file and leaves no temp artifact.
        seen.write_text(valid_digest + '\n', encoding='ascii')
        new_digest = 'a' * 64
        with patch.object(order1886.os, 'replace', side_effect=OSError('disk full')):
            order1886.remember_menu_lines(self.state, new_digest)
        self.assertEqual(seen.read_text(encoding='ascii').strip(), valid_digest)
        self.assertEqual(list(self.state.glob('.runtime-seen-*')), [])
        # Same for save_settings.
        before = self.settings.read_text(encoding='utf-8')
        with patch.object(legacy.os, 'replace', side_effect=OSError('disk full')):
            with self.assertRaises(OSError):
                legacy.save_settings(self.settings, {'vsync': True})
        self.assertEqual(self.settings.read_text(encoding='utf-8'), before)
        self.assertEqual(list(self.state.glob('.settings-*')), [])

    def test_concurrent_worker_settings_reads_do_not_corrupt_state(self):
        import threading
        self.set_json(vsync=True, hdr_peak=1000)
        self.play()
        self.end_session(vsync=0, hdr_peak=1400)
        errors = []

        def run_reader():
            try:
                app = worker.Worker(self.state, worker.PROJECT_ROOT)
                for _ in range(5):
                    app.settings()
            except Exception as exc:  # pragma: no cover - surfaced in assertion below
                errors.append(exc)

        threads = [threading.Thread(target=run_reader) for _ in range(4)]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()
        self.assertEqual(errors, [])
        saved = json.loads(self.settings.read_text(encoding='utf-8'))
        self.assertEqual((saved['vsync'], saved['hdr_peak']), (False, 1400))
        self.assertIsNotNone(order1886.seen_menu_lines(self.state))

    def test_settings_read_falls_back_when_external_session_holds_lock(self):
        self.set_json(vsync=True, hdr_peak=1000)
        self.play()
        f1.runtime_session(self.state, vsync=0)
        self.stamp(self.ini)
        with order1886.session_lock(self.state):
            values = worker.Worker(self.state, worker.PROJECT_ROOT).settings()
        self.assertIs(values['vsync'], False)
        self.assertIs(json.loads(self.settings.read_text(encoding='utf-8'))['vsync'], True)

    def test_defaults_keep_forge_on_workers_off_and_document_1280_min(self):
        by_id = {setting['id']: setting for setting in MANIFEST['settings']}
        self.assertEqual(by_id['forge_renderer']['defaults'], {'forge_renderer': 'true'})
        self.assertEqual(by_id['native_frame_pacing']['defaults'], {'native_frame_pacing': 'false'})
        self.assertEqual(by_id['game_menu']['defaults'], {'game_menu': 'true'})
        self.assertNotIn('prep_workers', by_id)
        self.assertEqual(by_id['custom_render_width']['slider']['min'], 1280)
        self.assertIn('1280', by_id['upscale_preset']['help'])


class RecompLauncherLayoutTests(unittest.TestCase):
    def test_the_copy_check_accepts_every_edition_the_port_accepts(self):
        (game,) = MANIFEST['inputs']
        self.assertEqual(sorted(game['check']['ids']), sorted(order1886.editions.TITLE_IDS))

    def test_paths_are_the_packaged_state_folder(self):
        files = {config['id']: (config['format'], [entry['path'] for entry in config['file']])
                 for config in MANIFEST['config']}
        self.assertEqual(files, {'main': ('json', [STATE + '/settings.json']),
                                 'mouse': ('ini', [STATE + '/runtime.ini'])})
        # Backups match entries by position: add new ones at the end.
        self.assertEqual(MANIFEST['saves'], [STATE + '/savedata', STATE + '/trophies'])
        self.assertEqual(MANIFEST['folders']['saves'], [{'path': STATE + '/savedata'}])
        self.assertEqual(MANIFEST['folders']['logs'], [{'path': STATE + '/logs'}])
        # The worker writes launcher-*.log, with the reason of a refused start, beside settings.json.
        self.assertEqual(MANIFEST['folders']['launcher_logs'], [{'path': STATE}])
        # Nothing RecompLauncher writes on every start: settings.json changes only when the player
        # changes a setting, so the in-game menu's import (newest file wins) is never undercut.
        for config in MANIFEST['config']:
            self.assertFalse({'always', 'ensure', 'new', 'game_path'} & config.keys())


if __name__ == '__main__':
    unittest.main()
