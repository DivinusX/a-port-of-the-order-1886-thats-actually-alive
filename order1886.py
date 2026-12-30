#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""The Order: 1886 launch path using the repository's native PS4 loader.

Prepared images contain PS4 code; optional timing changes are hash-bound derived patches.
State and configuration belong to this title.
An import audit or a successful process exit is never treated as gameplay proof.
"""
from __future__ import annotations

import argparse
import contextlib
import datetime as dt
import functools
import hashlib
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import threading
import time
import uuid

ROOT = Path(__file__).resolve().parent
INSTALL_ROOT = Path(sys.executable).resolve().parent if getattr(sys, 'frozen', False) else ROOT
SCRIPTS = ROOT / 'scripts'
if str(SCRIPTS) not in sys.path:
    sys.path.insert(0, str(SCRIPTS))
import prepare
import link_modules
import save_backup
import order1886_frame_rate as timing
import order1886_display as display
import order1886_resolution as resolution
import order1886_post_effects as post_effects
import order1886_mods as mods
import order1886_input as inputs
from scripts import order1886_mouse_controls as mouse_controls
import order1886_patches as patch_catalogue
import order1886_editions as editions
import order1886_prompts as prompts
import order1886_guest_log as guest_log

TITLE_ID = editions.VERIFIED_TITLE_ID  # the default folder name; every edition is accepted
RUNTIME_ABI = 'order1886-native-1'
SHADER_CACHE_ABI = 'native-ps4-v1'
# OrbisSystemParamLanguage: pt is Brazilian Portuguese; zh is Simplified Chinese.
SYSTEM_LANGUAGES = {'en': 1, 'ru': 8, 'ar': 21, 'es': 3, 'pt': 17, 'fr': 2,
                    'de': 4, 'it': 5, 'pl': 16, 'tr': 19, 'zh': 11, 'ja': 0, 'ko': 9}
REQUIRED_FILES = ('eboot.bin', 'sce_sys/param.sfo', 'sce_module/libc.prx', 'sce_module/libSceFios2.prx')


def emit_status(message, *, error=False, fallback=None):
    """A detached console must not replace the runtime's result or its diagnostics."""
    primary, secondary = ('stderr', 'stdout') if error else ('stdout', 'stderr')
    failed = False
    for name in (primary, secondary):
        stream = getattr(sys, name)
        if stream is None:
            failed = True
            continue
        try:
            print(message, file=stream, flush=True)
            if not failed:
                return
            break
        except (OSError, ValueError):
            # Retire the dead stream so Python's final flush cannot change exit 0/23 to 120.
            failed = True
            for other in ('stdout', 'stderr'):
                if getattr(sys, other) is stream:
                    setattr(sys, other, None)
            if hasattr(stream, 'close'):
                try:
                    stream.close()
                except (OSError, ValueError):
                    pass
    if failed and fallback is not None:
        if hasattr(fallback, 'write'):
            fallback.write(message + '\n')
            fallback.flush()
        else:
            path = Path(fallback)
            path.parent.mkdir(parents=True, exist_ok=True)
            with path.open('a', encoding='utf-8') as log:
                log.write(message + '\n')


def default_game_dir():
    relative = Path('ShadPs4Plus-PkgExtractor-1.1-windows') / TITLE_ID
    bases = (INSTALL_ROOT, INSTALL_ROOT.parent, INSTALL_ROOT.parent.parent)
    for base in bases:
        candidate = base / relative
        try:
            inspect_game(candidate)
        except (OSError, ValueError):
            continue
        return candidate
    # Without the launcher window (Linux without WebKitGTK, #114) nothing picks a folder, so a
    # game folder of any edition and any name in or beside the installation is used.
    for base in bases[:2]:
        if base == base.parent:  # never scan a drive or filesystem root
            break
        try:
            folders = sorted(base.iterdir())
        except OSError:
            continue
        for folder in folders:
            try:
                found = (folder / 'eboot.bin').is_file()
            except OSError:  # a folder this user may not read
                continue
            if found:
                try:
                    inspect_game(folder)
                except (OSError, ValueError):
                    continue
                return folder
    return INSTALL_ROOT / relative


def inspect_game(game):
    game = Path(game).expanduser().resolve()
    selection = f'Selected game directory "{game}"'
    recovery = 'Select your extracted base game or a complete, compatible merged base-game/update installation.'
    sfo = game / 'sce_sys/param.sfo'
    if not sfo.is_file() or not sfo.stat().st_size:
        raise ValueError(f'Missing or empty game file: {sfo}. {recovery}')
    try:
        metadata = prepare.load_sfo(sfo)
    except (OSError, ValueError) as error:
        raise ValueError(f'{selection}: unreadable or malformed sce_sys/param.sfo: {error}. {recovery}') from error
    category = metadata.get('CATEGORY')
    if category == 'ac':
        raise ValueError(f'{selection} contains DLC metadata (CATEGORY ac, TITLE {metadata.get("TITLE")!r}, '
                         f'TITLE_ID {metadata.get("TITLE_ID", "missing")}) instead of valid base-game metadata. '
                         'Select your extracted base game directory and configure DLC separately. '
                         'Do not overwrite param.sfo to change its identity.')
    if not editions.supported(metadata.get('TITLE_ID')):
        raise ValueError(f'{selection}: Expected The Order: 1886 ({", ".join(editions.TITLE_IDS)}), '
                         f'found {metadata.get("TITLE_ID", "unknown title")} (TITLE_ID). {recovery}')
    if category not in ('gd', 'gp'):
        raise ValueError(f'{selection}: cannot establish base-game content identity: '
                         f'CATEGORY is {category!r}, expected application gd or update gp metadata. '
                         f'{recovery} Do not replace or edit the original metadata.')
    if not isinstance(metadata.get('TITLE'), str) or not metadata['TITLE'].strip():
        raise ValueError(f'{selection}: missing or invalid TITLE in sce_sys/param.sfo. {recovery}')
    for field in ('APP_VER', 'VERSION'):
        if field in metadata and (not isinstance(metadata[field], str)
                                  or not re.fullmatch(r'[0-9]{2}\.[0-9]{2}', metadata[field])):
            raise ValueError(f'{selection}: inconsistent {field} {metadata[field]!r} in '
                             f'sce_sys/param.sfo; expected a version such as 01.00. {recovery}')
    if category == 'gp' and 'APP_VER' not in metadata:
        raise ValueError(f'{selection}: update metadata (CATEGORY gp) has no APP_VER; '
                         f'the merged installation identity is ambiguous. {recovery}')
    if 'CONTENT_ID' in metadata:
        content = metadata['CONTENT_ID']
        identity = (re.fullmatch(r'[A-Z]{2}[0-9]{4}-(CUSA[0-9]{5})_[0-9]{2}-[A-Z0-9_]{16}', content)
                    if isinstance(content, str) else None)
        if identity is None or identity[1] != metadata['TITLE_ID']:
            raise ValueError(f'{selection}: inconsistent CONTENT_ID {content!r} and '
                             f'TITLE_ID {metadata["TITLE_ID"]!r} in sce_sys/param.sfo. {recovery}')
    missing = [name for name in REQUIRED_FILES if name != 'sce_sys/param.sfo'
               and (not (game / name).is_file() or not (game / name).stat().st_size)]
    if not (game / '_data').is_dir() or not (game / 'archivemap.bin').is_file():
        missing.append('_data and archivemap.bin')
    elif not (game / 'archivemap.bin').stat().st_size:
        missing.append('archivemap.bin')
    if missing:
        kind = 'update-only or incomplete merged installation' if category == 'gp' else 'incomplete base game'
        raise ValueError(f'Missing or empty game file: {game / missing[0]}. '
                         f'{selection}: game content is incomplete ({kind}, CATEGORY {category}); required: {", ".join(missing)}. '
                         f'{recovery}')
    return metadata


def find_runtime_path(explicit=None):
    """Locate the selected executable; identity verification belongs to find_runtime."""
    if explicit:
        path = Path(explicit).expanduser().resolve()
        if not path.is_file():
            raise ValueError(f'Runtime executable not found: {path}')
        return path
    name = 'order1886-runtime.exe' if os.name == 'nt' else 'order1886-runtime'
    bases = (INSTALL_ROOT,) if getattr(sys, 'frozen', False) else tuple(dict.fromkeys((INSTALL_ROOT, ROOT)))
    candidates = [base / folder / name for base in bases
                  for folder in ('bin', 'out')]
    for candidate in candidates:
        if candidate.is_file():
            return candidate.resolve()
    return None


def find_runtime(explicit=None):
    path = find_runtime_path(explicit)
    if path is None:
        return None
    build = runtime_identity(path)['build']
    if not build or build.get('game_profile') != 'order1886' or build.get('runtime_abi') != RUNTIME_ABI:
        raise ValueError(f'{path.name} is not a verified Order runtime: {runtime_rejection(path, build)} '
                         "Clear System > Runtime executable to use the installation's runtime.")
    return path


def runtime_rejection(path, build):
    """Why find_runtime refused path, in words a player can act on."""
    if path.stem.lower().startswith('order1886-worker'):
        return "it is the launcher's helper program, not the game runtime (order1886-runtime.exe)."
    sidecar = path.with_name('runtime-build.json')
    if not sidecar.is_file():
        return f'{sidecar.name} is missing beside it; the runtime and its build record must stay together.'
    if not build:
        return f'it does not match the {sidecar.name} beside it (files from different builds or a modified file); reinstall the package.'
    return f'it was built for {build.get("game_profile")!r} / {build.get("runtime_abi")!r}, not this launcher ({RUNTIME_ABI}).'


