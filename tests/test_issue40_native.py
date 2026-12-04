"""CPU-only production event, dialog, and diagnostic contracts; no gameplay claim."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class Issue40NativeTests(unittest.TestCase):
    def test_production_service_and_diagnostic_contracts(self):
        compiler = shutil.which(os.environ.get('CC', 'clang'))
        environment = os.environ.copy()
        if compiler is None and os.name == 'nt':
            candidate = Path(environment.get('MSYS2_ROOT', r'C:\msys64')) / 'clang64/bin/clang.exe'
            if candidate.is_file():
                compiler = str(candidate)
        self.assertIsNotNone(compiler, 'A C compiler is required for Issue #40 regressions')
        environment['PATH'] = str(Path(compiler).parent) + os.pathsep + environment.get('PATH', '')
        sources = ['test_event_flag.c', 'test_issue40_services.c', 'test_loading_output.c']
        if os.name != 'nt':
            sources.append('test_loading_frames.c')
        with tempfile.TemporaryDirectory(prefix='order-issue40-') as directory:
            for source in sources:
                with self.subTest(source=source):
                    binary = Path(directory) / (source + ('.exe' if os.name == 'nt' else '.bin'))
                    command = [compiler, '-std=c11', '-O2', '-UNDEBUG', '-Wall', '-Wextra', '-Werror',
                               '-pthread', '-I' + str(ROOT), '-I' + str(ROOT / 'src'),
                               str(ROOT / 'tests' / source), '-o', str(binary)]
                    if source == 'test_issue40_services.c':
                        command += [str(ROOT / 'src/runtime.c'), str(ROOT / 'src/runtime_trophies.c')]
                    if os.name == 'nt':
                        command += [str(ROOT / 'src/compat_win.c'), '-lonecore', '-lbcrypt', '-lws2_32']
                    built = subprocess.run(command, env=environment, capture_output=True, text=True, timeout=30)
                    self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
                    for enabled in ('0', '1'):
                        result = subprocess.run([str(binary)], env={**environment, 'ORDER1886_DIAG_SAVE': enabled},
                                                capture_output=True, text=True, timeout=15)
                        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


if __name__ == '__main__':
    unittest.main()
