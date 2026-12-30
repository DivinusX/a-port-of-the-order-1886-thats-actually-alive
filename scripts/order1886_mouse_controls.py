# SPDX-License-Identifier: GPL-2.0-or-later
"""Shared launcher/F1 mouse preferences. runtime.ini is the only writable authority."""
import contextlib
import json
import math
import os
from pathlib import Path
import re
from struct import pack, unpack
import tempfile


SCHEMA = {}
for _line in Path(__file__).with_suffix('.def').read_text(encoding='utf-8').splitlines():
    if _line.startswith('MOUSE_CONTROL('):
        _, key, low, high, default, step, kind, reset = _line[14:-1].split(', ')
        SCHEMA[key] = (int(low), int(high), int(default), int(step), kind, reset == '1')
    elif _line.startswith('MOUSE_ADS_OVERRIDE('):
        ADS_MIN, ADS_MAX = map(float, _line[19:-1].split(', '))
LEGACY_KEYS = ('mouse_look', 'mouse_sensitivity', 'mouse_invert_y')


def default(key):
    _, _, value, _, kind, _ = SCHEMA[key]
    return bool(value) if kind == 'boolean' else value


def reset_patch():
    return {key: default(key) for key, spec in SCHEMA.items() if spec[5]}


def ini_lines(state):
    try:
        return (state / 'runtime.ini').read_bytes().splitlines(keepends=True)
    except FileNotFoundError:
        return []


def _key(line):
    name, sep, _ = line.partition(b'=')
    return name.rstrip(b' \t') if sep and not name.startswith(b'#') else b''


def update_ini(state, values, *, remove=(), preserve_mtime=False):
    """Merge owned keys atomically; preserve unknown lines byte-for-byte."""
    path = state / 'runtime.ini'
    try:
        with path.open('rb') as handle:
            old = os.fstat(handle.fileno())
            original = handle.read().splitlines(keepends=True)
    except FileNotFoundError:
        old, original = None, []
    replace = {key.encode('ascii') for key in (*values, *remove)}
    contents = b''.join(line for line in original if _key(line) not in replace)
    if contents and not contents.endswith((b'\n', b'\r')):
        contents += b'\n'
    contents += ''.join(f'{key}={int(value) if type(value) is bool else value}\n'
                        for key, value in values.items()).encode('utf-8')
    if old is not None and contents == b''.join(original):
        return
    state.mkdir(parents=True, exist_ok=True)
    temp = None
    try:
        with tempfile.NamedTemporaryFile(dir=state, prefix='.runtime-', delete=False) as file:
            temp = Path(file.name)
            file.write(contents)
            file.flush()
            os.fsync(file.fileno())
        if old and preserve_mtime:
            # Only F1/launch writes should participate in the older *graphics* import rule.
            os.utime(temp, ns=(old.st_atime_ns, old.st_mtime_ns))
        os.replace(temp, path)
    finally:
        if temp is not None:
            with contextlib.suppress(OSError):
                temp.unlink(missing_ok=True)


def _whole(text):
    if not re.fullmatch(rb'[ \t]*[+-]?[0-9]+[ \t]*', text):
        return None
    try:
        number = int(text)
    except ValueError:
        return None
    return number if -(1 << 63) <= number < 1 << 63 else None


def _normalize(key, value):
    low, high, _, _, kind, _ = SCHEMA[key]
    if value is None:
        return default(key)
    if kind == 'range':
        return min(max(value, low), high)
    if kind == 'boolean':
        return bool(value)
    return value if low <= value <= high else default(key)


def read(state, legacy=None):
    """Read current controls, migrating only the three pre-NM-5D launcher-only keys."""
    state = Path(state)
    if legacy is None:
        try:
            legacy = json.loads((state / 'settings.json').read_text(encoding='utf-8'))
        except (OSError, ValueError):
            legacy = {}
    if not isinstance(legacy, dict):
        legacy = {}
    values = {key: default(key) for key in SCHEMA}
    seen = set()
    for line in ini_lines(state):
        name, _, text = line.rstrip(b' \t\r\n').partition(b'=')
        key = name.decode('ascii', 'replace')
        if key not in SCHEMA:
            continue
        number = _whole(text)
        if key == 'native_mouse' and number not in (0, 1):
            continue  # both runtime readers ignore invalid mode lines
        seen.add(key)
        values[key] = _normalize(key, number)
    for key in LEGACY_KEYS:
        value = legacy.get(key)
        if key not in seen and (
                type(value) is int or (type(value) is bool and SCHEMA[key][4] == 'boolean')):
            values[key] = _normalize(key, value)
    return values


def launch_view(values, env):
    """Requested startup state, not an assertion that guest hooks installed."""
    mode = env.get('ORDER1886_NATIVE_MOUSE', '')
    native = mode in ('1', 'trace') if mode else bool(values.get('native_mouse', default('native_mouse')))
    ads_text = env.get('ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY', '')
    ads_override = None
    # Match strtod: no trailing blanks and no Python-only numeric separators.
    if re.fullmatch(r'[ \t\r\n\v\f]*[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?', ads_text, re.ASCII):
        ads = float(ads_text)
    elif re.fullmatch(r'[ \t\r\n\v\f]*[+-]?0[xX](?:[0-9a-fA-F]+(?:\.[0-9a-fA-F]*)?|\.[0-9a-fA-F]+)(?:[pP][+-]?\d+)?', ads_text, re.ASCII):
        try:
            ads = float.fromhex(ads_text)
        except OverflowError:
            ads = math.inf
    else:
        ads = math.nan
    if ADS_MIN <= ads <= ADS_MAX:
        ads_override = ads
    saved_ads = values.get('mouse_ads_sensitivity', default('mouse_ads_sensitivity'))
    ads = ads_override if ads_override is not None else saved_ads / 100
    # The runtime stores the applied scale as float before EffectiveAdsPercent rounds it.
    applied = unpack('f', pack('f', ads))[0]
    return {'requested': 'Native' if native else 'Legacy', 'mode_override': bool(mode),
            'measurement': mode == 'trace', 'ads_override': ads_override is not None,
            'ads_multiplier': ads, 'effective_ads_percent':
                math.floor(values.get('mouse_sensitivity', default('mouse_sensitivity')) * applied + .5)}


def observed_startup(requested, log):
    """Observe actual startup mode; older binaries or early failures remain unknown."""
    lines = log.splitlines()
    if any(line.startswith('Native mouse: EXPERIMENTAL camera adapter installed') for line in lines):
        effective = 'Native'
    elif any(line.startswith(('Native mouse: trace-only adapter installed', 'Native mouse: not installed (',
                              'Controls: mouse legacy requested')) for line in lines):
        effective = 'Legacy'
    else:
        effective = None
    return {'requested': requested, 'effective': effective}
