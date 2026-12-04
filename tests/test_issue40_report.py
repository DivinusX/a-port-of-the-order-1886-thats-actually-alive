"""Shareable evidence must remain bounded and exclude save bytes and arbitrary env."""
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('loading_report', ROOT / 'tools/order1886_loading_report.py')
report = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(report)


class LoadingReportTests(unittest.TestCase):
    def test_bounded_excerpts_keep_first_error_and_last_summary(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'run.json').write_text(json.dumps({'runtime_sha256': 'identified',
                'build': {'source_revision': 'revision', 'source_dirty': False},
                'runtime_environment': {'DO_NOT_SHARE': 'private'}, 'exit_code': 0}))
            with (root / 'native.log').open('wb') as log:
                log.write(b'preceding operation\n\nEncountered an error:\n:\n')
                for _ in range(1000):
                    log.write(b'SaveTrace: bounded evidence\n')
                log.write(b'x' * (2 * 1024 * 1024))
                log.write(b'\n[guest-log: exact empty error; total=200000; suppressed=199996]\n')
                log.write(b'final useful message\xff\n')
            result = report.collect(root)
            self.assertEqual(result['source_revision'], 'revision')
            self.assertIn('preceding operation', result['first_error_context'])
            self.assertIn('Encountered an error:', result['first_error_context'])
            self.assertIn('total=200000', result['aggregation_summaries'][-1])
            self.assertIn('final useful message', result['final_log_excerpt'][-1])
            encoded = json.dumps(result)
            self.assertNotIn('private', encoded)
            self.assertLess(len(encoded), 150000)
            target = root / 'report.json'
            target.write_text('keep existing file')
            with self.assertRaises(FileExistsError):
                report.main(['--run-dir', str(root), '--output', str(target)])
            self.assertEqual(target.read_text(), 'keep existing file')

    def test_large_record_is_rejected_before_parsing(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / 'run.json').write_bytes(b'x' * (1024 * 1024 + 1))
            with self.assertRaisesRegex(ValueError, 'size limit'):
                report.collect(root)


if __name__ == '__main__':
    unittest.main()
