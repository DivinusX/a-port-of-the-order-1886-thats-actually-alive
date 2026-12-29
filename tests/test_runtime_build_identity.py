import contextlib
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest import mock

SPEC = importlib.util.spec_from_file_location('runtime_build_identity',
    Path(__file__).resolve().parents[1] / 'scripts/runtime_build_identity.py')
identity = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(identity)


class BuildIdentityTests(unittest.TestCase):
    def write_build(self, out, *flags, log=''):
        (out / 'gpu').mkdir(exist_ok=True)
        (out / 'gpu/build.ninja').write_text(''.join(
            f'build CMakeFiles/ps4gpu.dir/f{i}.cpp.obj: CXX_COMPILER f{i}.cpp\n  CONFIG = x\n  FLAGS = {flag}\n'
            for i, flag in enumerate(flags)), encoding='utf-8')
        (out / 'gpu-build.log').write_text(log, encoding='utf-8')

    def pgo_build(self, lost, compiled=True):
        """The receipt fields of a build whose changed functions discard `lost` of 1000 counts."""
        with tempfile.TemporaryDirectory(prefix='a folder ') as directory:
            out = Path(directory)
            applied = out / 'pgo-abc123.profdata'
            applied.write_bytes(b'profile')
            log = '[1/2] Building CXX object CMakeFiles/ps4gpu.dir/f0.cpp.obj\n' if compiled else ''
            warning = ('function control flow change detected (hash mismatch) '
                       f'C:/a folder/x.cpp;hot Hash = 7 up to {lost} count discarded\n')
            self.write_build(out, f'-flto=thin -fprofile-use={applied.as_posix()}', log=log + warning * 2)
            with mock.patch.object(identity, 'command', return_value='Total count: 1000'), \
                 contextlib.redirect_stdout(io.StringIO()):
                return identity.gpu_build(out)

    def test_profile_and_its_mismatches_are_recorded(self):
        build = self.pgo_build(lost=10)
        self.assertEqual((build['lto'], build['pgo'], build['pgo_profile_sha256']), ('thin', 'use', 'abc123'))
        self.assertEqual(build['pgo_applied_sha256'], hashlib.sha256(b'profile').hexdigest())
        self.assertEqual((build['pgo_mismatched_functions'], build['pgo_discarded_percent']), (1, 1.0))

    def test_a_stale_profile_stops_the_build(self):
        with self.assertRaisesRegex(SystemExit, 'stale'):
            self.pgo_build(lost=30)

    def test_an_incremental_build_does_not_claim_a_fresh_profile(self):
        self.assertIsNone(self.pgo_build(lost=30, compiled=False)['pgo_discarded_percent'])

    def test_objects_built_differently_are_refused(self):
        with tempfile.TemporaryDirectory() as directory:
            self.write_build(Path(directory), '-flto=thin', '-O2')
            with self.assertRaisesRegex(SystemExit, 'do not agree'):
                identity.gpu_build(Path(directory))

    def check_receipt(self, platform, compiler, build_command):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            runtime = root / 'order1886-runtime'
            runtime.write_bytes(b'tested runtime')
            self.write_build(root, '-O2 -flto=thin')
            (root / 'source.c').write_text('source', encoding='utf-8')

            def command(*args):
                if args[:2] == ('git', 'ls-files'):
                    return 'source.c'
                if args[:2] == ('git', 'rev-parse'):
                    return 'verified-revision'
                if args[:2] in (('git', 'status'), ('git', 'submodule')):
                    return ''
                if args == (compiler, '--version'):
                    return 'verified compiler\nextra'
                if args == (compiler, '-dumpmachine'):
                    return 'verified-target'
                raise AssertionError(args)

            with mock.patch.object(identity, 'ROOT', root), \
                 mock.patch.object(identity, 'command', side_effect=command), \
                 mock.patch.object(identity.sys, 'argv', ['identity', str(runtime)]), \
                 mock.patch.object(identity.sys, 'platform', platform), \
                 mock.patch.dict('os.environ', {'CC': 'clang'}, clear=False), \
                 contextlib.redirect_stdout(io.StringIO()):
                identity.main()
            receipt = json.loads(runtime.with_name('runtime-build.json').read_text())
            self.assertEqual(receipt['runtime_sha256'], hashlib.sha256(runtime.read_bytes()).hexdigest())
            self.assertEqual(receipt['source_revision'], 'verified-revision')
            self.assertFalse(receipt['source_dirty'])
            self.assertEqual(receipt['compiler'], 'verified compiler')
            self.assertEqual(receipt['compiler_target'], 'verified-target')
            self.assertEqual((receipt['lto'], receipt['pgo']), ('thin', 'off'))
            self.assertEqual(receipt['build_command'], build_command)
            self.assertEqual(receipt['readback_policies'], ['relaxed','precise','selective'])

    def test_windows_receipt_preserves_msys_build_command(self):
        self.check_receipt('win32', 'clang', ['C:/msys64/usr/bin/bash.exe', 'build.sh'])

    def test_linux_receipt_records_native_build_command(self):
        self.check_receipt('linux', 'clang', ['bash', 'build.sh'])


if __name__ == '__main__':
    unittest.main()
