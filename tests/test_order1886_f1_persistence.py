"""Pkg-1B: the F1 menu's settings survive launcher restarts (runtime.ini round trip, G3-F16).

A restart is modelled as the real sequence: the runtime's Ps4Settings::Save writes runtime.ini
when F1 closes, the launcher worker reads its settings (menu_settings_import adopts the menu's
choices into settings.json), and Play regenerates runtime.ini with write_runtime_config.
"""
from pathlib import Path
import json
import os
import tempfile
import unittest

import order1886
from launcher import order1886_worker as worker

ROOT = Path(__file__).resolve().parents[1]

# The keys Ps4Settings::Save (gpu/shim/ps4_settings.cpp) writes, with the runtime defaults
# (gpu/shim/ps4_settings.h) used when the file it loaded did not carry them.
RUNTIME_SAVE_DEFAULTS = {
    'display_mode': 'windowed', 'vsync': '1', 'fps_limit': '30', 'frames_queued': '1',
    'presentation_filter': 'linear', 'vibration': '100', 'anisotropy': '0', 'show_fps': '0',
    'overlay_scale': '100', 'overlay_corner': '1', 'overlay_opacity': '50', 'overlay_layout': '1',
    'mouse_look': '1', 'mouse_sensitivity': '100', 'mouse_invert_y': '0',
    'native_mouse': '0', 'mouse_ads_sensitivity': '60',  # NM-5B (F1 > Controls)
    'aim_assist': '1',  # NM-5AB-R4A (F1 > Controls): Auto
    'sun_sync': '1', 'htile_expand': '1',
    'hdr': '0', 'hdr_paper_white': '200', 'hdr_peak': '1000', 'hdr_knee': '80',
    'output_res': 'automatic', 'menu_settings': '2',
}
SAVE_KEYS = tuple(RUNTIME_SAVE_DEFAULTS) + ('menu_frame_rate',)


def read_ini(state):
    pairs = {}
    path = Path(state) / 'runtime.ini'
    if path.exists():
        for line in path.read_text(encoding='utf-8').splitlines():
            if line and not line.startswith('#') and '=' in line:
                key, _, value = line.partition('=')
                pairs[key] = value
    return pairs


def bump(path, seconds):
    stamp = path.stat().st_mtime + seconds
    os.utime(path, (stamp, stamp))


def runtime_session(state, **menu_changes):
    """The runtime loads runtime.ini, F1 changes some values, and Save rewrites the file."""
    loaded = {**RUNTIME_SAVE_DEFAULTS, **read_ini(state)}
    loaded.update({key: str(value) for key, value in menu_changes.items()})
    body = '# The Order: 1886 runtime settings\n' + ''.join(
        f'{key}={loaded[key]}\n' for key in SAVE_KEYS if key in loaded)
    path = Path(state) / 'runtime.ini'
    path.write_text(body, encoding='utf-8')
    if (Path(state) / 'settings.json').exists():
        # The runtime writes after the launcher last saved; keep the order explicit on fast disks.
        bump(path, 5)


def play(app, state):
    """Launcher Play: read (and import) the settings, then regenerate runtime.ini from them."""
    values = app.settings()
    order1886.write_runtime_config(state, values)
    return values


