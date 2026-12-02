# SPDX-License-Identifier: GPL-2.0-or-later
"""recomplauncher.json (#85) against the settings, editions and state layout the port really uses.

RecompLauncher edits settings.json with the values this file lists and starts a session with it,
so a value the launcher refuses would stop Play. Values are decoded the way RecompLauncher's JSON
settings file does it (profile.rs File::set): parsed as JSON, otherwise kept as a string.
"""
import json
from pathlib import Path
import tempfile
import unittest

import order1886
from launcher import order1886_common as legacy
from launcher import order1886_worker as worker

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


class RecompLauncherSettingsTests(unittest.TestCase):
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
                for patch in patches:
                    worker.validate_patch(patch)

    def test_defaults_match_the_launchers_own(self):
        defaults = legacy.load_launch_settings(Path(tempfile.gettempdir()), {})
        for setting in MANIFEST['settings']:
            for key, value in setting['defaults'].items():
                with self.subTest(setting=setting['id'], key=key):
                    self.assertEqual(decoded(value), defaults[key])

    def test_a_settings_file_recomplauncher_wrote_starts_a_session(self):
        # Every setting on a non-default choice at once, as a player could leave them.
        values = {}
        for setting in MANIFEST['settings']:
            if 'slider' in setting:
                slider = setting['slider']
                values[slider['key']] = decoded(slider['format'] % slider['max'])
            else:
                values.update({key: decoded(value) for key, value in setting['choices'][-1]['set'].items()})
        with tempfile.TemporaryDirectory() as temp:
            state = Path(temp) / 'user'
            state.mkdir()
            (state / 'settings.json').write_text(json.dumps(values, indent=2) + '\n', encoding='utf-8')
            app = worker.Worker(state, worker.PROJECT_ROOT)
            loaded = app.settings()
            for key, value in values.items():
                self.assertEqual(loaded[key], value, key)
            worker.validate_patch({key: value for key, value in loaded.items()
                                   if key in worker.FIELD_BY_KEY and worker.FIELD_BY_KEY[key]['available']})
            legacy.backend_command({**loaded, 'game_dir': str(Path(temp) / 'game')}, state=state)


class RecompLauncherLayoutTests(unittest.TestCase):
    def test_the_copy_check_accepts_every_edition_the_port_accepts(self):
        (game,) = MANIFEST['inputs']
        self.assertEqual(sorted(game['check']['ids']), sorted(order1886.editions.TITLE_IDS))

    def test_paths_are_the_packaged_state_folder(self):
        (config,) = MANIFEST['config']
        self.assertEqual([entry['path'] for entry in config['file']], [STATE + '/settings.json'])
        self.assertEqual(MANIFEST['saves'], [STATE + '/savedata'])
        self.assertEqual(MANIFEST['folders']['saves'], [{'path': STATE + '/savedata'}])
        self.assertEqual(MANIFEST['folders']['logs'], [{'path': STATE + '/logs'}])
        # Nothing RecompLauncher writes on every start: settings.json changes only when the player
        # changes a setting, so the in-game menu's import (newest file wins) is never undercut.
        self.assertFalse({'always', 'ensure', 'new', 'game_path'} & config.keys())


if __name__ == '__main__':
    unittest.main()
