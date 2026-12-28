"""Super resolution modes (docs/tsr/): one launcher choice sets the render and output widths."""
from pathlib import Path
import tempfile
import unittest
from unittest import mock

import order1886
from launcher import order1886_common as common


def plan(**settings):
    return order1886.super_resolution({'presentation_filter': 'dlss', 'output_resolution': '3840x2160', **settings})


def ini(settings):
    with tempfile.TemporaryDirectory() as folder:
        order1886.write_runtime_config(folder, settings)
        lines = (Path(folder) / 'runtime.ini').read_text().splitlines()
    return dict(line.split('=', 1) for line in lines if '=' in line)


class SuperResolutionTests(unittest.TestCase):
    def setUp(self):
        for name, value in (('sys.platform', 'win32'), ('display_adapters', lambda: ['NVIDIA GeForce RTX 5050'])):
            patch = mock.patch.object(order1886.sys, 'platform', value) if name == 'sys.platform' \
                else mock.patch.object(order1886, name, value)
            patch.start()
            self.addCleanup(patch.stop)

    def test_a_gpu_without_the_provider_keeps_the_native_render(self):
        for names, works in ((['NVIDIA GeForce RTX 5050', 'AMD Radeon 780M'], ('dlss', 'fsr3')),
                             (['NVIDIA GeForce GTX 1660'], ('fsr3',)), (['AMD Radeon RX 9070 XT', 'Parsec Virtual Display Adapter'], ())):
            with mock.patch.object(order1886, 'display_adapters', lambda: names):
                for provider in ('dlss', 'fsr3'):
                    with self.subTest(names=names, provider=provider):
                        got = plan(presentation_filter=provider, upscale_preset='performance')
                        self.assertEqual(got, (1920, 3840 if provider in works else 0))

    def test_off_by_default_and_without_a_qualified_provider(self):
        self.assertEqual(order1886.super_resolution({}), (1920, 0))
        self.assertNotIn('tsr', ini({'presentation_filter': 'dlss'}))
        for other in ('linear', 'fsr1', 'fsr4'):
            self.assertEqual(plan(presentation_filter=other, upscale_preset='quality'), (1920, 0))

    def test_modes_at_every_output(self):
        for output, widths in (('3840x2160', (2560, 2256, 1920, 1280)), ('2560x1440', (1712, 1504, 1280, 1280)),
                               ('1920x1080', (1280,) * 4)):
            for preset, width in zip(('quality', 'balanced', 'performance', 'ultra_performance'), widths):
                with self.subTest(output=output, preset=preset):
                    got = plan(output_resolution=output, upscale_preset=preset, render_width=3840)
                    self.assertEqual(got, (width, int(output.split('x')[0])))
                    order1886.resolution.recipe(got[0], '16:9')  # a size the game can be prepared for

    def test_native_aa_keeps_the_render_width(self):
        self.assertEqual(plan(upscale_preset='native_aa', render_width=2560), (2560, 2560))

    def test_automatic_output_follows_the_display(self):
        for display, want in ((2560, (1280, 2560)), (5120, (1920, 3840)), (None, (1280, 1920))):
            with mock.patch.object(order1886, 'display_width', return_value=display):
                self.assertEqual(plan(output_resolution='automatic', upscale_preset='performance'), want)

    def test_the_runtime_and_the_launch_checks_get_the_same_sizes(self):
        settings = {'presentation_filter': 'fsr3', 'output_resolution': '3840x2160', 'upscale_preset': 'quality'}
        values = ini(settings)
        self.assertEqual((values['tsr'], values['upscaler'], values['render_resolution']), ('3840', 'fsr3', '2560x1067'))
        self.assertEqual((values['upscale_preset'], values['render_width'], values['sr_output']),
                         ('quality', '1920', str(order1886.super_resolution({**settings, 'output_resolution': 'automatic'})[1])))

    def test_the_game_is_prepared_for_every_size_the_menu_switches_to(self):
        for settings, want in (({}, 1920), ({'upscale_preset': 'performance'}, 2560),
                               ({'upscale_preset': 'performance', 'render_width': 3840}, 3840),
                               ({'upscale_preset': 'quality', 'presentation_filter': 'fsr1'}, 1920),
                               ({'upscale_preset': 'quality', 'render_width': 0, 'custom_render_width': 3200}, 3200)):
            with self.subTest(settings=settings):
                values = {'presentation_filter': 'dlss', 'output_resolution': '3840x2160', **settings}
                self.assertEqual(common.prepared_width(values), want)

    def test_the_menu_mode_comes_back_to_the_launcher(self):
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / 'runtime.ini').write_text('upscaler=dlss\npresentation_filter=fsr1\nupscale_preset=balanced\nmenu_settings=2\n')
            self.assertEqual(order1886.menu_settings_import(folder, {'presentation_filter': 'fsr1', 'upscale_preset': 'native'}),
                             {'presentation_filter': 'dlss', 'upscale_preset': 'balanced'})

    def test_an_unknown_mode_is_refused(self):
        with self.assertRaises(ValueError):
            ini({'upscale_preset': 'magic'})


if __name__ == '__main__':
    unittest.main()