def sha256(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


@functools.lru_cache(maxsize=4)
def _runtime_sha256(path, size, mtime_ns, file_id):
    return sha256(path)


def _shader_cache_abi(runtime):
    """Bind persistent shader data to the binaries that can emit it."""
    binaries = [runtime]
    if os.name != 'nt':
        # Linux packages launch a shell wrapper; the ELF and GPU library can
        # change without the wrapper (or its receipt hash) changing.
        elf = runtime.with_suffix('.bin')
        binaries = [elf if elf.is_file() else runtime]
        gpu = runtime.parent / 'gpu' / 'libps4gpu.so'
        if gpu.is_file():
            binaries.append(gpu)
    digest = hashlib.sha256()
    for path in binaries:
        status = path.stat()
        digest.update(bytes.fromhex(_runtime_sha256(
            str(path), status.st_size, status.st_mtime_ns, status.st_ino)))
    return f'{SHADER_CACHE_ABI}-{digest.hexdigest()[:24]}'


def runtime_identity(runtime):
    runtime = Path(runtime).resolve()
    # The launcher polls state.get, which identifies the 129 MB runtime each time;
    # rehash only when the file is replaced or rewritten.
    status = runtime.stat()
    digest = _runtime_sha256(str(runtime), status.st_size, status.st_mtime_ns, status.st_ino)
    try:
        build = json.loads(runtime.with_name('runtime-build.json').read_text(encoding='utf-8'))
        if not isinstance(build, dict) or build.get('runtime_sha256') != digest:
            build = None
    except (OSError, ValueError):
        build = None
    return {'runtime': str(runtime), 'runtime_sha256': digest, 'build': build}


def failure_detail(log_text, limit=5):
    """The lines that say why the GPU library stopped, for the launcher and last-run.json.

    The runtime's own STOP line only says "see GPU log above", and players paste the launcher
    output, not the boot log (issue #18). Returns the last assertion with the message that
    follows it, or the last host fault with its first frames; [] when neither is present.
    """
    lines = log_text.splitlines()
    for index in range(len(lines) - 1, -1, -1):
        if 'Assertion Failed' in lines[index]:
            detail = [lines[index]]
            for follow in lines[index + 1:index + 4]:
                if follow.startswith('STOP:') or not follow.strip():
                    break
                detail.append(follow)
            # The driver often explains a lost device on the line before (radv: "context is lost").
            if index and any(name in lines[index - 1].lower() for name in ('radv', 'amdgpu', 'nvidia')):
                detail.insert(0, lines[index - 1])
            return [line.strip()[:300] for line in detail[:limit]]
        if lines[index].startswith('Host fault'):
            frames = [line for line in lines[index + 1:index + 12] if line.lstrip().startswith('#')]
            return [line.strip()[:300] for line in ([lines[index]] + frames)[:limit]]
    return []


def write_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_suffix(path.suffix + '.tmp')
    temporary.write_text(json.dumps(value, indent=2, ensure_ascii=False) + '\n', encoding='utf-8')
    temporary.replace(path)


def prepare_game(game, out, frame_rate=30, aspect_ratio='original', patches=(), disabled_effects=(),
                 render_width=resolution.NATIVE_WIDTH):
    game, out = Path(game).resolve(), Path(out).resolve()
    metadata = inspect_game(game)
    # Prevent accidental writes to the extracted game, even with custom CLI arguments.
    if out == game or game in out.parents:
        raise ValueError('Prepared images must be stored outside the game folder.')
    # Refuse an unusable selection before any work: a recipe is bound to this build.
    selected_patches = patch_catalogue.select(patches, metadata)
    language_profile = patch_catalogue.language_profile(metadata)
    profile = timing.validate_source(game / 'eboot.bin', frame_rate, metadata)
    display_profile = display.validate_source(game / 'eboot.bin', aspect_ratio, metadata)
    effects_profile = post_effects.validate_source(game / 'eboot.bin', disabled_effects, metadata)
    resolution_profile = resolution.validate_source(game / 'eboot.bin', render_width, metadata, aspect_ratio)
    fingerprint = {name: sha256(game / name) for name in REQUIRED_FILES}
    for name in ('prepare.py', 'link_modules.py', 'link_libc.py', 'order1886_frame_rate.py', 'order1886_display.py',
                 'order1886_post_effects.py', 'order1886_editions.py', 'order1886_resolution.py'):
        fingerprint['tool/' + name] = sha256(SCRIPTS / name)
    fingerprint.update(frame_rate=profile['engine_fps'], host_fps_limit=profile['host_fps_limit'],
                       frame_rate_recipe_sha256=profile['recipe_sha256'], runtime_abi=RUNTIME_ABI,
                       preparation_schema=3, aspect_ratio=aspect_ratio,
                       display_recipe_sha256=display_profile['recipe_sha256'],
                       disabled_effects=effects_profile['disabled'],
                       post_effects_recipe_sha256=effects_profile['recipe_sha256'],
                       resolution_recipe_sha256=resolution_profile['recipe_sha256'],
                       patches=patch_catalogue.patch_fingerprint(selected_patches),
                       language_recipe_sha256=language_profile['recipe_sha256'],
                       qte_mash_recipe_sha256=patch_catalogue.recipe_sha256(patch_catalogue.QTE_MASH))
    manifest = out / 'prepared.json'
    try:
        previous = json.loads(manifest.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        previous = {}
    image = out / 'boot-linked.bin'
    if (previous.get('inputs') == fingerprint and previous.get('game') == str(game)
            and image.is_file() and previous.get('image_sha256') == sha256(image)
            and (frame_rate == 30 or previous.get('frame_rate_profile', {}).get('applied') is True)
            and (aspect_ratio == 'original' or previous.get('display_profile', {}).get('applied') is True)
            and (not effects_profile['disabled'] or previous.get('post_effects_profile', {}).get('applied') is True)
            and (render_width == resolution.NATIVE_WIDTH
                 or previous.get('resolution_profile', {}).get('applied') is True)):
        emit_status('Prepared image verified; reusing cached image.', fallback=out.parent / 'logs/backend.log')
        return previous
    out.mkdir(parents=True, exist_ok=True)
    # Invalidate before writing, so interrupted preparation cannot reuse a partial image.
    manifest.unlink(missing_ok=True)
    prepare.prepare(game, out)
    profile = timing.apply_prepared(out / 'boot.bin', profile)
    display_profile = display.apply_prepared(out / 'boot.bin', display_profile)
    effects_profile = post_effects.apply_prepared(out / 'boot.bin', effects_profile)
    resolution_profile = resolution.apply_prepared(out / 'boot.bin', resolution_profile)
    # Catalogued recipes edit the derived image, never the guest executable; the fingerprint
    # already binds that image to the eboot.bin hash it was produced from.
    applied_patches = patch_catalogue.apply_to_prepared(out / 'boot.bin', selected_patches, metadata)
    # The game language reaches the executable unfiltered (SKU 0 jump-table entry); best effort.
    language_profile = patch_catalogue.apply_language(out / 'boot.bin', language_profile, metadata)
    # Prepare even at 30 FPS: the F1 menu can raise the frame rate without relaunching.
    qte_mash_profile = patch_catalogue.apply_qte_mash(out / 'boot.bin', metadata)
    link_modules.link(game, out)
    result = {'game': str(game), 'title_id': metadata['TITLE_ID'], 'inputs': fingerprint,
              'frame_rate_profile': profile,
              'display_profile': display_profile,
              'post_effects_profile': effects_profile,
              'resolution_profile': resolution_profile,
              'catalogue_patches': applied_patches,
              'language_profile': language_profile,
              'qte_mash_profile': qte_mash_profile,
              'image_sha256': sha256(image), 'status': 'prepared; gameplay unverified'}
    write_json(manifest, result)
    return result


def validate_readback_policy(runtime, policy):
    if policy not in ('relaxed', 'selective', 'precise'):
        raise ValueError('GPU readback policy must be relaxed, selective or precise')
    if policy in ('selective', 'precise'):
        build = runtime_identity(runtime)['build'] or {}
        policies = build.get('readback_policies', [])
        if not isinstance(policies, list) or policy not in policies:
            raise ValueError(f'{policy.title()} readbacks require a matching native runtime build declaring {policy} support. Rebuild or select a newer runtime.')


def validate_performance_capture(runtime, enabled):
    if type(enabled) not in (bool, int) or enabled not in (False, True):
        raise ValueError('Performance recording must be on or off')
    if enabled and (runtime_identity(runtime).get('build') or {}).get('performance_capture') is not True:
        raise ValueError('Performance recording requires a matching native runtime declaring capture support. Rebuild or select a newer runtime.')


def validate_htile_control(runtime, enabled):
    if type(enabled) not in (bool, int) or enabled not in (False, True):
        raise ValueError('HTILE control must be on or off')
    if enabled and (runtime_identity(runtime).get('build') or {}).get('htile_control') is not True:
        raise ValueError('HTILE control requires a matching native runtime declaring it. Rebuild or select a newer runtime.')


# Live runtime switches. The runtime re-reads the decimal mask in the file named by
# ORDER1886_TOGGLE_FILE every 250 ms (src/runtime_memory.c) and switches off the
# optimization each set bit names (gpu/shim/ps4_toggles.h). Only bits the Order renderer
# still acts on are offered here: SceneHalfRes and the TAA bits are declared in that
# header but read nowhere, and SceneMipBias only scales TemporalUpscaler::SceneMipBias(),
# which the Order baseline returns as 0 (order1886_render_baseline.h). Delivering those
# would offer a control nothing honours.
EFFECT_TOGGLES = {
    # Player setting: (mask bit the runtime reads, label used in refusals). The enum mixes
    # the two spellings, so take the values from it rather than from a bit index:
    # ThreadedRecording is 16 (1 << 4) and UpdateImageFastPath is 1 << 30.
    'synchronous_recording': (1 << 4, 'Synchronous command recording'),  # Ps4Toggle::ThreadedRecording
    'texture_update_locking': (1 << 30, 'Locked texture update checks'),  # Ps4Toggle::UpdateImageFastPath
}
EFFECT_TOGGLE_FILE = 'effect-toggles.txt'


def validate_effect_toggle_support(runtime):
    """The selected runtime must declare that it reads the live toggle file it is given."""
    if (runtime_identity(runtime).get('build') or {}).get('effect_toggles') is not True:
        raise ValueError('Effect toggles require a matching native runtime declaring the live '
                         'toggle file. Rebuild or select a newer runtime.')


def validate_effect_toggles(runtime, toggles):
    """Refuse anything but real booleans, and refuse enabling on an undeclaring runtime."""
    if not isinstance(toggles, dict) or set(toggles) - set(EFFECT_TOGGLES):
        raise ValueError('Unknown effect toggle')
    mask = 0
    for name, (bit, label) in EFFECT_TOGGLES.items():
        value = toggles.get(name, False)
        if type(value) is not bool:
            raise ValueError(f'{label} must be on or off')
        if value:
            mask |= bit
    if mask:
        validate_effect_toggle_support(runtime)
    return mask


def effect_toggle_mask(runtime, settings):
    """Resolve the requested switches to the runtime's own mask."""
    return validate_effect_toggles(runtime, {name: settings.get(name, False)
                                             for name in EFFECT_TOGGLES})


def effect_toggle_environment(user, mask):
    """Deliver the mask through the file the runtime already re-reads, and nothing else."""
    path = Path(user) / EFFECT_TOGGLE_FILE
    if not mask:
        # An all-off launch is the existing launch path: no file, so no watcher starts.
        path.unlink(missing_ok=True)
        return {}
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(f'{mask}\n', encoding='utf-8')
    return {'ORDER1886_TOGGLE_FILE': str(path)}


def validate_in_game_menu(enabled):
    """The in-game menu stays opt-in: it is unqualified for gameplay on this title."""
    if type(enabled) is not bool:
        raise ValueError('The in-game menu must be on or off')
    return enabled


FPS_CAP_RANGE = (30, 240)


def validate_fps_cap(settings):
    """Presentation cap only: it can throttle the present thread, never the engine."""
    value = settings.get('fps_cap', 120)
    if type(value) is not int or not FPS_CAP_RANGE[0] <= value <= FPS_CAP_RANGE[1]:
        raise ValueError('Presentation frame cap must be a whole number from 30 to 240')
    return value


def timing_profile(settings):
    """Resolve engine rate, presentation cadence, host cap and VSync for diagnostics."""
    engine = timing.validate_frame_rate(settings.get('frame_rate', 30))
    cap = validate_fps_cap(settings)
    # The cap only ever throttles: the engine rate wins while it is the lower value,
    # so the shipped default of 120 leaves pacing exactly as it was.
    limit = cap if engine == 0 else min(engine, cap)
    return {'engine_fps': engine, 'fps_cap': cap, 'fps_limit': limit,
            'vblank_hz': 60, 'vsync': bool(settings.get('vsync', True))}


# Diagnostic switches that change no game behaviour; everything else ORDER1886_* is
# set from the player's settings only.
DIAGNOSTIC_ENVIRONMENT = frozenset({'ORDER1886_DIAG_RESOURCE_SHARPS', 'ORDER1886_FATAL_DUMP', 'ORDER1886_TRACE', 'ORDER1886_PAD_FILE',
                                    'ORDER1886_GPU_LOG', 'ORDER1886_PERF_DIAG',
                                    # Issue #40: bounded save/dialog/callsite evidence, explicit opt-in.
                                    'ORDER1886_DIAG_SAVE',
                                    'ORDER1886_NATIVE_MOUSE', 'ORDER1886_NATIVE_MOUSE_ADS_SENSITIVITY',
                                    # Issue #79 A/B check: replay cached SRT-fallback shader variants.
                                    'ORDER1886_REPLAY_SRT_FALLBACK',
                                    # PROJECT CLARITY Phase I (NbN) independent rollback switches (default ON in runtime).
                                    'ORDER1886_VS1077_PER_INVOCATION',
                                    'ORDER1886_VS5C48_PER_INVOCATION',
                                    # Phase II (NbN): exact UNORM 4x8 decode, same convention.
                                    'ORDER1886_UNORM8_DECODE_N1'})


def runtime_process_environment(runtime, inherited=None):
    runtime = Path(runtime).resolve()
    source = os.environ if inherited is None else inherited
    env = {k: v for k, v in source.items()
           if not k.upper().startswith('ORDER1886_') or k in DIAGNOSTIC_ENVIRONMENT}
    env['PATH'] = str(runtime.parent) + os.pathsep + env.get('PATH', '')
    if os.name != 'nt' and getattr(sys, 'frozen', False):
        # PyInstaller points LD_LIBRARY_PATH at the worker's own _internal/ folder, and every child
        # inherits it. LD_LIBRARY_PATH beats RUNPATH, so the runtime would load the worker's copies
        # of any library both carry, and the runtime wrapper's /bin/sh would load the worker's
        # libreadline/libtinfo instead of the system's (bash 5.3 on a package built with readline
        # 8.2: "symbol lookup error: rl_print_keybinding", exit 127). Hand the children the
        # environment the player started the launcher with.
        bundle = getattr(sys, '_MEIPASS', None)
        if 'LD_LIBRARY_PATH_ORIG' in source:
            env['LD_LIBRARY_PATH'] = source['LD_LIBRARY_PATH_ORIG']
        elif bundle:
            kept = [p for p in env.get('LD_LIBRARY_PATH', '').split(os.pathsep) if p and p != bundle]
            env['LD_LIBRARY_PATH'] = os.pathsep.join(kept)
        if not env.get('LD_LIBRARY_PATH'):
            env.pop('LD_LIBRARY_PATH', None)
        env.pop('LD_LIBRARY_PATH_ORIG', None)
    if os.name == 'nt' and not getattr(sys, 'frozen', False) and ROOT / 'out' in runtime.parents:
        dependencies = Path(source.get('MSYS2_ROOT', r'C:\msys64')) / 'clang64' / 'bin'
        if dependencies.is_dir():
            env['PATH'] = str(runtime.parent) + os.pathsep + str(dependencies) + os.pathsep + source.get('PATH', '')
    return env


def input_catalog(runtime, inherited=None):
    if (runtime_identity(runtime).get('build') or {}).get('input_remapping') is not True:
        raise ValueError('Custom bindings require a matching native runtime declaring input remapping support.')
    source = os.environ if inherited is None else inherited
    explicit_gpu_user_dir = source.get('ORDER1886_GPU_USER_DIR')
    env = runtime_process_environment(runtime, source)
    if explicit_gpu_user_dir:
        # runtime_process_environment strips ORDER1886_* keys; honor an explicit caller override here.
        env['ORDER1886_GPU_USER_DIR'] = explicit_gpu_user_dir
        return inputs.read_catalog(runtime, env)
    if sys.platform != 'linux' and env.get('RECOMPLAUNCHER') != '1':
        return inputs.read_catalog(runtime, env)
    # The runtime makes its GPU user folders before main, also for this list, which uses none of them.
    # Without a folder of their own they land in ~/.local/share/shadPS4 on Linux (path_util.cpp).
    with tempfile.TemporaryDirectory(prefix='order1886-inputs-', ignore_cleanup_errors=True) as folder:
        env['ORDER1886_GPU_USER_DIR'] = folder
        return inputs.read_catalog(runtime, env)


def validate_input_settings(runtime, settings, inherited=None):
    maps = {kind: settings.get(kind + '_bindings', {}) for kind in ('keyboard', 'controller')}
    for kind, mapping in maps.items():
        inputs.validate(mapping, kind)
    if any(maps.values()) and runtime is None:
        raise ValueError('Select a verified native runtime before using custom bindings.')
    catalog = input_catalog(runtime, inherited) if any(maps.values()) else None
    return {('ORDER1886_KEY_MAP' if kind == 'keyboard' else 'ORDER1886_PAD_MAP'):
            inputs.encode(mapping, kind, catalog) for kind, mapping in maps.items()}


def runtime_environment(runtime, user, settings=None, inherited=None):
    runtime, user = Path(runtime).resolve(), Path(user).resolve()
    settings = settings or {}
    readbacks = settings.get('readbacks', 'relaxed')
    validate_readback_policy(runtime, readbacks)
    capture = settings.get('performance_capture', False)
    validate_performance_capture(runtime, capture)
    # The CLI flag is how the launcher setting reaches the backend; either spelling works.
    # An explicit setting wins, so an invalid value still raises; the CLI flag is the
    # fallback spelling the launcher uses.
    htile = settings['htile_unqualified'] if 'htile_unqualified' in settings \
        else settings.get('htile', False)
    validate_htile_control(runtime, htile)
    effect_mask = effect_toggle_mask(runtime, settings)
    # --in-game-menu uses the same dest as the launcher setting, so either source works.
    in_game_menu = validate_in_game_menu(settings.get('in_game_menu', False))
    system_language = settings.get('system_language', 1)
    if type(system_language) is not int or not 0 <= system_language <= 29:
        raise ValueError('System language must be an integer from 0 to 29')
    profile = timing_profile(settings)
    graphics = graphics_settings(settings)
    env = runtime_process_environment(runtime, inherited)
    env.update({
        'ORDER1886_CONFIG': str(user / 'runtime.ini'), 'ORDER1886_USER_DIR': str(user),
        'ORDER1886_GAME_PROFILE': 'order1886',
        'ORDER1886_LANGUAGE': str(system_language),
        'ORDER1886_READBACKS': str({'relaxed': 1, 'selective': 3, 'precise': 2}[readbacks]),
        # Off by default: the HTILE adaptation is unqualified for gameplay, visuals
        # and frame cost, so a player can keep it out of the launch path.
        'ORDER1886_HTILE': '1' if htile else '0',
        # Reuse validated cached pipelines before playback rather than compiling during it,
        # unless the player opted in to warming them up while the game runs.
        'ORDER1886_PIPELINE_BINARIES': '0',
        'ORDER1886_BACKGROUND_WARMUP': '1' if graphics['background_warmup'] else '0',
        'ORDER1886_PARALLEL_WARMUP': '1' if graphics['parallel_warmup'] else '0',
        'ORDER1886_DEFERRED_READBACK': '1' if graphics['speculative_readbacks'] else '0',
        'ORDER1886_NATIVE_FRAME_PACING': '1' if graphics['native_frame_pacing'] else '0',
        'ORDER1886_WAKE': '1' if graphics['native_thread_sync'] else '0',
        'ORDER1886_COMPUTE_PIPE': '1' if graphics['compute_pipe'] else '0',
        'ORDER1886_FORGE_RENDERER': '1' if graphics['forge_renderer'] else '0',
        # Keep unverified speculative SRT work off the normal Order launch path.
        'ORDER1886_PREP_WORKERS': '0',
        # Opt-in: the in-game menu and the settings it edits live are unqualified.
        'ORDER1886_SETTINGS_MENU': '1' if in_game_menu else '0',
        'ORDER1886_STREAM_MEMORY': 'cached', 'PYTHONIOENCODING': 'utf-8',
    })
    # Issue #71: the Enhanced replay setting reaches the runtime through the existing policy
    # switch. A value the player set in the launcher's own environment wins, so a deliberate
    # diagnostic override is never silently replaced by the persisted setting.
    if 'ORDER1886_REPLAY_SRT_FALLBACK' not in (os.environ if inherited is None else inherited):
        env['ORDER1886_REPLAY_SRT_FALLBACK'] = '1' if settings.get(
            'replay_srt_fallback', GRAPHICS_DEFAULTS['replay_srt_fallback']) else '0'
    # A build with different renderer code must never replay another build's
    # persistent shader data. Keep older build caches available for rollback.
    cache_abi = SHADER_CACHE_ABI
    try:
        import order1886_cache as shader_cache
        cache_abi = _shader_cache_abi(runtime)
        shader_cache.prepare_cache_for_launch(user, INSTALL_ROOT, abi=cache_abi)
    except (OSError, ValueError) as error:
        env['ORDER1886_PIPELINE_CACHE'] = '0'
        print(f'order1886: shader cache disabled for this launch: {error}')
    env['ORDER1886_GPU_USER_DIR'] = str(user / 'gpu' / cache_abi)
    render_width = resolution.validate_width(prepared_width(settings))
    if render_width != resolution.NATIVE_WIDTH:
        # The render-target stack and the GPU heap that holds it grow with the frame.
        env['ORDER1886_DMEM_MB'] = str(resolution.dmem_mb(render_width, settings.get('aspect_ratio', 'original')))
    if profile['fps_limit'] is not None:
        env['ORDER1886_FPS_LIMIT'] = str(profile['fps_limit'])
    env['ORDER1886_VBLANK_HZ'] = str(profile['vblank_hz'])
    # Off by default: the runtime keeps running the paths it already runs, and an
    # all-off launch sets no toggle file at all.
    env.update(effect_toggle_environment(user, effect_mask))
    env.update(validate_input_settings(runtime, settings, inherited))
    # Speakers: only an explicit layout overrides the device's own (inherited values were stripped).
    speakers = SPEAKER_LAYOUTS[speaker_layout(settings.get('speaker_layout', 'auto'))]
    if speakers is not None:
        env['ORDER1886_AUDIO_SPEAKERS'] = str(speakers)
    icon = user / 'window_icon.bmp'
    if icon.is_file():
        env['ORDER1886_WINDOW_ICON'] = str(icon)
    emblem = user / 'menu_emblem.png'  # F1 header, cut from the player's own icon0 at launch
    if emblem.is_file():
        env['ORDER1886_MENU_EMBLEM'] = str(emblem)
    if capture:
        env['ORDER1886_FRAME_STATS'] = '1'
        env['ORDER1886_FRAME_TRACE'] = str(user / 'logs' / f'performance-{uuid.uuid4().hex}.csv')
    return env


# Launcher "Upscaling" choices the backend honours: Linear or FSR 1 presentation, or a temporal
# provider (FSR 3.1, FSR 4, DLSS) in place of the game's temporal resolve followed by FSR 1
# presentation.
TEMPORAL_PROVIDERS = ('fsr3', 'fsr4', 'dlss')
PRESENTATION_FILTERS = ('linear', 'fsr1', 'fsr3', 'fsr4', 'dlss')
# Temporal super resolution (docs/tsr/): output size / render size per quality mode, the ratios both
# SDKs use. native keeps the provider at the render size without camera jitter (v0.2.86);
# native_aa adds the jitter. Only these providers are qualified for it.
UPSCALE_RATIOS = {'native_aa': 1.0, 'quality': 1.5, 'balanced': 1.7, 'performance': 2.0,
                  'ultra_performance': 3.0}
UPSCALE_PRESETS = ('native', *UPSCALE_RATIOS)
SUPER_RESOLUTION_PROVIDERS = ('fsr3', 'dlss')


def display_width():
    """Width of the primary display in pixels, or None when it is not known (Linux)."""
    if sys.platform != 'win32':
        return None
    import ctypes
    device = ctypes.windll.gdi32.CreateDCW('DISPLAY', None, None, None)
    if not device:
        return None
    try:
        return ctypes.windll.gdi32.GetDeviceCaps(device, 118) or None  # DESKTOPHORZRES, unscaled
    finally:
        ctypes.windll.gdi32.DeleteDC(device)


def display_adapters():
    """Names of the installed display adapters (Windows), or an empty list."""
    if sys.platform != 'win32':
        return []
    import winreg
    names = []
    # shortcut: a removed card's driver entry still counts; the runtime then falls back and logs it.
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r'SYSTEM\CurrentControlSet\Control\Class'
                        r'\{4d36e968-e325-11ce-bfc1-08002be10318}') as parent:
        for index in range(winreg.QueryInfoKey(parent)[0]):
            try:
                with winreg.OpenKey(parent, winreg.EnumKey(parent, index)) as key:
                    names.append(str(winreg.QueryValueEx(key, 'DriverDesc')[0]))
            except OSError:
                continue
    return names


def super_resolution_refusal(provider):
    """Why this PC cannot run super resolution with provider, or an empty string.

    Without the provider the game would show its small scene stretched, so the mode is not applied.
    """
    if sys.platform != 'win32':
        return 'DLSS is only available on Windows.' if provider == 'dlss' else ''
    try:
        names = display_adapters()
    except OSError:
        return ''
    if provider == 'dlss' and names and not any('RTX' in name.upper() for name in names):
        return 'DLSS needs an NVIDIA GeForce RTX GPU.'
    text = ' '.join(names).upper()  # virtual adapters (remote desktop, VR) are listed too
    if ('AMD' in text or 'RADEON' in text) and 'NVIDIA' not in text and 'INTEL' not in text:
        return "The runtime cannot give FSR the scene on AMD's Windows driver yet."
    return ''


def super_resolution(settings):
    """(render width, output width) for this launch; output width 0 is off.

    A quality mode sets the render width itself, from the output resolution. The game cannot render
    below resolution.MIN_WIDTH, so at a small output the modes meet there.
    """
    preset = settings.get('upscale_preset', 'native')
    width = settings.get('render_width', resolution.NATIVE_WIDTH)
    if preset not in UPSCALE_PRESETS:
        raise ValueError(f'Invalid upscaler quality: {preset!r}')
    if preset == 'native' or settings.get('presentation_filter', 'fsr1') not in SUPER_RESOLUTION_PROVIDERS:
        return width, 0
    if super_resolution_refusal(settings['presentation_filter']):
        return width, 0
    if preset == 'native_aa':
        return width, width
    output = settings.get('output_resolution', 'automatic')
    wanted = int(output.split('x')[0]) if output != 'automatic' else display_width() or resolution.NATIVE_WIDTH
    wanted = min(max(wanted, resolution.MIN_WIDTH), 3840)
    return max(resolution.MIN_WIDTH, round(wanted / UPSCALE_RATIOS[preset] / 16) * 16), wanted


def prepared_width(settings):
    """The width the game is prepared for: the largest the in-game menu can switch to without a
    restart, that is the player's own render width and the Quality mode of this launch's output."""
    width, output = super_resolution(settings)
    if not output:
        return width
    quality = super_resolution({**settings, 'upscale_preset': 'quality'})[0]
    return max(width, quality, settings.get('render_width', resolution.NATIVE_WIDTH))


# Ranges of the integer HDR settings (#66); the runtime (gpu/shim/ps4_settings.h) clamps to the same.
HDR_RANGES = {'hdr_paper_white': (80, 500), 'hdr_peak': (400, 4000), 'hdr_knee': (50, 95)}
# Keys the in-game menu can change that also exist as launcher settings. The runtime writes
# them into the same runtime.ini the launcher generates, so a menu change would otherwise be
# overwritten by the next Play without anyone noticing.
MENU_SETTING_MAP = {
    'display_mode': ('display_mode', ('windowed', 'borderless', 'fullscreen')),
    'vsync': ('vsync', None),
    'show_fps': ('show_fps', None),
    'presentation_filter': ('presentation_filter', PRESENTATION_FILTERS),
    'upscale_preset': ('upscale_preset', UPSCALE_PRESETS),
    # HDR10 (#66): F1 > Graphics > HDR.
    'hdr': ('hdr', None),
    'hdr_paper_white': ('hdr_paper_white', None),
    'hdr_peak': ('hdr_peak', None),
    'hdr_knee': ('hdr_knee', None),
}
# Integer menu settings and their accepted ranges; every other entry without choices is on/off.
MENU_INTEGER_RANGES = HDR_RANGES
# Keys only the runtime owns (G3-F16): no launcher setting holds them, but the runtime reads them
# from runtime.ini and its own Save writes them back. Play regenerates that file, so a stored value
# is carried forward instead of silently reset. Each normaliser mirrors Ps4Settings::Set
# (gpu/shim/ps4_settings.cpp); None leaves the key out, so the runtime default applies.
RUNTIME_OWNED_SETTINGS = {
    'overlay_scale': lambda n: min(max(n, 50), 300),
    'overlay_corner': lambda n: n if 0 <= n <= 3 else None,
    'overlay_opacity': lambda n: min(max(n, 0), 100),
    'overlay_layout': lambda n: 1 if n == 1 else 0,
    'vibration': lambda n: min(max(n, 0), 100),
}


def runtime_owned_settings(user):
    """The runtime-owned keys stored in user/runtime.ini, normalised; {} without a readable file.

    Text that is not a whole number is left out (the runtime default then applies) rather than
    read the way the runtime's atoi would, which turns a typo into 0 (vibration off).
    """
    try:
        lines = (Path(user) / 'runtime.ini').read_text(encoding='utf-8', errors='replace').splitlines()
    except (OSError, ValueError):
        return {}
    kept = {}
    for line in lines:
        key, separator, text = line.strip().partition('=')
        key = key.strip()
        normalise = RUNTIME_OWNED_SETTINGS.get(key) if separator else None
        if normalise is None:
            continue
        # The last line wins, as in the runtime's Load; an unusable last value means the default.
        try:
            value = normalise(int(text.strip()))
        except ValueError:
            value = None
        if value is None:
            kept.pop(key, None)
        else:
            kept[key] = value
    return kept


RECOMPLAUNCHER_SEEN = 'runtime-seen.sha256'
_SHA256_HEX = re.compile(r'^[0-9a-f]{64}$')


def _menu_lines_digest_from_bytes(data):
    """SHA-256 of the effective non-mouse key/value lines in runtime.ini (last line wins).

    RecompLauncher writes mouse settings straight into runtime.ini, their only authority. That
    makes runtime.ini newer than settings.json even when the in-game menu changed nothing, so
    tracking the effective non-mouse lines prevents stale menu values from overwriting newer
    settings.json edits in either launcher (#85).
    """
    menu = {}
    for line in data.decode('utf-8', 'replace').splitlines():
        stripped = line.strip()
        if not stripped or stripped.startswith('#') or '=' not in stripped:
            continue
        key, _, value = stripped.partition('=')
        key = key.strip()
        if key not in mouse_controls.SCHEMA:
            menu[key] = value.strip()
    if not menu:
        return None
    canonical = json.dumps(menu, sort_keys=True, separators=(',', ':'), ensure_ascii=False)
    return hashlib.sha256(canonical.encode('utf-8')).hexdigest()


def menu_lines_digest(state):
    """Hash of runtime.ini's effective non-mouse lines, or None if missing/empty/unreadable."""
    try:
        return _menu_lines_digest_from_bytes((Path(state) / 'runtime.ini').read_bytes())
    except OSError:
        return None


def seen_menu_lines(state):
    """Last runtime.ini non-mouse digest recorded by a launcher, or None if missing/corrupt."""
    try:
        text = (Path(state) / RECOMPLAUNCHER_SEEN).read_text(encoding='ascii', errors='strict').strip()
    except (OSError, UnicodeDecodeError):
        return None
    return text if _SHA256_HEX.fullmatch(text) else None


def remember_menu_lines(state, digest):
    """Atomically note that settings.json already accounts for these non-mouse runtime.ini lines."""
    if digest is None or not _SHA256_HEX.fullmatch(digest):
        return
    state = Path(state)
    if seen_menu_lines(state) == digest:
        return
    target = state / RECOMPLAUNCHER_SEEN
    temp = None
    try:
        state.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=state, prefix='.runtime-seen-', mode='w',
                                         encoding='ascii', newline='\n', delete=False) as handle:
            temp = Path(handle.name)
            handle.write(digest + '\n')
            handle.flush()
            os.fsync(handle.fileno())
        os.replace(temp, target)
    except OSError:
        pass
    finally:
        if temp is not None:
            with contextlib.suppress(OSError):
                temp.unlink(missing_ok=True)


