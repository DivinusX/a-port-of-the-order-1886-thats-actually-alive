"""WP-02B: aspect-ratio (framing) switching.

- The prepared-image cache is keyed by the aspect: original -> 16:9 -> original must each
  re-prepare, and a matching repeat must reuse the verified cache. The fingerprint binds
  ``aspect_ratio`` and ``display_recipe_sha256`` (order1886.prepare_game); the cache gate
  additionally demands ``display_profile.applied`` for 16:9 receipts.
- The worker snapshot reports requested vs effective framing and marks restart-required when
  they differ: the Vert+ patch is baked into the prepared image, so a change applies at the
  next launch, never live, never simulated.
- The ``aspect_ratio`` setting round-trips through the worker into settings.json.

The image pipeline is stubbed at module boundaries (fixture eboot); the real fingerprint,
cache gate, settings validation and snapshot logic run under test.
"""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import order1886
from launcher import order1886_common as launcher
from launcher import order1886_worker as worker

ROOT = Path(__file__).resolve().parents[1]


class worker_temp_state:
    def __enter__(self):
        import tempfile
        self._folder = tempfile.TemporaryDirectory()
        return Path(self._folder.name)

    def __exit__(self, *exc):
        self._folder.cleanup()


class AspectCacheTests(unittest.TestCase):
    """prepare_game cache behaviour across framing switches (stubbed image pipeline)."""

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        base = Path(self.temporary.name)
        self.game = base / 'game'
        self.out = base / 'state' / 'prepared'
        self.game.mkdir()
        for name in order1886.REQUIRED_FILES:
            target = self.game / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(b'fixture-' + name.encode())
        (self.game / '_data').mkdir(exist_ok=True)
        self.metadata = {'TITLE_ID': 'CUSA00076', 'TITLE': 'The Order: 1886',
                         'CATEGORY': 'gd', 'APP_VER': '01.00'}
        self.prepares = []

        def fake_prepare(game, out):
            self.prepares.append(out)
            Path(out).mkdir(parents=True, exist_ok=True)
            (Path(out) / 'boot.bin').write_bytes(b'boot-image')
            (Path(out) / 'boot-linked.bin').write_bytes(b'linked-image')

        timing, display, effects, resolution = (order1886.timing, order1886.display,
                                                order1886.post_effects, order1886.resolution)
        catalogue = order1886.patch_catalogue
        patches = [
            patch.object(order1886.prepare, 'prepare', fake_prepare),
            patch.object(order1886.link_modules, 'link', lambda *a, **k: None),
            patch.object(timing, 'validate_source',
                         lambda eboot, rate, md: {**timing.recipe(rate),
                                                  'recipe_sha256': timing.recipe_sha256(rate),
                                                  'applied': False, 'source_verified': True}),
            patch.object(timing, 'apply_prepared',
                         lambda path, profile: {**profile, 'applied': True}),
            patch.object(display, 'validate_source',
                         lambda eboot, aspect, md: {**display.recipe(aspect),
                                                    'recipe_sha256': display.recipe_sha256(aspect),
                                                    'applied': False, 'source_verified': True}),
            patch.object(display, 'apply_prepared',
                         lambda path, profile: {**profile, 'applied': True,
                                                'fov_fix': {'version': 1, 'applied': True,
                                                            'changed_sites': 10}}),
            patch.object(effects, 'validate_source',
                         lambda eboot, disabled, md: {'disabled': list(disabled),
                                                      'recipe_sha256': effects.recipe_sha256(disabled),
                                                      'applied': False}),
            patch.object(effects, 'apply_prepared',
                         lambda path, profile: {**profile, 'applied': True}),
            patch.object(resolution, 'validate_source',
                         lambda eboot, width, aspect, md: {'recipe_sha256': resolution.recipe_sha256(width, aspect),
                                                           'render_width': width, 'applied': False}),
            patch.object(resolution, 'apply_prepared',
                         lambda path, profile: {**profile, 'applied': True}),
            patch.object(catalogue, 'apply_to_prepared', lambda path, selected, md: []),
            patch.object(catalogue, 'apply_language', lambda path, profile, md: profile),
            patch.object(catalogue, 'apply_qte_mash', lambda path, md: {'applied': False}),
            patch.object(order1886, 'inspect_game', return_value=self.metadata),
        ]
        for p in patches:
            p.start()
        self.addCleanup(patch.stopall)

    def prepare(self, aspect):
        return order1886.prepare_game(self.game, self.out, aspect_ratio=aspect)

    def test_switch_invalidates_and_back_returns_to_a_fresh_prepare(self):
        first = self.prepare('original')
        self.assertEqual(len(self.prepares), 1)
        self.assertEqual(first['inputs']['aspect_ratio'], 'original')
        self.assertEqual(first['display_profile']['aspect_ratio'], 'original')

        reused = self.prepare('original')
        self.assertEqual(len(self.prepares), 1)          # cache hit: no second prepare
        self.assertEqual(reused, first)

        vert = self.prepare('16:9')
        self.assertEqual(len(self.prepares), 2)          # switch: cache invalidated
        self.assertEqual(vert['inputs']['aspect_ratio'], '16:9')
        self.assertNotEqual(vert['inputs']['display_recipe_sha256'],
                            first['inputs']['display_recipe_sha256'])
        self.assertTrue(vert['display_profile']['applied'])

        back = self.prepare('original')
        self.assertEqual(len(self.prepares), 3)          # back-switch re-prepares too
        self.assertEqual(back['inputs']['aspect_ratio'], 'original')

    def test_receipt_without_applied_display_is_never_reused_for_16x9(self):
        result = self.prepare('16:9')
        # Corrupt the receipt's applied flag in place (simulates an interrupted/failed patch).
        manifest = self.out / 'prepared.json'
        stored = json.loads(manifest.read_text(encoding='utf-8'))
        stored['display_profile']['applied'] = False
        manifest.write_text(json.dumps(stored), encoding='utf-8')
        self.assertEqual(len(self.prepares), 1)
        again = self.prepare('16:9')
        self.assertEqual(len(self.prepares), 2)          # gate forced a rebuild
        self.assertTrue(again['display_profile']['applied'])


