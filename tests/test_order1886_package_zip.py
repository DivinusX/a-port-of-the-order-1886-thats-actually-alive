"""The Windows package ZIP uses POSIX member names whichever PowerShell builds it."""
import importlib.util
import tempfile
import unittest
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("order1886_zip", ROOT / "packaging/windows/order1886_zip.py")
order1886_zip = importlib.util.module_from_spec(spec)
spec.loader.exec_module(order1886_zip)


class PackageZipTests(unittest.TestCase):
    def test_members_are_posix_under_the_package_root(self):
        with tempfile.TemporaryDirectory() as temp:
            package = Path(temp) / "The Order 1886"
            (package / "bin").mkdir(parents=True)
            (package / "bin" / "order1886-worker.exe").write_bytes(b"w")
            (package / "package-manifest.json").write_text("{}")
            output = Path(temp) / "out.zip"
            self.assertEqual(order1886_zip.write_zip(package, output), 2)
            names = zipfile.ZipFile(output).namelist()
            self.assertEqual(names, ["The Order 1886/bin/order1886-worker.exe",
                                     "The Order 1886/package-manifest.json"])
            self.assertFalse(any("\\" in name for name in names))

    def test_build_script_no_longer_uses_compress_archive(self):
        script = (ROOT / "packaging/windows/order1886-go-build.ps1").read_text(encoding="utf-8")
        self.assertNotIn("Compress-Archive -LiteralPath $destination", script)
        self.assertIn("order1886_zip.py", script)


if __name__ == "__main__":
    unittest.main()