def only_mouse_lines_changed(state, *, data=None):
    digest = _menu_lines_digest_from_bytes(data) if data is not None else menu_lines_digest(state)
    seen = seen_menu_lines(state)
    return digest is not None and seen is not None and digest == seen


def menu_settings_import(state, values, *, ini_bytes=None):
    """Settings the in-game menu changed since the launcher last saved, or an empty dict.

    The runtime writes the menu's choices into runtime.ini. Importing them lets both surfaces
    agree instead of the next Play silently discarding what the player chose mid-session.
    The file is only newer than settings.json after the runtime wrote it, so a launcher change
    made after the last session is never overwritten by stale menu state.
    """
    state = Path(state)
    ini, saved = state / 'runtime.ini', state / 'settings.json'
    # A corrupt file must never block the launcher: unparsable lines are skipped.
    try:
        # No settings.json yet (a default install never saved one): the launcher has made no
        # change the menu could be newer than, so the menu's choices are adopted (Pkg-1B).
        saved_at = saved.stat().st_mtime if saved.exists() else float('-inf')
        if ini.stat().st_mtime <= saved_at:
            return {}
        data = ini.read_bytes() if ini_bytes is None else ini_bytes
        if only_mouse_lines_changed(state, data=data):
            return {}  # Only mouse lines changed (e.g. RecompLauncher), not the in-game menu
        lines = data.decode('utf-8', 'replace').splitlines()
    except (OSError, ValueError):
        return {}
    raw = {}
    for line in lines:
        line = line.strip()
        if not line or line.startswith('#') or '=' not in line:
            continue
        key, _, value = line.partition('=')
        raw[key.strip()] = value.strip()
    # The runtime writes a provider as upscaler=<key> beside presentation_filter=fsr1; the launcher
    # holds both in one choice, so read them back as that choice.
    if raw.get('upscaler') in TEMPORAL_PROVIDERS and raw.get('presentation_filter') == 'fsr1':
        raw['presentation_filter'] = raw['upscaler']
    changed = {}
    for key, (setting, allowed) in MENU_SETTING_MAP.items():
        if key not in raw:
            continue
        text = raw[key]
        try:
            if allowed is not None:
                candidate = text
                if candidate not in allowed:
                    continue
            elif key in MENU_INTEGER_RANGES:
                candidate = int(text)
                low, high = MENU_INTEGER_RANGES[key]
                if not low <= candidate <= high:
                    continue
            else:
                candidate = bool(int(text))
        except ValueError:
            continue
        if values.get(setting) != candidate:
            changed[setting] = candidate
    # F1 > Output resolution, written in the launcher's own format.
    if raw.get('output_res') in OUTPUT_RESOLUTIONS and values.get('output_resolution') != raw['output_res']:
        changed['output_resolution'] = raw['output_res']
    if 'menu_settings' in raw:
        # A runtime that names the menu's frame-rate choice (menu_frame_rate, only when F1
        # changed it). fps_limit is then only the presentation cap and is not read back.
        changed.update(menu_frame_rate_import(raw.get('menu_frame_rate'), values))
        return changed
    # Older runtimes: fps_limit is a presentation cap the launcher owns separately: only adopt
    # it when it is one of the engine rates the launcher itself offers.
    try:
        limit = int(raw.get('fps_limit', ''))
    except ValueError:
        limit = None
    if limit in (30, 60) and values.get('frame_rate') != limit:
        changed['frame_rate'] = limit
    return changed


