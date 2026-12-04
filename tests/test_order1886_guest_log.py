"""Exact diagnostic aggregation is log hygiene, not chapter-load acceptance."""
from paths import ROOT
import datetime as dt
import io
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import threading
import time
import unittest
from unittest.mock import patch

if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
import order1886
from order1886_guest_log import EMPTY_ERROR, GuestLogAggregator


class GuestLogTests(unittest.TestCase):
    def aggregate(self, chunks):
        sink = io.BytesIO()
        aggregate = GuestLogAggregator(
            sink, clock=lambda: 12.0,
            wall_clock=lambda: dt.datetime(2026, 1, 1, tzinfo=dt.timezone.utc))
        for chunk in chunks:
            aggregate.write(chunk)
            self.assertLess(len(aggregate.pending), len(EMPTY_ERROR))
        aggregate.finish()
        return sink.getvalue(), aggregate

    def test_every_split_boundary_including_nonempty_shared_prefix(self):
        data = (b'prefix\xff\nEncountered an error:\n: device lost\n' + EMPTY_ERROR * 9
                + b'\nEncountered an error:\n: meaningful\xfe\n'
                + b'\nEncountered an erro')
        expected, _ = self.aggregate([data])
        for boundary in range(len(data) + 1):
            with self.subTest(boundary=boundary):
                actual, aggregate = self.aggregate([data[:boundary], data[boundary:]])
                self.assertEqual(actual, expected)
                self.assertEqual((aggregate.total, aggregate.suppressed), (9, 5))
        self.assertIn(b': device lost\n', expected)
        self.assertIn(b': meaningful\xfe\n', expected)
        self.assertIn(b'\nEncountered an erro', expected)

    def test_byte_at_a_time_matches_whole_stream(self):
        data = b'\xffunrelated\x00' + EMPTY_ERROR * 12 + b'last\xfe\nEncountered an error:\n:'
        expected, _ = self.aggregate([data])
        actual, aggregate = self.aggregate(bytes([byte]) for byte in data)
        self.assertEqual(actual, expected)
        self.assertEqual(aggregate.total, 12)

    def test_every_partial_signature_survives_eof_after_suppression(self):
        for size in range(len(EMPTY_ERROR)):
            with self.subTest(size=size):
                tail = EMPTY_ERROR[:size]
                actual, aggregate = self.aggregate([EMPTY_ERROR * 8, tail])
                self.assertTrue(actual.startswith(EMPTY_ERROR * 4 + tail))
                self.assertEqual(aggregate.pending, b'')
                self.assertEqual(aggregate.suppressed, 4)
                self.assertIn(b'total=8; suppressed=4; retained=4;', actual)

    def test_nonempty_errors_crlf_and_metadata_are_exact_passthrough(self):
        data = (b'\nEncountered an error:\n: disk failure\n'
                b'\nEncountered an error:\nVulkan device lost:\n'
                b'\r\nEncountered an error:\r\n:\r\n'
                b'[caller=0x7f61f0 thread=41] native diagnostic\xff\x00\n') * 100
        actual, aggregate = self.aggregate([data])
        self.assertEqual(actual, data)
        self.assertEqual(aggregate.total, 0)
        self.assertIsNone(aggregate.first_utc)

    def test_long_nonmatching_stream_retains_only_bounded_prefix(self):
        class CountingSink:
            size = 0
            flushes = 0

            def write(self, data):
                self.size += len(data)

            def flush(self):
                self.flushes += 1

        sink = CountingSink()
        aggregate = GuestLogAggregator(sink)
        block = b'x' * 65536 + EMPTY_ERROR[:-1] + b'not-a-match'
        for _ in range(128):
            aggregate.write(block)
            self.assertLess(len(aggregate.pending), len(EMPTY_ERROR))
        aggregate.finish()
        self.assertEqual(sink.size, len(block) * 128)
        self.assertEqual(sink.flushes, 129)
        self.assertEqual(aggregate.total, 0)

    def test_periodic_summaries_and_final_exact_total_use_monotonic_clock(self):
        now = [0.0]
        sink = io.BytesIO()
        aggregate = GuestLogAggregator(
            sink, clock=lambda: now[0],
            wall_clock=lambda: dt.datetime(2026, 1, 1, tzinfo=dt.timezone.utc))
        for stamp in (0.0, 5.0, 9.999, 10.0):
            now[0] = stamp
            aggregate.write(EMPTY_ERROR * 100)
        aggregate.finish()
        result = sink.getvalue()
        self.assertEqual(result.count(EMPTY_ERROR), 4)
        self.assertEqual(result.count(b'[guest-log:'), 3)
        self.assertIn(b'total=400; suppressed=396; retained=4;', result)
        self.assertIn(b'first_utc=2026-01-01T00:00:00+00:00;', result)
        self.assertIn(b'first_monotonic=0.000000; last_monotonic=10.000000', result)
        self.assertEqual(aggregate.first_monotonic, 0.0)
        self.assertEqual(aggregate.last_monotonic, 10.0)

    def test_two_hundred_thousand_errors_have_bounded_output(self):
        sink = io.BytesIO()
        aggregate = GuestLogAggregator(sink, clock=lambda: 0.0)
        block = EMPTY_ERROR * 1000
        for _ in range(200):
            aggregate.write(block)
        aggregate.finish()
        self.assertEqual(aggregate.total, 200000)
        self.assertEqual(aggregate.suppressed, 199996)
        self.assertEqual(sink.getvalue().count(EMPTY_ERROR), 4)
        self.assertIn(b'total=200000; suppressed=199996;', sink.getvalue())
        self.assertLess(len(sink.getvalue()), 1024)


class GuestLogProcessTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.base = Path(temporary.name)
        self.env = dict(os.environ, ORDER1886_USER_DIR=str(self.base))
        self.log = self.base / 'native.log'
        # Avoid the Windows venv redirector when inspecting direct-child lifetime.
        self.python = getattr(sys, '_base_executable', sys.executable)

    def run_child(self, source, **kwargs):
        return order1886.run_process([self.python, '-c', source], self.env,
                                     self.log, timeout=5, **kwargs)

    def test_exit_23_preserves_invalid_bytes_and_final_partial_tail(self):
        payload = EMPTY_ERROR * 20 + b'meaningful\xff\nEncountered an error:\n: nonempty\n' + EMPTY_ERROR[:-1]
        result = self.run_child(f'import os; os.write(1, {payload!r}); raise SystemExit(23)')
        data = self.log.read_bytes().split(b'\n', 1)[1]
        self.assertEqual(result['exit_code'], 23)
        self.assertEqual(result['runtime_exit_code'], 23)
        self.assertFalse(result['timed_out'])
        self.assertTrue(data.startswith(EMPTY_ERROR * 4))
        self.assertIn(b'meaningful\xff\nEncountered an error:\n: nonempty\n' + EMPTY_ERROR[:-1], data)
        self.assertIn(b'total=20; suppressed=16;', data)

    def test_concurrent_native_stdout_stderr_writes_keep_per_thread_order(self):
        result = self.run_child('''import os, threading
signature = b'\\nEncountered an error:\\n:\\n'
barrier = threading.Barrier(2)
def writer(worker):
    barrier.wait()
    for sequence in range(100):
        frame = ('thread=%d; seq=%d; native=' % (worker, sequence)).encode() + b'\\xff\\n'
        os.write(worker + 1, frame + signature)
threads = [threading.Thread(target=writer, args=(worker,)) for worker in range(2)]
for thread in threads: thread.start()
for thread in threads: thread.join()
''')
        self.assertEqual(result['exit_code'], 0)
        data = self.log.read_bytes().split(b'\n', 1)[1]
        records = re.findall(rb'thread=([01]); seq=(\d+); native=\xff\n', data)
        self.assertEqual(len(records), 200)
        for worker in (b'0', b'1'):
            self.assertEqual([int(seq) for owner, seq in records if owner == worker], list(range(100)))
        self.assertEqual(data.count(EMPTY_ERROR), 4)
        self.assertIn(b'total=200; suppressed=196;', data)

    def test_log_is_flushed_while_child_is_still_running(self):
        acknowledgement = self.base / 'log-observed'
        observed = []

        def observe():
            deadline = time.monotonic() + 5
            while time.monotonic() < deadline:
                if self.log.exists() and b'Pipeline warm-up: 3 of 3 pipelines in 0.1 s' in self.log.read_bytes():
                    observed.append(True)
                    acknowledgement.touch()
                    return
                time.sleep(0.01)

        observer = threading.Thread(target=observe)
        observer.start()
        try:
            result = self.run_child(f'''import os, time
from pathlib import Path
os.write(1, b'Pipeline warm-up: 3 of 3 pipelines in 0.1 s\\n')
deadline = time.monotonic() + 4
while not Path({str(acknowledgement)!r}).exists():
    if time.monotonic() >= deadline: raise SystemExit(42)
    time.sleep(0.01)
''')
        finally:
            observer.join(timeout=6)
        self.assertFalse(observer.is_alive())
        self.assertEqual(result['exit_code'], 0)
        self.assertEqual(observed, [True])

    def test_direct_child_exit_does_not_wait_for_inherited_pipe_eof(self):
        with socket.socket() as gate:
            gate.bind(('127.0.0.1', 0))
            gate.listen(1)
            gate.settimeout(5)
            descendant = (
                'import socket; '
                f'connection=socket.create_connection({gate.getsockname()!r}, timeout=5); '
                'connection.recv(1)')
            try:
                result = self.run_child(f'''import os, subprocess, sys
# The inherited pipe stays open, but no descendant pins the fixture directory.
subprocess.Popen([sys.executable, '-c', {descendant!r}], cwd=os.path.dirname(sys.executable))
os.write(1, b'final-child-tail\\xff')
raise SystemExit(23)
''')
                self.assertEqual(result['exit_code'], 23)
                self.assertLess(result['elapsed_seconds'], 4)
                self.assertTrue(self.log.read_bytes().endswith(b'final-child-tail\xff'))
            finally:
                with gate.accept()[0] as connection:
                    connection.settimeout(5)
                    connection.sendall(b'x')
                    # Wait for the descendant to close its control connection
                    # before cleanup; never make run_process wait for its EOF.
                    self.assertEqual(connection.recv(1), b'')

    def test_sink_failure_kills_reaps_and_closes_pipe(self):
        processes = []
        popen = subprocess.Popen

        def capture(*args, **kwargs):
            child = popen(*args, **kwargs)
            processes.append(child)
            return child

        class FailingSink:
            def write(self, data):
                raise OSError('intentional log sink failure')

            def flush(self):
                pass

        try:
            with patch.object(order1886.subprocess, 'Popen', side_effect=capture), \
                    patch.object(order1886.guest_log, 'GuestLogAggregator',
                                 side_effect=lambda sink: GuestLogAggregator(FailingSink())):
                with self.assertRaisesRegex(OSError, 'intentional log sink failure'):
                    self.run_child("import os; exec(\"while True: os.write(1, b'x' * 65536)\")")
            self.assertEqual(len(processes), 1)
            self.assertIsNotNone(processes[0].poll())
            self.assertTrue(processes[0].stdout.closed)
            self.log.rename(self.base / 'released.log').unlink()
        finally:
            for child in processes:
                if child.poll() is None:
                    child.kill()
                child.wait()

    def test_exit_after_empty_read_still_drains_final_guest_error(self):
        processes = []
        popen = subprocess.Popen
        read_pipe = order1886.guest_log.read_pipe
        first = True

        def capture(*args, **kwargs):
            child = popen(*args, **kwargs)
            processes.append(child)
            return child

        with socket.socket() as gate:
            gate.bind(('127.0.0.1', 0))
            gate.listen(1)
            gate.settimeout(5)

            def exit_during_empty_read(pipe, timeout):
                nonlocal first
                if first:
                    first = False
                    # Deterministically model an empty PeekNamedPipe result
                    # followed by the child writing/exiting before our poll.
                    with gate.accept()[0] as connection:
                        connection.sendall(b'x')
                    processes[0].wait(timeout=5)
                    return None
                return read_pipe(pipe, timeout=timeout)

            source = (
                'import os,socket; '
                f'gate=socket.create_connection({gate.getsockname()!r}, timeout=5); '
                "assert gate.recv(1) == b'x'; "
                "os.write(1, b'final guest error\\n'); raise SystemExit(23)")
            with patch.object(order1886.subprocess, 'Popen', side_effect=capture), \
                    patch.object(order1886.guest_log, 'read_pipe',
                                 side_effect=exit_during_empty_read):
                result = self.run_child(source)
            self.assertEqual(result['exit_code'], 23)
            self.assertIn(b'final guest error\n', self.log.read_bytes())


if __name__ == '__main__':
    unittest.main()
