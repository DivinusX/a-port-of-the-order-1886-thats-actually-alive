"""The production environment filter must deliver explicit diagnostics to a real child."""
import json
import os
from pathlib import Path
import sys
import tempfile
import unittest

import order1886


class DiagnosticEnvironmentTests(unittest.TestCase):
    def test_save_trace_opt_in_reaches_child_without_leaking_other_runtime_knobs(self):
        with tempfile.TemporaryDirectory(prefix='Order diagnostics ') as directory:
            state = Path(directory)
            # Windows venv python.exe redirects to another process. As in the
            # lifecycle fixtures, exercise the real interpreter/direct child.
            python = getattr(sys, '_base_executable', sys.executable)
            for value in (None, '0', '1'):
                with self.subTest(value=value):
                    inherited = dict(os.environ)
                    inherited.pop('ORDER1886_DIAG_SAVE', None)
                    inherited['ORDER1886_NOT_ALLOWLISTED'] = 'must not reach child'
                    inherited['ORDER1886_REPLAY_SRT_FALLBACK'] = '0'
                    if value is not None:
                        inherited['ORDER1886_DIAG_SAVE'] = value
                    environment = order1886.runtime_process_environment(Path(python), inherited)
                    environment['ORDER1886_USER_DIR'] = str(state)
                    source = ('import json,os; print(json.dumps({key: os.environ.get(key) for key in '
                              "('ORDER1886_DIAG_SAVE','ORDER1886_NOT_ALLOWLISTED',"
                              "'ORDER1886_REPLAY_SRT_FALLBACK')}))")
                    log = state / 'child.log'
                    result = order1886.run_process([python, '-c', source], environment, log, timeout=5)
                    self.assertEqual(result['exit_code'], 0)
                    lines = [line for line in log.read_text().splitlines() if line.startswith('{')]
                    self.assertEqual(len(lines), 1, log.read_text())
                    received = json.loads(lines[0])
                    self.assertEqual(received['ORDER1886_DIAG_SAVE'], value)
                    self.assertIsNone(received['ORDER1886_NOT_ALLOWLISTED'])
                    self.assertEqual(received['ORDER1886_REPLAY_SRT_FALLBACK'], '0')


if __name__ == '__main__':
    unittest.main()