def menu_frame_rate_import(text, values):
    """Launcher settings for the rate picked in F1 > Game frame rate (0 = unlocked).

    The launcher's game rates are 30, 60, 90 and unlocked; the menu also offers 120, 144 and
    165, which are unlocked with the presentation cap at that rate. A cap below the chosen
    rate would throttle it, so it is raised to the rate; unlocked lifts it to the maximum.
    """
    try:
        rate = int(text)
    except (TypeError, ValueError):
        return {}
    low, high = FPS_CAP_RANGE
    if rate in (30, 60, 90):
        settings = {'frame_rate': rate}
        if values.get('fps_cap', 120) < rate:
            settings['fps_cap'] = rate
    elif rate == 0:
        settings = {'frame_rate': 0, 'fps_cap': high}
    elif low <= rate <= high:
        settings = {'frame_rate': 0, 'fps_cap': rate}
    else:
        return {}
    return {key: value for key, value in settings.items() if values.get(key) != value}

OUTPUT_RESOLUTIONS = ('automatic', '1280x720', '1920x1080', '2560x1440', '3840x2160')
# Speakers (PROJECT AUDIO): the launcher's layout -> the speaker count the runtime reports to the
# game (src/runtime_audio.c speakers_for() honours ORDER1886_AUDIO_SPEAKERS=2|6|8). Auto exports
# nothing, so the runtime keeps reporting the host device's own layout (#69). settings.json holds
# the value; F1 edits it in place (gpu/shim/ps4_settings.cpp), so it is not a runtime.ini key.
SPEAKER_LAYOUTS = {'auto': None, 'stereo': 2, '5.1': 6, '7.1': 8}


