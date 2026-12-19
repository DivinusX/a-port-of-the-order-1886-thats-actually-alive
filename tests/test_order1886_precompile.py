"""Issue #71: launcher precompile, enhanced replay propagation, and cache status.

The watchdog is the only code that decides when a precompile session is done, and the
replay switch decides which cached variants a session may replay. Both must fail loudly
on the wrong evidence rather than silently, so these tests drive them with synthetic
logs and controlled environments, never a real game.
"""
import hashlib
import json
from pathlib import Path
import tempfile
import sys
import threading
import unittest
from unittest.mock import patch

import order1886
from launcher import order1886_common as common
from launcher import order1886_worker as worker


def runtime_with(state):
    runtime = state / 'runtime.bin'
    runtime.write_bytes(b'native fixture')
    receipt = {'runtime_sha256': hashlib.sha256(runtime.read_bytes()).hexdigest(),
               'game_profile': 'order1886', 'runtime_abi': order1886.RUNTIME_ABI}
    runtime.with_name('runtime-build.json').write_text(json.dumps(receipt))
    return runtime


class ReplayEnvironmentTests(unittest.TestCase):
    """The persisted Enhanced replay setting reaches the runtime; a diagnostic override wins."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.runtime = runtime_with(self.root)
        self.state = self.root / 'state'
        self.state.mkdir()

    def env(self, settings, inherited=None):
        return order1886.runtime_environment(self.runtime, self.state, settings,
                                             inherited if inherited is not None else {})

    def test_default_is_on_for_windows_only(self):
        # v0.2.80: Windows qualified the replay (SR-2/SR-3 + owner glyph check); Linux stays opt-in.
        self.assertEqual(self.env({})['ORDER1886_REPLAY_SRT_FALLBACK'],
                         '1' if sys.platform == 'win32' else '0')

    def test_persisted_setting_reaches_the_runtime(self):
        self.assertEqual(self.env({'replay_srt_fallback': True})['ORDER1886_REPLAY_SRT_FALLBACK'], '1')

    def test_diagnostic_environment_override_wins_over_the_setting(self):
        env = self.env({'replay_srt_fallback': False},
                       {'ORDER1886_REPLAY_SRT_FALLBACK': '1'})
        self.assertEqual(env['ORDER1886_REPLAY_SRT_FALLBACK'], '1')


class ReplayMigrationTests(unittest.TestCase):
    """v0.2.80 turns a stored pre-v0.2.80 false into On once on Windows; a later explicit Off stays."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.state = Path(self.temp.name) / 'user'
        self.state.mkdir()
        self.settings = self.state / 'settings.json'
        self.settings.write_text(json.dumps({'replay_srt_fallback': False, 'vsync': True}))

    def stored(self):
        return json.loads(self.settings.read_text())

    @patch('sys.platform', 'win32')
    def test_old_stored_false_becomes_on_and_is_marked_on_next_save(self):
        self.assertTrue(common.load_launch_settings(self.state)['replay_srt_fallback'])
        worker.Worker(self.state, worker.PROJECT_ROOT).dispatch('settings.set', {'values': {'vsync': False}})
        self.assertTrue(self.stored()['replay_srt_fallback'])
        self.assertTrue(self.stored()[common.REPLAY_MIGRATION])

    @patch('sys.platform', 'win32')
    def test_explicit_off_after_upgrade_is_kept(self):
        app = worker.Worker(self.state, worker.PROJECT_ROOT)
        app.dispatch('settings.set', {'values': {'replay_srt_fallback': False}})
        self.assertFalse(self.stored()['replay_srt_fallback'])
        self.assertFalse(common.load_launch_settings(self.state)['replay_srt_fallback'])

    @patch('sys.platform', 'linux')
    def test_linux_keeps_the_stored_value(self):
        self.assertFalse(common.load_launch_settings(self.state)['replay_srt_fallback'])


class PrecompileCommandTests(unittest.TestCase):
    def test_precompile_mode_appends_the_backend_flag(self):
        values = common.load_launch_settings(Path(tempfile.mkdtemp()), {})
        command = common.backend_command(values, mode='precompile')
        self.assertIn('--precompile', command)
        self.assertNotIn('--check-imports', command)
        self.assertNotIn('--prepare-only', command)

    def test_precompile_is_a_real_mutually_exclusive_action(self):
        parser = order1886.argument_parser()
        self.assertFalse(vars(parser.parse_args([])).get('precompile'))
        self.assertTrue(vars(parser.parse_args(['--precompile'])).get('precompile'))
        with self.assertRaises(SystemExit):
            parser.parse_args(['--precompile', '--prepare-only'])

    def test_replay_flag_travels_with_the_other_graphics_settings(self):
        values = common.load_launch_settings(Path(tempfile.mkdtemp()), {})
        values['replay_srt_fallback'] = True
        command = common.backend_command(values, mode='play')
        self.assertIn('--replay-srt-fallback', command)
        self.assertEqual(command[command.index('--replay-srt-fallback') + 1], '1')


