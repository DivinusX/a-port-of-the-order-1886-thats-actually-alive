# SPDX-License-Identifier: GPL-2.0-or-later
"""Bound only the verified empty guest diagnostic, after successful guest writes.

Everything else is binary passthrough. In particular CRLF, nonempty diagnostics,
caller/thread annotations and incomplete signatures are not normalized or filtered.
The pipe reader has no background thread, queue or dependency on child EOF: an
inherited pipe handle must not prevent the launcher from reaping its direct child.
"""
from __future__ import annotations

import datetime as dt
import os
import select
import time


EMPTY_ERROR = b'\nEncountered an error:\n:\n'
if os.name == 'nt':
    import ctypes
    import msvcrt
    from ctypes import wintypes

    _kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)
    _peek = _kernel32.PeekNamedPipe
    _peek.argtypes = [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD,
                      wintypes.LPVOID, ctypes.POINTER(wintypes.DWORD), wintypes.LPVOID]
    _peek.restype = wintypes.BOOL
READ_SIZE = 64 * 1024


class GuestLogAggregator:
    """Streaming exact-byte matcher with at most len(EMPTY_ERROR)-1 pending bytes.

    Keep four original occurrences. Summaries are limited to one per five
    monotonic seconds, plus a final exact total, regardless of input frequency.
    Neither timestamps nor byte decoding participate in matching.
    """

    def __init__(self, sink, *, clock=time.monotonic, wall_clock=None):
        self.sink = sink
        self.clock = clock
        self.wall_clock = wall_clock or (lambda: dt.datetime.now(dt.timezone.utc))
        self.pending = b''
        self.total = 0
        self.suppressed = 0
        self.first_utc = None
        self.first_monotonic = None
        self.last_monotonic = None
        self._last_summary_at = None
        self._reported = 0

    def _match(self):
        now = self.clock()
        self.total += 1
        self.last_monotonic = now
        if self.first_monotonic is None:
            self.first_monotonic = now
            self.first_utc = self.wall_clock().isoformat()
            self._last_summary_at = now
        if self.total <= 4:
            self.sink.write(EMPTY_ERROR)
        else:
            self.suppressed += 1
            if now - self._last_summary_at >= 5:
                self._summary(now)

    def _summary(self, now):
        if self.suppressed == self._reported:
            return
        message = (f'\n[guest-log: exact empty error; total={self.total}; '
                   f'suppressed={self.suppressed}; retained={min(self.total, 4)}; '
                   f'first_utc={self.first_utc}; '
                   f'first_monotonic={self.first_monotonic:.6f}; '
                   f'last_monotonic={self.last_monotonic:.6f}]\n')
        self.sink.write(message.encode('ascii'))
        self._reported = self.suppressed
        self._last_summary_at = now

    def write(self, data):
        if self.pending:
            data = self.pending + data
            self.pending = b''
        start = 0
        while True:
            found = data.find(EMPTY_ERROR, start)
            if found < 0:
                break
            if found > start:
                self.sink.write(data[start:found])
            self._match()
            start = found + len(EMPTY_ERROR)
        # Retain only a suffix that could become an exact signature next read.
        # A failed longer prefix must not hide the rest of the chunk or EOF tail.
        keep = min(len(EMPTY_ERROR) - 1, len(data) - start)
        while keep and not data.endswith(EMPTY_ERROR[:keep]):
            keep -= 1
        end = len(data) - keep
        if end > start:
            self.sink.write(data[start:end])
        self.pending = data[end:]
        self.sink.flush()

    def finish(self):
        if self.pending:
            self.sink.write(self.pending)
            self.pending = b''
        self._summary(self.clock())
        self.sink.flush()


def read_pipe(pipe, timeout=0.01):
    """Return available bytes, b'' at EOF, or None without blocking on a writer.

    select supports POSIX pipes, but Windows select only accepts sockets.
    PeekNamedPipe works on subprocess anonymous pipes on supported Windows
    Python versions without requiring Python 3.12's nonblocking pipe support.
    """
    if os.name == 'nt':
        available = wintypes.DWORD()
        if not _peek(msvcrt.get_osfhandle(pipe.fileno()), None, 0, None,
                     ctypes.byref(available), None):
            error = ctypes.get_last_error()
            if error in (109, 232):  # ERROR_BROKEN_PIPE / ERROR_NO_DATA
                return b''
            raise ctypes.WinError(error)
        if not available.value:
            if timeout:
                time.sleep(timeout)
            return None
        return os.read(pipe.fileno(), min(READ_SIZE, available.value))
    ready, _, _ = select.select([pipe], [], [], timeout)
    return os.read(pipe.fileno(), READ_SIZE) if ready else None