def speaker_layout(value):
    """The saved layout, or 'auto' for anything the launcher does not offer."""
    return value if isinstance(value, str) and value in SPEAKER_LAYOUTS else 'auto'


def extract_menu_emblem(icon_path, out_path, threshold=40, margin=4):
    """Crop the emblem from the player's own sce_sys/icon0.png for the F1 header (v0.2.78.1).

    icon0 draws gold artwork on black: the emblem first, the title lettering below it. The first
    band of non-black rows is the emblem; black becomes transparency (luminance is the alpha,
    colour is un-premultiplied), so nothing is redrawn or approximated. Nothing from the game is
    shipped: the crop is made on the player's machine into the state folder. Returns False, and
    removes an earlier crop, when the picture holds no such artwork.
    """
    out_path = Path(out_path)
    try:
        from PIL import Image, ImageChops
        with Image.open(icon_path) as icon:
            rgb = icon.convert('RGB')
    except (ImportError, OSError):
        return False
    red, green, blue = rgb.split()
    lum = ImageChops.lighter(ImageChops.lighter(red, green), blue)
    width, height = rgb.size
    mask = lum.point(lambda v: 255 if v > threshold else 0).tobytes()
    lit = [any(mask[y * width:(y + 1) * width]) for y in range(height)]
    top = next((y for y, on in enumerate(lit) if on), None)
    box = None
    if top is not None:
        bottom = next((y for y in range(top, height) if not lit[y]), height)
        band = lum.crop((0, top, width, bottom)).point(lambda v: 255 if v > threshold else 0).getbbox()
        if band:
            left, right = band[0], band[2]
            w, h = right - left, bottom - top
            if w >= 48 and h >= 48 and 0.5 <= w / h <= 1.6 and bottom < height:
                box = (max(left - margin, 0), max(top - margin, 0),
                       min(right + margin, width), min(bottom + margin, height))
    if box is None:
        out_path.unlink(missing_ok=True)
        return False
    crop, glow = rgb.crop(box), lum.crop(box)
    peak = max(glow.getdata()) or 1
    pixels = []
    for (r, g, b), v in zip(crop.getdata(), glow.getdata()):
        alpha = min(255, round(v * 255 / peak))
        if alpha == 0:
            pixels.append((0, 0, 0, 0))
        else:
            k = 255 / alpha
            pixels.append((min(255, round(r * k)), min(255, round(g * k)), min(255, round(b * k)), alpha))
    emblem = Image.new('RGBA', crop.size)
    emblem.putdata(pixels)
    tmp = out_path.with_name(out_path.name + '.tmp')
    try:
        emblem.save(tmp, 'PNG')
        os.replace(tmp, out_path)
    except OSError:
        tmp.unlink(missing_ok=True)
        return False
    return True