class LauncherRoundTripBaselineTests(unittest.TestCase):
    """Behaviour the correction must keep (passes on v0.2.74)."""

    def test_mapped_menu_settings_survive_consecutive_restarts(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            app = worker.Worker(state, ROOT)
            app.dispatch('settings.set', {'values': {'display_mode': 'windowed'}})
            play(app, state)
            runtime_session(state, display_mode='borderless', vsync='0', show_fps='1', hdr='1',
                            hdr_peak='1400', output_res='1920x1080', menu_frame_rate='60')
            for _ in range(3):
                values = play(app, state)
                ini = read_ini(state)
                self.assertEqual(values['display_mode'], 'borderless')
                self.assertEqual(ini['display_mode'], 'borderless')
                self.assertEqual(ini['vsync'], '0')
                self.assertEqual(ini['show_fps'], '1')
                self.assertEqual(ini['hdr'], '1')
                self.assertEqual(ini['hdr_peak'], '1400')
                self.assertEqual(ini['output_res'], '1920x1080')
                self.assertEqual(values['frame_rate'], 60)
                runtime_session(state)  # a session that changes nothing still saves

    def test_launcher_owned_settings_are_not_replaced_by_the_runtime_echo(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            (state / 'settings.json').write_text(json.dumps(
                {'sharpness': 50, 'anisotropy': 8, 'frames_queued': 2, 'sun_sync': 2}),
                encoding='utf-8')
            app = worker.Worker(state, ROOT)
            play(app, state)
            # The runtime echoes its own idea of these keys; the launcher keeps owning them.
            runtime_session(state, anisotropy='0', frames_queued='1', sun_sync='1')
            play(app, state)
            ini = read_ini(state)
            self.assertEqual((ini['rcas_strength'], ini['anisotropy'], ini['frames_queued'],
                              ini['sun_sync']), ('50', '8', '2', '2'))

    def test_a_legacy_runtime_ini_without_menu_settings_still_imports(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            (state / 'settings.json').write_text('{}', encoding='utf-8')
            (state / 'runtime.ini').write_text('display_mode=fullscreen\nfps_limit=60\n',
                                               encoding='utf-8')
            bump(state / 'runtime.ini', 5)
            changed = order1886.menu_settings_import(state, {'frame_rate': 30})
            self.assertEqual(changed, {'display_mode': 'fullscreen', 'frame_rate': 60})

    def test_malformed_menu_values_keep_the_launcher_values(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            (state / 'settings.json').write_text('{}', encoding='utf-8')
            (state / 'runtime.ini').write_text(
                'display_mode=bogus\nshow_fps=abc\nhdr_peak=99999\nvsync=\n\x00\xff=1\n',
                encoding='utf-8')
            bump(state / 'runtime.ini', 5)
            self.assertEqual(order1886.menu_settings_import(
                state, {'display_mode': 'windowed', 'show_fps': False, 'hdr_peak': 1000,
                        'vsync': True}), {})

    def test_a_fresh_state_gets_the_launcher_defaults(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            play(worker.Worker(state, ROOT), state)
            ini = read_ini(state)
            # The launcher's own defaults (order1886_common.load_launch_settings).
            self.assertEqual((ini['display_mode'], ini['vsync'], ini['show_fps'], ini['hdr']),
                             ('borderless', '1', '1', '0'))


RUNTIME_OWNED = {'overlay_scale': '150', 'overlay_corner': '3', 'overlay_opacity': '80',
                 'overlay_layout': '0', 'vibration': '40',
                 # NM-5A/5B, F1 > Controls: the mouse mode and the ADS multiplier.
                 'native_mouse': '1', 'mouse_ads_sensitivity': '85',
                 # NM-5AB-R4A: Aim Assist Off (Auto is the default).
                 'aim_assist': '0'}


class RuntimeOwnedSettingsTests(unittest.TestCase):
    """Pkg-1B correction A: the runtime-owned keys (G3-F16, NM-5B) survive Play."""

    def test_every_runtime_owned_key_survives_consecutive_restarts(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            app = worker.Worker(state, ROOT)
            play(app, state)
            runtime_session(state, **RUNTIME_OWNED)
            for _ in range(3):
                play(app, state)
                ini = read_ini(state)
                self.assertEqual({key: ini.get(key) for key in RUNTIME_OWNED}, RUNTIME_OWNED)
                runtime_session(state)
            saved = state / 'settings.json'
            launcher = json.loads(saved.read_text(encoding='utf-8')) if saved.exists() else {}
            self.assertFalse(set(RUNTIME_OWNED) & set(launcher),
                             'runtime-owned keys must not become launcher settings')

    def test_values_are_normalised_exactly_as_the_runtime_reads_them(self):
        cases = {'overlay_scale': [('10', 50), ('999', 300), ('75', 75)],
                 'overlay_corner': [('0', 0), ('3', 3), ('4', None), ('-1', None)],
                 'overlay_opacity': [('-5', 0), ('101', 100), ('0', 0)],
                 'overlay_layout': [('1', 1), ('0', 0), ('7', 0)],
                 'vibration': [('0', 0), ('150', 100), ('-3', 0)],
                 'native_mouse': [('0', 0), ('1', 1), ('2', None), ('-1', None)],
                 'mouse_ads_sensitivity': [('60', 60), ('5', 10), ('900', 200), ('100', 100)],
                 'aim_assist': [('0', 0), ('1', 1), ('2', 2), ('3', None), ('-1', None)]}
        for key, pairs in cases.items():
            for text, expected in pairs:
                with self.subTest(key=key, text=text), tempfile.TemporaryDirectory() as temporary:
                    (Path(temporary) / 'runtime.ini').write_text(f'{key}={text}\n', encoding='utf-8')
                    self.assertEqual(order1886.runtime_owned_settings(temporary).get(key), expected)

    def test_malformed_absent_or_unreadable_values_fall_back_to_the_runtime_defaults(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            self.assertEqual(order1886.runtime_owned_settings(state), {})  # no file
            (state / 'runtime.ini').write_text(
                'overlay_scale=abc\noverlay_corner=\noverlay_opacity=1.5\nvibration\n'
                '=40\n\x00\xff\noverlay_layout = 1 \n', encoding='utf-8')
            self.assertEqual(order1886.runtime_owned_settings(state), {'overlay_layout': 1})
            (state / 'runtime.ini').write_bytes(b'\xff\xfe\x00\noverlay_scale=120\n\x80\x81')
            self.assertEqual(order1886.runtime_owned_settings(state), {'overlay_scale': 120})
            (state / 'runtime.ini').unlink()
            (state / 'runtime.ini').mkdir()  # unreadable as a file
            self.assertEqual(order1886.runtime_owned_settings(state), {})

    def test_the_last_line_wins_as_in_the_runtime(self):
        with tempfile.TemporaryDirectory() as temporary:
            (Path(temporary) / 'runtime.ini').write_text(
                'vibration=20\nvibration=60\noverlay_corner=2\noverlay_corner=9\n'
                'overlay_scale=120\noverlay_scale=x\n', encoding='utf-8')
            self.assertEqual(order1886.runtime_owned_settings(temporary), {'vibration': 60})

    def test_a_fresh_state_writes_none_of_them(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            play(worker.Worker(state, ROOT), state)
            self.assertFalse(set(RUNTIME_OWNED) & set(read_ini(state)))

    def test_a_legacy_runtime_ini_keeps_its_values_and_launcher_lines_are_unchanged(self):
        with tempfile.TemporaryDirectory() as temporary, tempfile.TemporaryDirectory() as plain:
            state = Path(temporary)
            (state / 'runtime.ini').write_text(
                'display_mode=fullscreen\nvsync=0\nfps_limit=60\noverlay_corner=2\nvibration=0\n',
                encoding='utf-8')
            settings = {'display_mode': 'windowed', 'sharpness': 25}
            order1886.write_runtime_config(state, settings)
            order1886.write_runtime_config(plain, settings)
            carried = (state / 'runtime.ini').read_text(encoding='utf-8').splitlines()
            fresh = (Path(plain) / 'runtime.ini').read_text(encoding='utf-8').splitlines()
            self.assertEqual(carried[:len(fresh)], fresh)  # launcher keys and order unchanged
            self.assertEqual(carried[len(fresh):], ['overlay_corner=2', 'vibration=0'])

    def test_the_runtime_still_reads_and_saves_the_carried_keys(self):
        source = (ROOT / 'gpu' / 'shim' / 'ps4_settings.cpp').read_text(encoding='utf-8')
        for key in RUNTIME_OWNED:
            self.assertIn(f'key == "{key}"', source)
            self.assertIn(f'{key}=%d', source)
        self.assertIn('v.overlay_scale = std::clamp(i, 50, 300)', source)
        self.assertIn('v.overlay_corner = i >= 0 && i <= 3 ? i : 1', source)
        self.assertIn('v.overlay_opacity = std::clamp(i, 0, 100)', source)
        self.assertIn('v.overlay_layout = i == 1 ? 1 : 0', source)
        self.assertIn('std::clamp(i, 0, 100)', source)
        rules = (ROOT / 'gpu' / 'shim' / 'ps4_mouse_settings.h').read_text(encoding='utf-8')
        self.assertIn('kAdsMin = 10, kAdsMax = 200, kAdsDefault = 60', rules)
        self.assertIn('v == 0 || v == 1', rules)


class MissingLauncherSettingsTests(unittest.TestCase):
    """Pkg-1B correction B: a default install without settings.json keeps its F1 changes."""

    def test_menu_changes_survive_when_the_launcher_never_saved(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            app = worker.Worker(state, ROOT)
            play(app, state)
            self.assertFalse((state / 'settings.json').exists())
            runtime_session(state, display_mode='windowed', vsync='0', show_fps='0',
                            hdr_knee='60', menu_frame_rate='60')
            for _ in range(3):
                values = play(app, state)
                ini = read_ini(state)
                self.assertEqual((ini['display_mode'], ini['vsync'], ini['show_fps'],
                                  ini['hdr_knee']), ('windowed', '0', '0', '60'))
                self.assertEqual(values['frame_rate'], 60)
            self.assertTrue((state / 'settings.json').exists())

    def test_a_launcher_change_after_the_session_still_wins(self):
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            app = worker.Worker(state, ROOT)
            runtime_session(state, display_mode='fullscreen')
            app.dispatch('settings.set', {'values': {'display_mode': 'windowed'}})
            bump(state / 'settings.json', 10)
            play(app, state)
            self.assertEqual(read_ini(state)['display_mode'], 'windowed')

    def test_without_runtime_ini_nothing_is_imported(self):
        with tempfile.TemporaryDirectory() as temporary:
            self.assertEqual(order1886.menu_settings_import(temporary, {}), {})


if __name__ == '__main__':
    unittest.main()
