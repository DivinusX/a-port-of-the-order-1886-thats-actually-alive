"""Every graphics and runtime-path setting the launcher offers must reach the runtime."""
from pathlib import Path
import tempfile
import unittest

import order1886
from launcher import order1886_common as launcher
from launcher.order1886_options import FIELDS

ROOT = Path(__file__).resolve().parents[1]
CHOSEN = {'output_resolution': '3840x2160', 'sharpness': 40, 'anisotropy': 16, 'frames_queued': 2,
          'overlay_frametime': False, 'overlay_gpu': True, 'overlay_cpu': True, 'overlay_memory': True,
          'async_shaders': True, 'background_warmup': True, 'parallel_warmup': True,
          'speculative_readbacks': True, 'native_frame_pacing': True, 'native_thread_sync': True,
          'compute_pipe': True, 'forge_renderer': True}


def launcher_values(**overrides):
    base = {'game_dir': 'game', 'display_mode': 'windowed', 'vsync': True, 'show_fps': True,
            'frame_rate': 30, 'aspect_ratio': 'original', 'mouse_look': True,
            'mouse_sensitivity': 100, 'mouse_invert_y': False, 'readbacks': 'relaxed',
            'performance_capture': False, 'fps_cap': 120}
    base.update(overrides)
    return base


def through_backend(values):
    """Launcher values -> backend command line -> parsed backend settings."""
    command = launcher.backend_command(values, 'verify')
    settings = vars(order1886.argument_parser().parse_args(command[2:]))
    settings.update({'keyboard_bindings': {}, 'controller_bindings': {}})
    return settings


def runtime_ini(settings):
    with tempfile.TemporaryDirectory() as temporary:
        order1886.write_runtime_config(Path(temporary), settings)
        text = (Path(temporary) / 'runtime.ini').read_text(encoding='utf-8')
    return dict(line.split('=', 1) for line in text.splitlines() if '=' in line and not line.startswith('#'))