def ensure_speaker_layout_setting(user, layout):
    """Make settings.json hold a valid speaker_layout, so F1 can edit it in place.

    F1 only replaces a value that exists (it never creates keys or files). An installation saved
    by an older launcher has no key, so the launch adds the value it runs with. A missing or
    unreadable file is left alone, and a valid value is not rewritten. True when written.
    """
    path = Path(user) / 'settings.json'
    try:
        saved = json.loads(path.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return False
    if not isinstance(saved, dict) or speaker_layout(saved.get('speaker_layout')) == saved.get('speaker_layout'):
        return False
    saved['speaker_layout'] = speaker_layout(layout)
    temporary = path.with_suffix('.tmp')
    try:
        temporary.write_text(json.dumps(saved, indent=2) + '\n', encoding='utf-8')
        os.replace(temporary, path)
    except OSError:
        # Not fatal: the launch still applies the layout; only F1 cannot edit it this session.
        return False
    return True
# Launcher key -> default. Booleans arrive as bool from settings.json and as 0/1 from the CLI.
GRAPHICS_DEFAULTS = {'output_resolution': 'automatic', 'upscale_preset': 'native', 'sharpness': 0, 'anisotropy': 1, 'frames_queued': 1,
                     'overlay_frametime': True, 'overlay_gpu': False, 'overlay_cpu': False,
                     'overlay_memory': False, 'async_shaders': True, 'background_warmup': False,
                     'parallel_warmup': False, 'speculative_readbacks': False,
                     # Enhanced replay (v0.2.80, PROJECT SMOOTH): on by default on Windows, where it
                     # removed the warm-restart compile burst (SR-2/SR-3) and passed the prompt-glyph
                     # check; Linux stays opt-in until its Ch. VI 60 FPS trade-off (#71) is requalified.
                     'replay_srt_fallback': sys.platform == 'win32',
                     # PROJECT SMOOTH, experimental: read once at launch. The runtime refuses thread sync
                     # below 12 hardware threads (Ps4Threads::WakeMinThreads).
                     'native_frame_pacing': False, 'native_thread_sync': False,
                     'compute_pipe': False,
                     # PROJECT FORGE: cheaper CPU preparation of each draw, same picture. Read once at launch.
                     # On by default on both platforms (owner decision 2026-12-29); off is the rollback.
                     'forge_renderer': True,
                     'sun_sync': 1, 'htile_expand': True,
                     # HDR10 output (#66): on/off applies at the next launch; paper white and peak
                     # (nits) and the highlight start (percent of SDR white) the runtime reads live.
                     'hdr': False, 'hdr_paper_white': 200, 'hdr_peak': 1000, 'hdr_knee': 80}


def graphics_settings(settings):
    """Validate the launcher's graphics and runtime-path settings; every one reaches the runtime."""
    values = {key: settings.get(key, default) for key, default in GRAPHICS_DEFAULTS.items()}
    if values['output_resolution'] not in OUTPUT_RESOLUTIONS:
        raise ValueError('Invalid output resolution')
    super_resolution(values)
    for key, allowed in (('sharpness', range(0, 101)), ('anisotropy', (1, 2, 4, 8, 16)),
                         ('frames_queued', (0, 1, 2)), ('sun_sync', (0, 1, 2)),
                         *((key, range(lo, hi + 1)) for key, (lo, hi) in HDR_RANGES.items())):
        if type(values[key]) is not int or values[key] not in allowed:
            raise ValueError(f'Invalid {key.replace("_", " ")}: {values[key]!r}')
    for key, default in GRAPHICS_DEFAULTS.items():
        if type(default) is bool:
            if values[key] not in (True, False, 0, 1):
                raise ValueError(f'{key.replace("_", " ").capitalize()} must be on or off')
            values[key] = bool(values[key])
    return values


def write_runtime_config(user, settings):
    user = Path(user)
    controls = mouse_controls.read(user)
    # Direct callers may set the historical mouse flags explicitly. The launcher instead uses
    # the authoritative file under the session lock, not a copy captured in its argv.
    for key in mouse_controls.LEGACY_KEYS:
        if settings.get(key) is not None:
            controls[key] = settings[key]
    lo, hi, *_ = mouse_controls.SCHEMA['mouse_sensitivity']
    if type(controls['mouse_sensitivity']) is not int or not lo <= controls['mouse_sensitivity'] <= hi:
        raise ValueError(f'Mouse sensitivity must be an integer from {lo} to {hi} percent')
    mode = settings.get('display_mode', 'windowed')
    if mode not in ('windowed', 'borderless', 'fullscreen'):
        raise ValueError('Invalid display mode')
    presentation_filter = settings.get('presentation_filter', 'fsr1')
    if presentation_filter not in PRESENTATION_FILTERS:
        raise ValueError('Invalid presentation filter')
    # A temporal provider replaces the game's temporal resolve at native size (#10, #11); FSR 1
    # still scales the result to the output, so the runtime gets both keys.
    upscaler = presentation_filter if presentation_filter in TEMPORAL_PROVIDERS else None
    if upscaler:
        presentation_filter = 'fsr1'
    # The upscaling choice applies at every render size: a temporal provider replaces the game's
    # resolve at the scene size it finds (verified at 2560x1067 with FSR 3.1), and FSR 1 scales the
    # result to the output. Only the render size itself is a preparation patch.
    render_width, tsr = super_resolution(settings)
    render_width = resolution.validate_width(render_width)
    render_resolution = 'native'
    if render_width != resolution.NATIVE_WIDTH:
        render_resolution = '{}x{}'.format(*resolution.scene_size(render_width, settings.get('aspect_ratio', 'original')))
    frame_rate = timing.validate_frame_rate(settings.get('frame_rate', 30))
    profile = timing_profile(settings)
    graphics = graphics_settings(settings)
    memory = int(graphics['overlay_memory'])
    values = {'display_mode': mode, 'vsync': int(bool(settings.get('vsync', True))),
              'show_fps': int(bool(settings.get('show_fps', False))),
              'fps_limit': profile['fps_limit'] if profile['fps_limit'] is not None else 0,
              'render_resolution': render_resolution, 'presentation_filter': presentation_filter,
              **({'upscaler': upscaler} if upscaler else {}), **({'tsr': tsr} if tsr else {}),
              # What the in-game menu switches between while the game runs (ps4_render_size.h).
              'upscale_preset': settings.get('upscale_preset', 'native'),
              'render_width': settings.get('render_width', resolution.NATIVE_WIDTH),
              'sr_output': super_resolution({**settings, 'presentation_filter': 'fsr3', 'output_resolution': 'automatic',
                                             'upscale_preset': 'quality'})[1],
              'output_res': graphics['output_resolution'],
              'rcas': int(graphics['sharpness'] > 0), 'rcas_strength': graphics['sharpness'],
              # The sun-shadow chain (theorder1886-port#26): staging readback sync (1) plus the
              # draw-time HTILE expand (on) fix The Chase's every-other-frame sun flicker. The
              # runtime also keeps these across its own in-game Save.
              'sun_sync': graphics['sun_sync'], 'htile_expand': int(graphics['htile_expand']),
              # HDR10 output (#66, vk_order_hdr.h); the in-game menu writes these back.
              'hdr': int(graphics['hdr']), 'hdr_paper_white': graphics['hdr_paper_white'],
              'hdr_peak': graphics['hdr_peak'], 'hdr_knee': graphics['hdr_knee'],
              # The runtime's "off" is 0; the launcher shows it as the game's own 1x.
              'anisotropy': 0 if graphics['anisotropy'] == 1 else graphics['anisotropy'],
              'frames_queued': graphics['frames_queued'],
              'async_shaders': int(graphics['async_shaders']),
              'overlay_fps': 1, 'overlay_frametime': int(graphics['overlay_frametime']),
              'overlay_gpu': int(graphics['overlay_gpu']),
              'overlay_cpu': int(graphics['overlay_cpu']), 'overlay_ram': memory, 'overlay_vram': memory,
              **controls}
    # Runtime-owned keys (G3-F16) stay as the runtime last saved them; read before overwriting.
    values.update(runtime_owned_settings(user))
    mouse_controls.update_ini(user, values,
                              remove=('upscaler', 'tsr', 'menu_settings', 'menu_frame_rate', *RUNTIME_OWNED_SETTINGS))
    remember_menu_lines(user, menu_lines_digest(user))


def dlc_folders(folder):
    """Extracted add-on content under folder (#39): each directory holding sce_sys/param.sfo, the
    folder itself, or the ones one wrapper level down (DLC/CUSA00035/TO1886GAMEDLC100). The runtime
    reads each param.sfo itself; this list is for the launcher's report."""
    root = Path(folder)
    if not str(folder) or not root.is_dir():
        return []
    if (root / 'sce_sys' / 'param.sfo').is_file():
        return [root]
    found = sorted(child for child in root.iterdir() if (child / 'sce_sys' / 'param.sfo').is_file())
    children = [child for child in root.iterdir() if child.is_dir()]
    if not found and len(children) == 1:
        found = sorted(child for child in children[0].iterdir() if (child / 'sce_sys' / 'param.sfo').is_file())
    return found


def build_command(runtime, image, game, user, check_imports=False, dlc_dir=''):
    command = [str(Path(runtime).resolve()), str(Path(image).resolve()),
               '--app0', str(Path(game).resolve()), '--user', str(Path(user).resolve()), '--timeout', '0']
    if check_imports:
        command.append('--check-imports')
    elif dlc_dir:
        command += ['--addcont', str(Path(dlc_dir).resolve())]
    return command


def request_runtime_close(pid):
    """Request the runtime's normal window close path before considering force."""
    if os.name != 'nt':
        import signal
        try:
            os.kill(pid, signal.SIGTERM)
            return True
        except ProcessLookupError:
            return False
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.WinDLL('user32', use_last_error=True)
    callback_type = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    user32.EnumWindows.argtypes = [callback_type, wintypes.LPARAM]
    user32.GetWindowThreadProcessId.argtypes = [wintypes.HWND, ctypes.POINTER(wintypes.DWORD)]
    user32.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    sent = False

    @callback_type
    def close_window(window, _):
        nonlocal sent
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid and user32.PostMessageW(window, 0x0010, 0, 0):
            sent = True
        return True

    user32.EnumWindows(close_window, 0)
    return sent


def run_process(command, env, log, timeout=0, stop_file=None, stop_grace_seconds=5):
    flags = subprocess.CREATE_NO_WINDOW if os.name == 'nt' else 0
    started = time.monotonic()
    stop_file = Path(stop_file) if stop_file else None
    timed_out = stop_requested = forced_stop = False
    with Path(log).open('w', encoding='utf-8') as output:
        output.write('Command: ' + json.dumps(command) + '\n')
        output.flush()
        if stop_file and stop_file.exists():
            output.write('Cancelled before runtime start.\n')
            return {'exit_code': 130, 'timed_out': False, 'stop_requested': True,
                    'forced_stop': False, 'elapsed_seconds': 0}
        child = subprocess.Popen(command, cwd=str(Path(env['ORDER1886_USER_DIR'])), env=env,
                                 stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 bufsize=0, creationflags=flags)
        try:
            aggregate = guest_log.GuestLogAggregator(output.buffer)
            emit_status(f'Runtime started (PID {child.pid})', fallback=output)
            pipe_eof = False
            stop_deadline = None
            while True:
                running = child.poll() is None
                data = (guest_log.read_pipe(child.stdout, timeout=0.01 if running else 0)
                        if not pipe_eof else None)
                if data:
                    aggregate.write(data)
                elif data == b'':
                    pipe_eof = True
                if child.poll() is not None:
                    # Observe an empty pipe only after confirming child exit:
                    # it may have written between an earlier empty read and poll.
                    # Do not wait for EOF from a descendant holding the write end.
                    if running or data:
                        continue
                    break
                now = time.monotonic()
                if not stop_requested and stop_file and stop_file.exists():
                    stop_requested = True
                    request_runtime_close(child.pid)
                    stop_deadline = now + stop_grace_seconds
                if stop_requested:
                    if now >= stop_deadline:
                        forced_stop = True
                        child.kill()
                        child.wait()
                elif timeout and now - started >= timeout:
                    timed_out = forced_stop = True
                    child.kill()
                    child.wait()
                if pipe_eof:
                    time.sleep(0.01)
            aggregate.finish()
            if stop_requested:
                emit_status('Shutdown: forced' if forced_stop else 'Shutdown: graceful', fallback=output)
            code = 124 if timed_out else 130 if stop_requested else child.returncode
        except BaseException:
            if child.poll() is None:
                child.kill()
            child.wait()
            raise
        finally:
            child.stdout.close()
    return {'exit_code': code, 'runtime_exit_code': child.returncode, 'timed_out': timed_out,
            'stop_requested': stop_requested, 'forced_stop': forced_stop,
            'elapsed_seconds': round(time.monotonic() - started, 3)}


WARMUP_DONE = re.compile(r'Pipeline warm-up: (\d+) of (\d+) pipelines in ([\d.]+) s')
WARMUP_PROGRESS = re.compile(r'Warm-up progress: [\d.]+ s, read \d+, submitted \d+, completed \d+, '
                             r'done (\d+)/(\d+)')
WARMUP_REFUSALS = re.compile(r'Pipeline warm-up refusals: (.+) \(SRT fallback replay (on|off)\)')
CACHE_REBUILD = "Pipeline cache isn't compatible with current system: rebuilding it"


def warmup_watchdog(log_path, stop_file, result, deadline_seconds):
    """Close a precompile session when the runtime reports its warm-up finished (#71).

    The runtime prints real pipeline counts to stdout and run_process writes that stream to
    log_path while polling stop_file. This thread follows the growing log, forwards the honest
    progress numbers to the launcher, and touches stop_file on the summary line so the normal
    window-close path lets the runtime save its cache instead of being killed.
    """
    started = time.monotonic()
    seen = 0
    finished_at = None
    while time.monotonic() - started < deadline_seconds:
        try:
            size = log_path.stat().st_size
        except OSError:
            time.sleep(0.2)
            continue
        new = ''
        if size != seen:
            with log_path.open('r', encoding='utf-8', errors='replace') as stream:
                stream.seek(seen)
                new = stream.read()
            seen = size
        for line in new.splitlines():
            match = WARMUP_PROGRESS.search(line)
            if match:
                emit_status(f'Shader warm-up: {match.group(1)}/{match.group(2)} pipelines built')
            match = WARMUP_DONE.search(line)
            if match and finished_at is None:
                result.update(status='complete', done=int(match.group(1)), total=int(match.group(2)),
                              seconds=float(match.group(3)))
                finished_at = time.monotonic()
                stop_file.touch()
            elif CACHE_REBUILD in line:
                result.update(status='rebuilding')
                finished_at = time.monotonic()
                stop_file.touch()
            match = WARMUP_REFUSALS.search(line)
            if match:
                result.update(refusals=match.group(1), replay=match.group(2))
        if finished_at is not None and time.monotonic() - finished_at > 2:
            break
        time.sleep(0.25)


@contextlib.contextmanager
def session_lock(user):
    """OS-owned lock releases after a crash; prevent concurrent preparation and save writes."""
    file = (Path(user) / 'session.lock').open('a+b')
    try:
        file.seek(0)
        if os.name == 'nt':
            import msvcrt
            if file.read(1) == b'':
                file.write(b'0')
                file.flush()
            file.seek(0)
            msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(file.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError as error:
        file.close()
        raise RuntimeError('The Order is already running or being prepared.') from error
    try:
        yield
    finally:
        file.close()


def argument_parser():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--game-dir', type=Path, default=default_game_dir())
    parser.add_argument('--runtime', type=Path)
    parser.add_argument('--stop-file', type=Path, help=argparse.SUPPRESS)
    parser.add_argument('--state-dir', type=Path, default=INSTALL_ROOT / 'user' / 'order1886')
    action = parser.add_mutually_exclusive_group()
    action.add_argument('--prepare-only', action='store_true')
    action.add_argument('--check-imports', action='store_true')
    action.add_argument('--precompile', action='store_true',
                        help='boot the game, replay and build every cached pipeline, then close '
                             'without playing (issue #71 launcher warm-up)')
    parser.add_argument('--timeout', type=float, default=0, help='Host watchdog in seconds; 0 waits until exit')
    parser.add_argument('--display-mode', choices=['windowed', 'borderless', 'fullscreen'], default='windowed')
    parser.add_argument('--presentation-filter', choices=list(PRESENTATION_FILTERS), default='fsr1',
                        help='Output scaling filter; game rendering and timing stay native')
    parser.add_argument('--frame-rate', type=int, choices=timing.RATES, default=30,
                        help='30 is the native baseline; 60, 90 and 0 (unlocked) are experimental, '
                             'with Chapter 6/9 QTE behaviour unaccepted')
    parser.add_argument('--system-language', type=int, choices=range(30), default=1,
                        help='PS4 system language ID; game requires installed language assets (default: English US)')
    parser.add_argument('--fps-cap', type=int, choices=range(30, 241), default=120,
                        help='Presentation frame cap: throttles the present thread only, never the engine rate')
    parser.add_argument('--aspect-ratio', choices=['original', '16:9'], default='original',
                        help='Experimental full-screen 16:9 or original cinematic aspect; requires restart')
    parser.add_argument('--speaker-layout', type=speaker_layout, default='auto',
                        help='Speakers reported to the game: auto (the output device\'s layout), stereo, '
                             '5.1 or 7.1; anything else means auto')
    parser.add_argument('--render-width', type=resolution.validate_width, default=resolution.NATIVE_WIDTH,
                        help='Experimental render width (multiple of 16, 1280-4880, 4192 with 16:9); 1920 is the original size')
    parser.add_argument('--vsync', type=int, choices=[0, 1], default=1)
    parser.add_argument('--readbacks', choices=['relaxed', 'selective', 'precise'], default='relaxed',
                        help='GPU buffer readback policy; selective/precise are experimental and can add CPU waits')
    parser.add_argument('--performance-capture', type=int, choices=[0, 1], default=0,
                        help='Record frame times and slow-frame diagnostics in session logs')
    parser.add_argument('--show-fps', type=int, choices=[0, 1], default=0)
    parser.add_argument('--output-resolution', choices=OUTPUT_RESOLUTIONS, default='automatic',
                        help='Presented image size before it is fitted to the window; not an internal render size')
    parser.add_argument('--upscale-preset', choices=UPSCALE_PRESETS, default='native',
                        help='Experimental super resolution with fsr3 or dlss: sets the render width from '
                             'the output resolution; native_aa only adds camera jitter')
    parser.add_argument('--sharpness', type=int, choices=range(0, 101), default=0,
                        help='RCAS sharpening strength in percent; 0 is off')
    parser.add_argument('--anisotropy', type=int, choices=[1, 2, 4, 8, 16], default=1)
    parser.add_argument('--frames-queued', type=int, choices=[0, 1, 2], default=1,
                        help='Frames the GPU command thread may run ahead; 0 is unbounded')
    for name, default in (('overlay-frametime', 1), ('overlay-gpu', 0), ('overlay-cpu', 0),
                          ('overlay-memory', 0), ('async-shaders', 1), ('background-warmup', 0),
                          ('parallel-warmup', 0), ('speculative-readbacks', 0), ('htile-expand', 1),
                          ('native-frame-pacing', 0), ('native-thread-sync', 0), ('compute-pipe', 0),
                          ('forge-renderer', 0),
                          ('replay-srt-fallback', 0), ('hdr', 0)):
        parser.add_argument('--' + name, type=int, choices=[0, 1], default=default)
    # HDR10 (#66): ranges are checked with the other graphics settings (HDR_RANGES).
    parser.add_argument('--hdr-paper-white', type=int, default=200,
                        help='HDR paper white: nits for SDR white (HUD, menus, normal scene), 80 to 500')
    parser.add_argument('--hdr-peak', type=int, default=1000,
                        help='HDR peak brightness in nits, 400 to 4000')
    parser.add_argument('--hdr-knee', type=int, default=80,
                        help='HDR highlight start: percent of SDR white where highlights brighten, 50 to 95')
    parser.add_argument('--sun-sync', type=int, choices=[0, 1, 2], default=1,
                        help='Sun shadow readback: 0 off, 1 staging (default, fixes The Chase '
                             'flicker), 2 legacy synchronous drain')
    parser.add_argument('--mouse-look', type=int, choices=[0, 1])
    parser.add_argument('--mouse-sensitivity', type=int,
                        help='Override saved mouse sensitivity in percent')
    parser.add_argument('--mouse-invert-y', type=int, choices=[0, 1])
    parser.add_argument('--keyboard-bindings', default='{}', help='JSON object mapping PS4 digital buttons to SDL key names')
    parser.add_argument('--controller-bindings', default='{}', help='JSON object mapping PS4 digital buttons to SDL gamepad button names')
    parser.add_argument('--mods-dir', default='', help='Folder containing explicitly selected asset mod folders')
    parser.add_argument('--dlc-dir', default='', help='Folder with extracted add-on content (DLC), mounted at /addcontN (#39)')
    parser.add_argument('--mods-enabled', type=int, choices=[0, 1], default=0)
    parser.add_argument('--mods-order', default='[]', help='JSON list of enabled mod folder names; later entries win')
    parser.add_argument('--button-prompts', choices=prompts.SETS, default='playstation',
                        help="Button prompt artwork: the game's own, Xbox, or keyboard and mouse "
                             "(built from your game files on first use; keyboard applies its key layout)")
    parser.add_argument('--disable-effects', default='',
                        help='Comma-separated post effects to turn off in the prepared image ('
                             + ', '.join(post_effects.EFFECTS) + '); empty keeps them all')
    parser.add_argument('--patches', default='',
                        help='Comma-separated catalogued patch ids applied inside the prepared image; empty applies none')
    # Live switches the runtime honours through its own toggle file; both are experimental.
    parser.add_argument('--synchronous-recording', action='store_true',
                        help='Record Vulkan commands on the submitting thread instead of the '
                             'recording thread (experimental, unqualified)')
    parser.add_argument('--texture-update-locking', action='store_true',
                        help='Take the guest-fault mutex for texture update checks instead of '
                             'the lock-free flag check (experimental, unqualified)')
    # Opt-in runtime switches the launcher owns as settings. Without a flag the backend never
    # sees them and the launcher's toggle is decorative.
    parser.add_argument('--htile', action='store_true',
                        help='Opt in to the unqualified HTILE metadata adaptation')
    parser.add_argument('--in-game-menu', action='store_true',
                        help='Allow the in-game settings menu (unqualified for gameplay)')
    return parser


def main(argv=None):
    parser = argument_parser()
    args = parser.parse_args(argv)
    lo, hi, *_ = mouse_controls.SCHEMA['mouse_sensitivity']
    if args.mouse_sensitivity is not None and not lo <= args.mouse_sensitivity <= hi:
        parser.error(f'--mouse-sensitivity must be from {lo} to {hi}')
    if not math.isfinite(args.timeout) or args.timeout < 0:
        parser.error('--timeout must be a finite nonnegative number')
    try:
        for kind in ('keyboard', 'controller'):
            mapping = json.loads(getattr(args, kind + '_bindings'))
            inputs.validate(mapping, kind)
            setattr(args, kind + '_bindings', mapping)
        if args.button_prompts == 'keyboard':
            # The keyboard prompts draw these keys, so the game must use the same layout.
            args.keyboard_bindings = prompts.keyboard_bindings()
            inputs.validate(args.keyboard_bindings, 'keyboard')
        args.mods_dir = str(mods.resolve_root(args.mods_dir, ROOT))
        game, user = mods.safe_path(args.game_dir), mods.safe_path(args.state_dir)
        mods.safe_path(user / 'session.lock')
        if args.mods_dir:
            mod_root = mods.safe_path(args.mods_dir)
            if user == mod_root or mod_root in user.parents:
                raise ValueError('State directory must be outside the mod source folder.')
    except (OSError, ValueError) as error:
        emit_status(f'The Order: {error}', error=True)
        return 2
    if user == game or game in user.parents:
        emit_status('State directory must be outside the game folder.', error=True)
        return 2
    diagnostic_log = user / 'logs/backend.log'
    try:
        user.mkdir(parents=True, exist_ok=True)
        with session_lock(user):
            mod_order = json.loads(args.mods_order)
            mods.validate_config(args.mods_dir, bool(args.mods_enabled), mod_order)
            metadata = inspect_game(game)
            if args.stop_file and args.stop_file.exists():
                emit_status('Cancelled before preparation.', fallback=diagnostic_log)
                return 130
            emit_status(f'{metadata["TITLE"]} | {metadata["TITLE_ID"]} | APP_VER {metadata.get("APP_VER")} | VERSION {metadata.get("VERSION")}', fallback=diagnostic_log)
            if editions.experimental(metadata['TITLE_ID']):
                emit_status(f'{metadata["TITLE_ID"]} is an experimental edition with limited '
                            'edition-specific validation. If it fails, report it with '
                            'logs/last-run.json and the matching boot log.', fallback=diagnostic_log)
            language = editions.system_language(metadata['TITLE_ID'], args.system_language)
            if language != args.system_language:
                emit_status(f'{metadata["TITLE_ID"]} has no assets for system language {args.system_language}; '
                            f'using {language}.', fallback=diagnostic_log)
                args.system_language = language
            runtime = None if args.prepare_only else find_runtime(args.runtime)
            if not args.prepare_only and runtime is None:
                raise ValueError('Order runtime not found in this installation. Build build.sh or explicitly select a runtime in Settings.')
            if runtime is not None:
                validate_input_settings(runtime, vars(args))
            if args.frame_rate != 30:
                emit_status(timing.recipe(args.frame_rate)['warning'], fallback=diagnostic_log)
            if args.aspect_ratio == '16:9':
                emit_status(display.WARNING, fallback=diagnostic_log)
            if (args.upscale_preset != 'native' and args.presentation_filter in SUPER_RESOLUTION_PROVIDERS
                    and (refusal := super_resolution_refusal(args.presentation_filter))):
                emit_status(f'Super resolution is off for this launch: {refusal}', fallback=diagnostic_log)
            scene_width, tsr = super_resolution(vars(args))
            image_width = prepared_width(vars(args))
            if tsr:
                emit_status(f'Super resolution ({args.upscale_preset}): the game renders {scene_width} '
                            f'wide, {args.presentation_filter} reconstructs {tsr}.', fallback=diagnostic_log)
            if image_width != resolution.NATIVE_WIDTH:
                emit_status(resolution.WARNING, fallback=diagnostic_log)
            selected = [name.strip() for name in str(args.patches).split(',') if name.strip()]
            disabled_effects = [name.strip() for name in str(args.disable_effects).split(',') if name.strip()]
            if disabled_effects:
                emit_status(post_effects.WARNING, fallback=diagnostic_log)
            prepared = prepare_game(game, user / 'prepared', frame_rate=args.frame_rate,
                                    aspect_ratio=args.aspect_ratio, patches=selected,
                                    disabled_effects=disabled_effects, render_width=image_width)
            if image_width != resolution.NATIVE_WIDTH and not (
                    prepared.get('resolution_profile', {}).get('applied') is True
                    and prepared['resolution_profile'].get('recipe_sha256') == resolution.recipe_sha256(image_width, args.aspect_ratio)):
                raise ValueError('A non-original render size requires a verified prepared resolution recipe')
            if disabled_effects and not (prepared.get('post_effects_profile', {}).get('applied') is True
                    and prepared['post_effects_profile'].get('recipe_sha256') == post_effects.recipe_sha256(disabled_effects)):
                raise ValueError('Turning post effects off requires a verified prepared post-effect recipe')
            if args.aspect_ratio == '16:9' and not (prepared.get('display_profile', {}).get('applied') is True
                    and prepared['display_profile'].get('source_verified') is True
                    and prepared['display_profile'].get('recipe_sha256') == display.recipe_sha256('16:9')):
                raise ValueError('Full-screen 16:9 requires a verified prepared aspect recipe')
            if args.frame_rate != 30 and not (prepared.get('frame_rate_profile', {}).get('applied') is True
                    and prepared['frame_rate_profile'].get('source_verified') is True
                    and prepared['frame_rate_profile'].get('engine_fps') == args.frame_rate
                    and prepared['frame_rate_profile'].get('host_fps_limit') == args.frame_rate
                    and prepared['frame_rate_profile'].get('recipe_sha256') == timing.recipe_sha256(args.frame_rate)):
                raise ValueError(f'{timing.FEATURES[args.frame_rate]} requires a verified prepared timing recipe')
            if args.prepare_only:
                return 0
            # F1 edits speaker_layout in place, so settings.json must hold the key (PROJECT AUDIO).
            ensure_speaker_layout_setting(user, args.speaker_layout)
            write_runtime_config(user, vars(args))
            # Use the supplied official emblem for the runtime window as well.
            try:
                from PIL import Image
                bundled_icon = Path(getattr(sys, '_MEIPASS', ROOT)) / 'launcher/order1886/app-icon.png'
                with Image.open(bundled_icon if bundled_icon.is_file() else game / 'sce_sys/icon0.png') as icon:
                    icon.convert('RGB').save(user / 'window_icon.bmp')
            except (ImportError, OSError):
                pass
            extract_menu_emblem(game / 'sce_sys/icon0.png', user / 'menu_emblem.png')
            if not args.check_imports:
                save_backup.backup(user)
            env = runtime_environment(runtime, user, vars(args))
            mouse_startup = mouse_controls.launch_view(mouse_controls.read(user, {}), env)
            mode = 'imports' if args.check_imports else 'precompile' if args.precompile else 'boot'
            if args.precompile:
                # Nothing to replay is not a warm-up: say so instead of booting a game to idle.
                import order1886_cache as shader_cache
                cache_dir = (Path(env['ORDER1886_GPU_USER_DIR']) / 'cache' /
                             shader_cache.engine_cache_name(metadata['TITLE_ID'], env))
                cached = len(list(cache_dir.glob('*.key'))) if cache_dir.is_dir() else 0
                if cached == 0:
                    emit_status('Shader cache is empty: play first so the game records pipelines '
                                'to precompile.', fallback=diagnostic_log)
                    return 0
                # Background mode is the one that prints real progress numbers.
                env['ORDER1886_BACKGROUND_WARMUP'] = '1'
            stamp = dt.datetime.now(dt.timezone.utc).strftime('%Y%m%dT%H%M%S.%fZ')
            logs = user / 'logs'
            logs.mkdir(exist_ok=True)
            log = logs / f'{stamp}-{mode}.log'
            prompt_files = [] if args.check_imports else prompts.prepare(
                game, user, args.button_prompts, log=lambda line: emit_status(line, fallback=diagnostic_log))
            mounted_game = mods.build_overlay(game, user, args.mods_dir,
                                             bool(args.mods_enabled) and not args.check_imports, mod_order,
                                             extra=prompt_files,
                                             log=lambda line: emit_status(line, fallback=diagnostic_log))
            dlc = dlc_folders(args.dlc_dir) if args.dlc_dir else []
            if args.dlc_dir and not dlc:
                emit_status(f'DLC folder {args.dlc_dir} holds no extracted add-on content (sce_sys/param.sfo); '
                            'playing without DLC.', fallback=diagnostic_log)
            elif dlc:
                emit_status('DLC: ' + ', '.join(path.name for path in dlc), fallback=diagnostic_log)
            command = build_command(runtime, user / 'prepared/boot-linked.bin', mounted_game, user, args.check_imports,
                                    args.dlc_dir if dlc else '')
            timing_values = timing_profile(vars(args))
            report = {'mode': mode, 'started_utc': stamp, **runtime_identity(runtime),
                      'game': str(game), 'mounted_game': str(mounted_game),
                      'button_prompts': args.button_prompts,
                      'mods': {'enabled': bool(args.mods_enabled) and not args.check_imports,
                               'folder': args.mods_dir, 'order': mod_order},
                      'dlc': {'folder': args.dlc_dir, 'found': [path.name for path in dlc]},
                      'title_id': metadata['TITLE_ID'], 'image_sha256': prepared['image_sha256'],
                      'game_metadata': {key: metadata.get(key) for key in
                                        ('TITLE', 'TITLE_ID', 'APP_VER', 'VERSION', 'INSTALL_DIR_SAVEDATA', 'SYSTEM_VER')},
                      'shader_cache_abi': Path(env['ORDER1886_GPU_USER_DIR']).name,
                      'log': str(log), 'status': 'running', 'gameplay_verified': False,
                      'command': command, 'config_sha256': sha256(user / 'runtime.ini'),
                      'mouse_startup': {'requested': mouse_startup['requested'], 'effective': None},
                      'runtime_environment': {k: v for k, v in env.items() if k.startswith('ORDER1886_')},
                       'frame_rate_profile': prepared.get('frame_rate_profile'),
                       'display_profile': prepared.get('display_profile'),
                       'post_effects_profile': prepared.get('post_effects_profile'),
                       'language_profile': prepared.get('language_profile'),
                       'qte_mash_profile': prepared.get('qte_mash_profile'),
                       'configuration': {
                           'timing': timing_values,
                           'catalogue_patches': prepared.get('catalogue_patches', []),
                           'switches': {
                               'htile_unqualified': bool(getattr(args, 'htile', False)),
                               'in_game_menu': bool(getattr(args, 'in_game_menu', False)),
                               'readbacks': args.readbacks,
                               'effect_toggles': effect_toggle_mask(runtime, vars(args)),
                           },
                       },
                       'settings': {'display_mode': args.display_mode, 'vsync': args.vsync,
                                    'show_fps': args.show_fps, 'presentation_filter': args.presentation_filter,
                                    'performance_capture': bool(args.performance_capture),
                                    'frame_rate': args.frame_rate,
                                    'fps_limit': timing_values['fps_limit'],
                                    'aspect_ratio': args.aspect_ratio, 'render_width': scene_width,
                                    'prepared_width': image_width,
                                    'system_language': args.system_language,
                                    'speaker_layout': args.speaker_layout,
                                    **graphics_settings(vars(args))}}
            write_json(logs / 'last-run.json', report)
            emit_status(f'Log: {log}', fallback=diagnostic_log)
            emit_status(f'Runtime: {report["runtime"]} | SHA256 {report["runtime_sha256"]}', fallback=diagnostic_log)
            emit_status('Experimental compatibility run. Gameplay and performance are not yet verified.', fallback=diagnostic_log)
            try:
                if args.precompile:
                    args.stop_file = args.stop_file or (logs / f'precompile-stop-{stamp}')
                    precompile_result = {'status': 'partial', 'done': 0, 'total': 0,
                                         'seconds': None, 'refusals': '', 'replay': 'off'}
                    watch = threading.Thread(target=warmup_watchdog,
                                             args=(log, args.stop_file, precompile_result,
                                                   args.timeout or 600), daemon=True)
                    watch.start()
                report.update(run_process(command, env, log, args.timeout or (60 if args.check_imports else 0), args.stop_file))
                if args.precompile:
                    watch.join(timeout=10)
                    if report.get('timed_out'):
                        precompile_result['status'] = 'failed'
                    precompile_result.update(
                        exit_code=report.get('runtime_exit_code', report['exit_code']),
                        utc=dt.datetime.now(dt.timezone.utc).isoformat())
                    write_json(logs / 'shader-warmup.json', precompile_result)
                    emit_status(f'Shader warm-up {precompile_result["status"]}: '
                                f'{precompile_result["done"]}/{precompile_result["total"]} pipelines',
                                fallback=diagnostic_log)
            except (OSError, KeyboardInterrupt) as error:
                report.update(status='interrupted' if isinstance(error, KeyboardInterrupt) else 'launch_failed',
                              exit_code=130 if isinstance(error, KeyboardInterrupt) else 2,
                              stop_reason=str(error) or 'Interrupted', timed_out=False)
                write_json(log.with_suffix('.json'), report)
                write_json(logs / 'last-run.json', report)
                emit_status(f'Runtime {report["status"]}: {report["stop_reason"]}', error=True, fallback=diagnostic_log)
                return report['exit_code']
            tail = log.read_text(encoding='utf-8', errors='replace')
            report['mouse_startup'] = mouse_controls.observed_startup(mouse_startup['requested'], tail)
            missing = re.search(r'Imports: (\d+) missing', tail)
            report['missing_imports'] = int(missing[1]) if missing else None
            stops = [line for line in tail.splitlines() if 'STOP:' in line or 'unresolved' in line.lower()]
            closed = [line for line in tail.splitlines() if line.startswith('Window: closed by user')]
            report['stop_reason'] = stops[-1] if stops else closed[-1] if closed else None
            report['failure_detail'] = failure_detail(tail) if report['exit_code'] else []
            report['status'] = ('timed_out' if report['timed_out'] else
                                'stopped' if report.get('stop_requested') else
                                'failed' if report['exit_code'] else 'process_exited')
            write_json(log.with_suffix('.json'), report)
            write_json(logs / 'last-run.json', report)
            if missing:
                emit_status(f'Import audit: {report["missing_imports"]} missing.', fallback=diagnostic_log)
            for line in report['failure_detail']:
                emit_status(f'GPU log: {line}', fallback=diagnostic_log)
            if report['stop_reason']:
                emit_status(report['stop_reason'], fallback=diagnostic_log)
            emit_status(f'Runtime {report["status"]}; exit {report["exit_code"]}. Log: {log}', fallback=diagnostic_log)
            return report['exit_code']
    except (OSError, ValueError, RuntimeError) as error:
        emit_status(f'The Order: {error}', error=True, fallback=diagnostic_log)
        return 2


if __name__ == '__main__':
    raise SystemExit(main())
