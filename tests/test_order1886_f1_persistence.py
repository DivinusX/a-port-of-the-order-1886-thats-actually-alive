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


if __name__ == '__main__':
    unittest.main()