class WarmupWatchdogTests(unittest.TestCase):
    """The watchdog acts on the runtime's real warm-up summary lines and nothing else."""

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.log = self.root / 'native.log'
        self.stop = self.root / 'stop'
        self.result = {'status': 'partial', 'done': 0, 'total': 0, 'seconds': None,
                       'refusals': '', 'replay': 'off'}

    def run_watchdog(self, text, deadline=5.0):
        self.log.write_text(text)
        watch = threading.Thread(target=order1886.warmup_watchdog,
                                 args=(self.log, self.stop, self.result, deadline))
        watch.start()
        watch.join(timeout=deadline + 5)
        self.assertFalse(watch.is_alive(), 'the watchdog did not respect its deadline')

    def test_completion_summary_stops_the_session_and_records_numbers(self):
        self.run_watchdog(
            'Pipeline warm-up: loading in the background (4 threads)\n'
            'Warm-up progress: 1.00 s, read 100, submitted 50, completed 20, done 30/581, '
            'batches 5, reading 1\n'
            'Pipeline warm-up: 581 of 581 pipelines in 2.50 s in the background (4 threads)\n'
            'Pipeline warm-up refusals: none (SRT fallback replay on)\n')
        self.assertTrue(self.stop.exists(), 'the session was never asked to close')
        self.assertEqual(self.result['status'], 'complete')
        self.assertEqual((self.result['done'], self.result['total'], self.result['seconds']),
                         (581, 581, 2.5))
        self.assertEqual((self.result['refusals'], self.result['replay']), ('none', 'on'))

    def test_blocking_warmup_summary_also_stops_the_session(self):
        self.run_watchdog('Pipeline warm-up: 369 of 581 pipelines in 0.60 s (0 threads)\n'
                          'Pipeline warm-up refusals: SRT fallback 212 (SRT fallback replay off)\n')
        self.assertTrue(self.stop.exists())
        self.assertEqual(self.result['done'], 369)
        self.assertEqual(self.result['replay'], 'off')

    def test_unrelated_log_never_stops_a_session(self):
        # Negative control: a watchdog that stopped on any 'warm-up' text would fire here.
        self.run_watchdog('Game started\nBuilding shader cache\nNo warm-up ran.\n', deadline=0.4)
        self.assertFalse(self.stop.exists())
        self.assertEqual(self.result['status'], 'partial')

    def test_incompatible_cache_profile_reports_rebuilding_and_closes(self):
        self.run_watchdog(order1886.CACHE_REBUILD + '\n')
        self.assertTrue(self.stop.exists())
        self.assertEqual(self.result['status'], 'rebuilding')


class WorkerPrecompileModeTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.state = Path(self.temp.name) / 'state'
        self.app = worker.Worker(self.state, worker.PROJECT_ROOT)

    def test_unknown_modes_are_still_rejected(self):
        with self.assertRaisesRegex(ValueError, 'Unsupported session mode'):
            self.app.dispatch('session.start', {'mode': 'precompile-shaders'})

    def test_precompile_mode_reaches_the_backend_command(self):
        self.state.mkdir()
        started = []
        with patch.object(worker.order1886, 'inspect_game', return_value={}), \
             patch.object(worker.legacy, 'backend_command',
                          side_effect=lambda *a, **k: started.append((a, k)) or ['true']), \
             patch.object(worker.legacy, 'session_worker'):
            self.app.dispatch('session.start', {'mode': 'precompile'})
        self.assertEqual(started[0][1].get('mode') or started[0][0][1], 'precompile')

    def test_cache_clear_still_requires_confirmation(self):
        with self.assertRaises(ValueError):
            self.app.dispatch('cache.clear', {})


class ShaderCacheStateTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.state = Path(self.temp.name) / 'state'
        self.state.mkdir()
        self.app = worker.Worker(self.state, worker.PROJECT_ROOT)

    def cache_dir(self, title='CUSA00785'):
        from scripts import order1886_cache as cache
        return cache.title_cache_dir(self.state, title)

    def test_counts_only_the_store_blobs(self):
        directory = self.cache_dir()
        directory.mkdir(parents=True)
        for index in range(3):
            (directory / f'key{index}.key').write_bytes(b'x')
        (directory / 'stage.meta').write_bytes(b'x')
        (directory / 'binary.spv').write_bytes(b'x')
        (directory / 'notes.txt').write_text('not a blob')
        with patch.object(order1886, 'find_runtime', side_effect=ValueError('no runtime')):
            state = self.app.shader_cache_state({}, {'TITLE_ID': 'CUSA00785'})
        self.assertEqual((state['pipelines'], state['stages'], state['binaries']), (3, 1, 1))
        self.assertFalse(state['archived'])
        self.assertEqual(state['last'], None)

    def test_last_warmup_result_is_reported_when_recorded(self):
        logs = self.state / 'logs'
        logs.mkdir()
        result = {'status': 'complete', 'done': 581, 'total': 581, 'seconds': 2.5,
                  'exit_code': 0, 'utc': '2026-12-03T00:00:00+00:00'}
        (logs / 'shader-warmup.json').write_text(json.dumps(result))
        state = self.app.shader_cache_state({}, {'TITLE_ID': 'CUSA00785'})
        self.assertEqual(state['last'], result)

    def test_missing_cache_reports_zeros_not_an_error(self):
        state = self.app.shader_cache_state({}, None)
        self.assertEqual(state['pipelines'], 0)
        self.assertTrue(state['dir'])


if __name__ == '__main__':
    unittest.main()