class AspectSnapshotAndSettingsTests(unittest.TestCase):
    def test_setting_round_trips_and_reaches_argv(self):
        with worker_temp_state() as state:
            app = worker.Worker(state, ROOT)
            values = app.dispatch('settings.set', {'values': {'aspect_ratio': '16:9'}})['settings']
            self.assertEqual(values['aspect_ratio'], '16:9')
            self.assertEqual(launcher.load_launch_settings(state)['aspect_ratio'], '16:9')
            argv = launcher.backend_command({
                'game_dir': 'game', 'display_mode': 'windowed', 'vsync': True, 'show_fps': False,
                'frame_rate': 30, 'aspect_ratio': '16:9', 'mouse_look': True,
                'mouse_sensitivity': 100, 'mouse_invert_y': False, 'readbacks': 'relaxed',
                'performance_capture': False, 'fps_cap': 120, 'htile_unqualified': False,
                'synchronous_recording': False, 'texture_update_locking': False}, 'play')
            self.assertIn('--aspect-ratio', argv)
            self.assertEqual(argv[argv.index('--aspect-ratio') + 1], '16:9')

    def test_invalid_choice_is_refused(self):
        with worker_temp_state() as state:
            app = worker.Worker(state, ROOT)
            with self.assertRaises(ValueError):
                app.dispatch('settings.set', {'values': {'aspect_ratio': '21:9'}})
            self.assertEqual(launcher.load_launch_settings(state)['aspect_ratio'], 'original')

    def test_snapshot_reports_requested_effective_and_restart(self):
        with worker_temp_state() as state:
            app = worker.Worker(state, ROOT)
            logs = state / 'logs'
            logs.mkdir(parents=True, exist_ok=True)
            (logs / 'last-run.json').write_text(json.dumps(
                {'mode': 'boot', 'display_profile': {'aspect_ratio': 'original',
                                                     'applied': False}}), encoding='utf-8')
            app.dispatch('settings.set', {'values': {'aspect_ratio': '16:9'}})
            framing = app.snapshot()['framing']
            self.assertEqual(framing['requested'], '16:9')
            self.assertEqual(framing['effective'], 'original')
            self.assertTrue(framing['restart_required'])
            app.dispatch('settings.set', {'values': {'aspect_ratio': 'original'}})
            framing = app.snapshot()['framing']
            self.assertFalse(framing['restart_required'])
            self.assertEqual(framing['effective'], 'original')

    def test_snapshot_without_a_previous_boot_has_no_effective(self):
        with worker_temp_state() as state:
            app = worker.Worker(state, ROOT)
            framing = app.snapshot()['framing']
            self.assertIsNone(framing['effective'])
            self.assertFalse(framing['restart_required'])


if __name__ == '__main__':
    unittest.main()