class GraphicsWiringTests(unittest.TestCase):
    def test_every_step_one_field_is_selectable(self):
        fields = {item['key']: item for item in FIELDS}
        for key in CHOSEN:
            with self.subTest(key=key):
                self.assertTrue(fields[key]['available'], fields[key]['reason'])
                for choice in fields[key].get('choices', []):
                    self.assertTrue(choice['available'], choice['label'])

    def test_chosen_values_reach_runtime_ini(self):
        values = runtime_ini(through_backend(launcher_values(**CHOSEN)))
        self.assertEqual(values['output_res'], '3840x2160')
        self.assertEqual((values['rcas'], values['rcas_strength']), ('1', '40'))
        self.assertEqual(values['anisotropy'], '16')
        self.assertEqual(values['frames_queued'], '2')
        self.assertEqual(values['async_shaders'], '1')
        self.assertEqual((values['overlay_frametime'], values['overlay_gpu'], values['overlay_cpu'],
                          values['overlay_ram'], values['overlay_vram']), ('0', '1', '1', '1', '1'))

    def test_chosen_values_reach_the_runtime_environment(self):
        env = order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', ROOT / 'out' / 'state',
                                            through_backend(launcher_values(**CHOSEN)), {})
        for name in ('BACKGROUND_WARMUP', 'PARALLEL_WARMUP', 'DEFERRED_READBACK', 'NATIVE_FRAME_PACING', 'WAKE',
                     'COMPUTE_PIPE', 'FORGE_RENDERER'):
            self.assertEqual(env['ORDER1886_' + name], '1', name)

    def test_defaults_keep_the_baseline(self):
        values = runtime_ini(through_backend(launcher_values()))
        self.assertEqual(values['output_res'], 'automatic')
        self.assertEqual((values['rcas'], values['anisotropy'], values['frames_queued'],
                          values['async_shaders']), ('0', '0', '1', '1'))
        env = order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', ROOT / 'out' / 'state',
                                            through_backend(launcher_values()), {})
        for name in ('BACKGROUND_WARMUP', 'PARALLEL_WARMUP', 'DEFERRED_READBACK', 'NATIVE_FRAME_PACING', 'WAKE',
                     'COMPUTE_PIPE', 'PREP_WORKERS'):
            self.assertEqual(env['ORDER1886_' + name], '0', name)

    def test_forge_renderer_is_on_unless_the_player_turns_it_off(self):
        # Settings saved before the switch existed get the default; a saved "off" is the rollback.
        for saved, expected in (({}, '1'), ({'forge_renderer': False}, '0')):
            with self.subTest(saved=saved), tempfile.TemporaryDirectory() as state:
                launcher.save_settings(Path(state) / 'settings.json', saved)
                settings = through_backend(launcher_values(**launcher.load_launch_settings(Path(state))))
                env = order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', ROOT / 'out' / 'state', settings, {})
                self.assertEqual(env['ORDER1886_FORGE_RENDERER'], expected)

    def test_native_features_are_independent_and_saved(self):
        # Each switch reaches its own variable only; an inherited variable never turns one on.
        inherited = {'ORDER1886_NATIVE_FRAME_PACING': '1', 'ORDER1886_WAKE': '1', 'ORDER1886_COMPUTE_PIPE': '1'}
        for pacing, sync, pipe in ((0, 0, 0), (1, 0, 0), (0, 1, 0), (0, 0, 1), (1, 1, 1)):
            with self.subTest(pacing=pacing, sync=sync, pipe=pipe):
                chosen = {'native_frame_pacing': bool(pacing), 'native_thread_sync': bool(sync),
                          'compute_pipe': bool(pipe)}
                with tempfile.TemporaryDirectory() as state:
                    launcher.save_settings(Path(state) / 'settings.json', chosen)
                    loaded = launcher.load_launch_settings(Path(state))
                self.assertEqual({key: loaded[key] for key in chosen}, chosen)
                env = order1886.runtime_environment(ROOT / 'out' / 'runtime.exe', ROOT / 'out' / 'state',
                                                    through_backend(launcher_values(**chosen)), inherited)
                self.assertEqual((env['ORDER1886_NATIVE_FRAME_PACING'], env['ORDER1886_WAKE'],
                                  env['ORDER1886_COMPUTE_PIPE']), (str(pacing), str(sync), str(pipe)))

    def test_hdr_settings_reach_runtime_ini(self):
        # HDR10 output (#66): off by default, and every launcher value reaches the runtime.
        defaults = runtime_ini(through_backend(launcher_values()))
        self.assertEqual((defaults['hdr'], defaults['hdr_paper_white'], defaults['hdr_peak'],
                          defaults['hdr_knee']), ('0', '200', '1000', '80'))
        chosen = runtime_ini(through_backend(launcher_values(hdr=True, hdr_paper_white=250,
                                                             hdr_peak=800, hdr_knee=85)))
        self.assertEqual((chosen['hdr'], chosen['hdr_paper_white'], chosen['hdr_peak'],
                          chosen['hdr_knee']), ('1', '250', '800', '85'))
        fields = {item['key']: item for item in FIELDS}
        for key, (low, high) in order1886.HDR_RANGES.items():
            with self.subTest(key=key):
                self.assertEqual((fields[key]['minimum'], fields[key]['maximum']), (low, high))
                self.assertEqual(fields[key]['default'], order1886.GRAPHICS_DEFAULTS[key])

    def test_invalid_values_are_refused(self):
        for key, bad in (('output_resolution', '800x600'), ('sharpness', 101), ('anisotropy', 3),
                         ('frames_queued', 4), ('async_shaders', 'yes'), ('hdr', 'yes'),
                         ('hdr_paper_white', 79), ('hdr_peak', 4001), ('hdr_knee', 96)):
            with self.subTest(key=key), self.assertRaises(ValueError):
                order1886.graphics_settings({key: bad})


if __name__ == '__main__':
    unittest.main()
