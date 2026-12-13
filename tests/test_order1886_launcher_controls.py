# SPDX-License-Identifier: GPL-2.0-or-later
"""The shipping launcher worker and its real runtime.ini launch boundary, without gameplay."""
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import order1886
from launcher import order1886_common as launcher, order1886_worker as worker
from scripts import order1886_mouse_controls as controls

ROOT = Path(__file__).resolve().parents[1]


class LauncherControls(unittest.TestCase):
    def setUp(self):
        self.state = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.app = worker.Worker(self.state, ROOT)
        self.ini = self.state / 'runtime.ini'
        self.saved = self.state / 'settings.json'
        self.enterContext(patch.dict(os.environ, {'ORDER1886_NATIVE_MOUSE': '',
                                                  'ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY': ''}))

    def set(self, **values):
        return self.app.dispatch('settings.set', {'values': values})

    def boot_config(self, snapshot, extra=()):
        argv = launcher.backend_command({**snapshot, 'game_dir': str(ROOT / 'game')}, state=self.state)[2:]
        order1886.write_runtime_config(self.state, vars(order1886.argument_parser().parse_args([*argv, *extra])))

    def test_fresh_controls_and_preview(self):
        view = self.app.snapshot()
        self.assertEqual(tuple(view['settings'][key] for key in controls.SCHEMA), (True, 0, 100, 60, False, 1))
        self.assertEqual(view['controls']['requested'], 'Legacy')
        self.assertFalse(self.ini.exists(), 'Opening the Controls view must not change saved settings')
        view = self.set(native_mouse=1, mouse_sensitivity=165, mouse_ads_sensitivity=85, mouse_invert_y=True)
        self.assertEqual((view['controls']['requested'], view['controls']['effective_ads_percent']), ('Native', 140))
        self.assertFalse(self.saved.exists(), 'Control-only edits must not create a competing JSON preference')
        self.boot_config(view['settings'])
        self.assertEqual(controls.read(self.state), dict(zip(controls.SCHEMA, (True, 1, 165, 85, True, 1))))
        self.set(native_mouse=0)
        self.assertEqual(controls.read(self.state)['native_mouse'], 0)

    def test_valid_boundaries_and_all_aim_assist_modes(self):
        for sensitivity, ads, mode in ((10, 10, 0), (500, 200, 2), (135, 90, 1)):
            s = self.set(mouse_sensitivity=sensitivity, mouse_ads_sensitivity=ads, aim_assist=mode)['settings']
            self.boot_config(s)
            current = controls.read(self.state)
            self.assertEqual((current['mouse_sensitivity'], current['mouse_ads_sensitivity'], current['aim_assist']),
                             (sensitivity, ads, mode))
        before = self.ini.read_bytes()
        for values in ({'native_mouse': True}, {'native_mouse': 2}, {'mouse_sensitivity': 501},
                       {'mouse_ads_sensitivity': 9}, {'mouse_invert_y': 'false'}, {'aim_assist': 3}):
            with self.subTest(values=values), self.assertRaises(ValueError):
                self.set(**values)
        self.assertEqual(self.ini.read_bytes(), before)

    def test_old_json_seeds_only_absent_ini_keys_and_migrates_on_save(self):
        self.ini.write_text('mouse_invert_y=1\nfuture_mode=legacy=compat\n', encoding='utf-8')
        self.saved.write_text('{"mouse_sensitivity":140,"mouse_invert_y":false,"future":7}', encoding='utf-8')
        snapshot = self.set(vsync=False)
        self.assertEqual(snapshot['settings']['mouse_sensitivity'], 140)
        self.assertTrue(snapshot['settings']['mouse_invert_y'])
        self.assertIn('future_mode=legacy=compat', self.ini.read_text())
        remaining = json.loads(self.saved.read_text())
        self.assertEqual(remaining['future'], 7)
        self.assertNotIn('mouse_sensitivity', remaining)
        self.assertNotIn('mouse_invert_y', remaining)

    def test_invalid_ini_values_use_runtime_defaults_clamps_and_last_valid_mode(self):
        self.ini.write_bytes(b'native_mouse= 1\r\nnative_mouse=bad\r\nmouse_sensitivity=8\n'
                             b'mouse_ads_sensitivity=999\nmouse_invert_y=no\naim_assist=2\naim_assist=-1\n'
                             b'mouse_look=9223372036854775808\n')
        self.assertEqual(tuple(self.app.settings()[k] for k in controls.SCHEMA), (True, 1, 10, 200, False, 1))
        self.ini.write_bytes(b'mouse_sensitivity=1_40\nmouse_ads_sensitivity=nan\n')
        self.assertEqual((controls.read(self.state)['mouse_sensitivity'], controls.read(self.state)['mouse_ads_sensitivity']), (100, 60))

    def test_restore_matches_f1_and_never_changes_graphics_buttons_or_unknown_lines(self):
        self.ini.write_bytes(b'# notes\nfuture=\xff\nvsync=0\nmouse_look=0\nnative_mouse=1\n')
        self.saved.write_text('{"button_prompts":"xbox","vsync":true,"future":5}', encoding='utf-8')
        graphics = self.state / 'graphics.ini'
        graphics.write_text('cheats=unlimited-health\n', encoding='utf-8')
        self.set(mouse_sensitivity=300, mouse_ads_sensitivity=130, aim_assist=2, mouse_invert_y=True)
        view = self.app.dispatch('controls.reset', {})['settings']
        self.assertEqual(tuple(view[key] for key in controls.SCHEMA), (False, 1, 100, 60, False, 1))
        self.assertEqual(view['button_prompts'], 'xbox')
        self.assertIn(b'# notes\nfuture=\xff\nvsync=0\n', self.ini.read_bytes())
        self.assertEqual(graphics.read_text(), 'cheats=unlimited-health\n')
        self.app.dispatch('settings.reset', {'page': 'controls'})
        self.assertEqual(controls.read(self.state)['native_mouse'], 1)

    def test_stale_launcher_can_neither_overwrite_runtime_values_nor_import_stale_graphics(self):
        self.ini.write_bytes(b'vsync=0\nnative_mouse=0\nmouse_ads_sensitivity=60\n')
        os.utime(self.ini, (1, 1))
        self.saved.write_text('{"vsync":true,"mouse_invert_y":false}', encoding='utf-8')
        stale = self.app.snapshot()['settings']
        self.assertTrue(self.set(mouse_sensitivity=155)['settings']['vsync'])
        self.assertEqual(self.ini.stat().st_mtime_ns, 10**9)
        # A different writer (F1) updates the shared file while the launcher holds an old snapshot.
        controls.update_ini(self.state, {'native_mouse': 1, 'mouse_ads_sensitivity': 95,
                                        'mouse_sensitivity': 175, 'mouse_invert_y': True, 'aim_assist': 2, 'vsync': 1})
        self.boot_config(stale)
        view = worker.Worker(self.state, ROOT).snapshot()['settings']
        self.assertEqual(tuple(view[key] for key in controls.SCHEMA), (True, 1, 175, 95, True, 2))
        with order1886.session_lock(self.state), self.assertRaisesRegex(RuntimeError, 'already running'):
            self.set(mouse_sensitivity=10)
        self.assertEqual(controls.read(self.state)['mouse_sensitivity'], 175)

    def test_launch_overrides_are_one_session_only_and_actual_mode_is_not_guessed(self):
        s = self.set(native_mouse=1, mouse_ads_sensitivity=85, mouse_sensitivity=200)['settings']
        source = {'ORDER1886_NATIVE_MOUSE': '0', 'ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY': '0.8'}
        env = order1886.runtime_process_environment(self.state / 'runtime', source)
        view = controls.launch_view(s, env)
        self.assertEqual((view['requested'], view['effective_ads_percent']), ('Legacy', 160))
        self.assertTrue(view['mode_override'] and view['ads_override'])
        self.assertEqual(controls.read(self.state)['mouse_ads_sensitivity'], 85)
        self.assertEqual(controls.launch_view(s, {'ORDER1886_NATIVE_MOUSE': 'trace'})['measurement'], True)
        self.assertFalse(controls.launch_view(s, {'ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY': '20 '})['ads_override'])
        self.assertEqual(controls.observed_startup('Native', '')['effective'], None)
        self.assertEqual(controls.observed_startup('Native', 'Native mouse: not installed (hash mismatch)')['effective'], 'Legacy')
        self.assertEqual(controls.observed_startup('Native', 'Native mouse: EXPERIMENTAL camera adapter installed for CUSA00785')['effective'], 'Native')
        self.boot_config(s, ['--mouse-sensitivity', '250'])
        self.assertEqual(controls.read(self.state)['mouse_sensitivity'], 250, 'Existing direct CLI flags still work')
