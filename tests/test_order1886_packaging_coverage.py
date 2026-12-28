"""Every module an entry point imports must be shipped by both package builders.

`order1886.py` resolves `import prepare`, `import order1886_patches` and friends by inserting
its own `scripts/` directory into `sys.path` at runtime. PyInstaller cannot see that, so the
modules are shipped as data files by an explicit list in each builder. A missing entry is a
`ModuleNotFoundError` on Play in the packaged launcher and nothing in the test suite or the
packaged smoke noticed it — which is exactly how `order1886_patches.py` was nearly lost.
"""
import runpy
from pathlib import Path, PurePosixPath
import re
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
WINDOWS = ROOT / 'packaging/windows/order1886-go-build.ps1'


def scripts_imported(path):
    """Module names a file imports from scripts/, bare or through the scripts package."""
    text = path.read_text(encoding='utf-8')
    names = set(re.findall(r'^\s*import\s+(order1886_\w+|prepare|link_modules|link_libc|'
                           r'save_backup)\b', text, re.MULTILINE))
    names |= set(re.findall(r'^\s*from\s+(?:scripts\.)?(order1886_\w+|prepare|link_modules|'
                            r'link_libc|save_backup)\s+import\b', text, re.MULTILINE))
    return names


def windows_list():
    text = WINDOWS.read_text(encoding='utf-8')
    # The script has two loops with the same head; anchor on the one that ships scripts.
    start = text.index("foreach ($name in @('prepare.py'")
    block = text[start:]
    block = block[: block.index('))')]
    return {name.replace('.py', '') for name in re.findall(r"'([\w.]+\.py)'", block)}


class PackagingCoverageTests(unittest.TestCase):
    def test_the_go_worker_ships_every_module_the_backend_imports(self):
        needed = scripts_imported(ROOT / 'order1886.py') | scripts_imported(ROOT / 'launcher/order1886_worker.py')
        self.assertIn('order1886_patches', needed)
        missing = sorted(needed - windows_list())
        self.assertFalse(missing, f'order1886-go-build.ps1 does not ship: {missing}')

    def test_the_guard_would_fail_for_a_missing_entry(self):
        # The scan is source-driven: adding an import without adding the module must fail.
        self.assertTrue(scripts_imported(ROOT / 'order1886.py'))
        self.assertNotIn('__not_a_module__', windows_list())


class PythonNoticeTests(unittest.TestCase):
    def test_standalone_python_notice_is_included(self):
        collect = runpy.run_path(str(WINDOWS.with_name('order1886_notices.py')))['collect']
        with tempfile.TemporaryDirectory() as tmp:
            prefix = Path(tmp) / 'python'
            stdlib = prefix / 'lib' / 'python3.13'
            stdlib.mkdir(parents=True)
            text = 'CPython redistribution terms\n'
            (stdlib / 'LICENSE.txt').write_text(text, encoding='utf-8')
            with patch.dict(collect.__globals__, {
                'sys': SimpleNamespace(base_prefix=str(prefix), prefix=str(prefix)),
                'sysconfig': SimpleNamespace(get_path=lambda name: str(stdlib)),
                'SHIPPED': (),
            }):
                destination = Path(tmp) / 'notices'
                collect(destination)
            self.assertEqual((destination / 'CPython-LICENSE.txt').read_text(encoding='utf-8'), text)


class LibraryNoticeTests(unittest.TestCase):
    """packaging/order1886_library_notices.py: every bundled library is named with its package and license."""

    def setUp(self):
        self.notices = runpy.run_path(str(ROOT / 'packaging/order1886_library_notices.py'))
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name) / 'msys64'
        self.dependencies = self.root / 'clang64/bin'
        self.shipped = Path(folder.name) / 'The Order 1886/bin'
        self.target = Path(folder.name) / 'The Order 1886/notices'
        for path in (self.dependencies, self.shipped, self.root / 'clang64/share/licenses/one'):
            path.mkdir(parents=True)
        entry = self.root / 'var/lib/pacman/local/pkg-one-1.2-3'
        entry.mkdir(parents=True)
        (entry / 'desc').write_text('%NAME%\npkg-one\n\n%VERSION%\n1.2-3\n\n%URL%\nhttps://one.example\n\n'
                                    '%LICENSE%\nspdx:MIT\n\n', encoding='utf-8')
        (entry / 'files').write_text('%FILES%\nclang64/bin/one.dll\nclang64/share/licenses/one/COPYING\n\n',
                                     encoding='utf-8')
        (self.root / 'clang64/share/licenses/one/COPYING').write_text('terms', encoding='utf-8')
        for folder in (self.dependencies, self.shipped):
            (folder / 'one.dll').write_bytes(b'one')

    def collect(self):
        self.notices['windows'](self.shipped, self.dependencies, self.target)
        return (self.target / 'LIBRARIES.md').read_text(encoding='utf-8')

    def test_package_version_license_and_text_are_recorded(self):
        self.assertIn('| `one.dll` | pkg-one 1.2-3 | MIT | https://one.example | `libraries/pkg-one/` |', self.collect())
        self.assertEqual((self.target / 'libraries/pkg-one/COPYING').read_text(encoding='utf-8'), 'terms')

    def test_a_library_nobody_owns_stops_the_build(self):
        (self.shipped / 'stray.dll').write_bytes(b'?')
        with self.assertRaisesRegex(SystemExit, 'stray.dll'):
            self.collect()

    def test_a_library_from_elsewhere_stops_the_build(self):
        (self.shipped / 'one.dll').write_bytes(b'another build')
        with self.assertRaisesRegex(SystemExit, 'one.dll'):
            self.collect()

    def test_linux_libraries_come_from_the_package_database(self):
        def query(command, **_):
            if command[:2] == ['dpkg', '-S']:  # known under /lib only, as on a merged-/usr system
                known = command[2].replace(chr(92), '/') == '/lib/x/libone.so.1.2'
                return SimpleNamespace(returncode=0 if known else 1, stdout='libone1:amd64: /lib/x/libone.so.1.2')
            return SimpleNamespace(returncode=0, stdout='1.2-3ubuntu1|https://one.example')
        with patch.dict(self.notices['linux'].__globals__, {'subprocess': SimpleNamespace(run=query)}):
            self.notices['linux']({'libone.so.1': PurePosixPath('/usr/lib/x/libone.so.1.2'),
                                   'libSDL3.so.0': PurePosixPath('/usr/local/lib/libSDL3.so.0.2.30')},
                                  ['order1886_fsr3.so'], self.target)
        text = (self.target / 'LIBRARIES.md').read_text(encoding='utf-8')
        self.assertIn('| `libone.so.1` | libone1 1.2-3ubuntu1 | see the text | https://one.example |', text)
        self.assertIn('| `libSDL3.so.0` | not from a package; `libSDL3.so.0.2.30` | Zlib |', text)
        self.assertIn('`LICENSES/SDL3/`', text)
        self.assertIn('| `order1886_fsr3.so` |', text)
        self.assertTrue((self.target / 'libraries/order1886_fsr3/third_party/fsr-vulkan/LICENSE.txt').is_file())

    def test_both_package_builders_use_it(self):
        for builder in (WINDOWS, ROOT / 'packaging/linux/order1886-go-package.py'):
            self.assertIn('order1886_library_notices', builder.read_text(encoding='utf-8'))


if __name__ == '__main__':
    unittest.main()
