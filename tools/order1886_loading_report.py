#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Extract bounded Issue #40 evidence from an isolated graphics-probe run.

Reads only run.json and native.log. Never reads or changes savedata or game files.
Review the output for personal paths before sharing it; it contains no save bytes.
"""
import argparse
from collections import deque
import json
from pathlib import Path


def collect(directory):
    directory = Path(directory)
    record = directory / 'run.json'
    if record.stat().st_size > 1024 * 1024:
        raise ValueError('run.json exceeds the diagnostic size limit')
    run = json.loads(record.read_text(encoding='utf-8'))
    result = {key: run[key] for key in ('runtime_sha256', 'image_sha256', 'game_metadata',
              'started_utc', 'settings', 'status', 'exit_code', 'runtime_exit_code',
              'timed_out', 'forced_stop', 'elapsed_seconds') if key in run}
    result['source_revision'] = run.get('build', {}).get('source_revision')
    result['source_dirty'] = run.get('build', {}).get('source_dirty')
    result['limits'] = ('Bounded excerpts, not a full trace. Missing records do not prove absence. '
                        'Frame-pointer candidates are not a certified unwind. No checkpoint repair '
                        'or campaign-completion claim. Review paths before sharing.')
    before = deque(maxlen=24)
    tail = deque(maxlen=24)
    diagnostics = []
    summaries = deque(maxlen=16)
    context = []
    after = 0
    first_seen = False
    with (directory / 'native.log').open('rb') as stream:
        while chunk := stream.readline(4096):
            text = chunk.decode('utf-8', errors='replace').rstrip('\r\n')[:512]
            text = text.replace(str(Path.home()), '~')
            tail.append(text)
            if not first_seen and 'Encountered an error:' in text:
                context = list(before) + [text]
                first_seen = True
                after = 24
            elif after:
                context.append(text)
                after -= 1
            before.append(text)
            if text.startswith(('SaveTrace:', 'LoadingTrace:')) and len(diagnostics) < 192:
                diagnostics.append(text)
            if '[guest-log: exact empty error;' in text:
                summaries.append(text)
    result.update(first_error_context=context, service_and_callsite_excerpts=diagnostics,
                  aggregation_summaries=list(summaries), final_log_excerpt=list(tail))
    return result


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--run-dir', type=Path, required=True, help='Graphics probe output directory')
    parser.add_argument('--output', type=Path, required=True, help='New JSON file outside game/savedata')
    args = parser.parse_args(argv)
    report = collect(args.run_dir)
    # Exclusive creation avoids replacing an earlier report or any existing user file.
    with args.output.open('x', encoding='utf-8') as stream:
        json.dump(report, stream, ensure_ascii=False, indent=2)
        stream.write('\n')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
