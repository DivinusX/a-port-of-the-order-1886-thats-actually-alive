"""The Order's regenerable native shader cache: clear, seed-import, migrate, export.

The runtime replays cached pipelines while the game boots (its "Building shader
cache" warm-up), but only for pipelines some session already recorded. These
helpers give a fresh install something to replay: the package may ship a seed
bundle under <install>/shader-cache/<TITLE_ID>/ (captured by playing the game,
see export_shader_cache_seed) which import_shader_cache_seeds places into the
per-title cache before the first launch. The engine's own Shader::Profile check
still decides whether the seed applies to the running GPU/driver; on a mismatch
it rebuilds exactly as it does today.
"""
import hashlib
import itertools
import json
import os
from pathlib import Path
import re
import shutil
import stat
import sys
import time
import uuid


# Default-on shader switches; each adds a suffix to the engine's folder name so shaders built with
# different settings never mix. Must match DataBase::Open in gpu/shadps4/video_core/cache_storage.cpp.
_SHADER_SWITCHES = (('ORDER1886_VS1077_PER_INVOCATION', '-vs1077pi'),
                    ('ORDER1886_VS5C48_PER_INVOCATION', '-vs5c48pi'),
                    ('ORDER1886_UNORM8_DECODE_N1', '-unorm8n1'))


# Every name the engine gives a file in a cache folder and in its driver binary folder
# (vk_pipeline_serialization.cpp, cache_storage.cpp). Nothing else is ever deleted here.
_ENGINE_FILE = re.compile(r'(0x[0-9a-f]{16}(\.meta|_\d+\.spv)|[gc]_0x[0-9a-f]{16}\.key|profile\.bin)(\.tmp)?')
_DRIVER_FOLDER = 'pipeline-binaries'
# Named by the driver's key in hex. Vulkan allows 1 to 32 bytes; every key seen has 8 or more, and
# a shorter name could be the player's (2026.bin).
_DRIVER_FILE = re.compile(r'([0-9a-f]{16}_)?([0-9a-f]{2}){8,32}\.bin(\.\d+\.\d+\.tmp)?')


def engine_cache_name(title_id, environ=None):
    """The folder under 'cache' where the engine keeps this title's shaders and pipeline keys."""
    environ = os.environ if environ is None else environ
    return title_id + ''.join(suffix for name, suffix in _SHADER_SWITCHES
                              if not environ.get(name, '').startswith(('0', 'n', 'N', 'f', 'F')))


def _safe_stat(path):
    try:
        info = path.lstat()
    except (FileNotFoundError, NotADirectoryError):
        return None
    if stat.S_ISLNK(info.st_mode) or (
        getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT
    ):
        raise ValueError(f'Refusing redirected shader-cache path (link or reparse point): {path}')
    return info


def _check_ancestors(path):
    for parent in (*reversed(path.parents), path):
        _safe_stat(parent)


def clear_shader_cache(state: Path) -> bool:
    """Return whether a cache was removed; refuse active sessions and redirected paths.

    Filesystem errors propagate to the caller. A failed removal may leave part of
    the regenerable cache in place, but never changes settings or prepared images.
    """
    import order1886

    state = Path(state).absolute()
    _check_ancestors(state)
    state = state.resolve()
    if not state.exists():
        return False
    _check_ancestors(state / 'session.lock')
    with order1886.session_lock(state):
        # Clear every known edition in the legacy cache and in every build cache.
        gpu = state / 'gpu'
        _check_ancestors(gpu)
        abi = order1886.SHADER_CACHE_ABI
        homes = [gpu / abi]
        for home in gpu.glob(f'{abi}-*'):
            suffix = home.name[len(abi) + 1:]
            if len(suffix) == 24 and all(ch in '0123456789abcdef' for ch in suffix):
                homes.append(home)
        removed, errors = False, []
        for home in homes:
            for title_id in order1886.editions.TITLE_IDS:
                # Exact names only: a player may keep a copy of the cache next to it.
                for values in itertools.product(('', '0'), repeat=len(_SHADER_SWITCHES)):
                    switches = {name: value for (name, _), value in zip(_SHADER_SWITCHES, values)}
                    try:
                        removed |= _clear(state, home / 'cache' / engine_cache_name(title_id, switches))
                    except (OSError, ValueError) as error:
                        errors.append(error)  # clear the other folders before reporting it
        if errors:
            raise errors[0]
        return removed


def _clear(state, cache):
    _check_ancestors(cache)
    resolved = cache.resolve()
    if resolved == state or not resolved.is_relative_to(state) or resolved != cache:
        raise ValueError(f'Refusing shader-cache path outside the selected state: {cache}')
    info = _safe_stat(cache)
    if info is None or not stat.S_ISDIR(info.st_mode):
        return False
    return _remove_engine_files(cache)


def _remove_engine_files(folder, names=_ENGINE_FILE):
    """Delete what the engine wrote in `folder`; other files, folders and links stay.

    The folder goes too once nothing is left in it. Returns whether anything was removed.
    """
    removed = False
    with os.scandir(folder) as entries:
        entries = list(entries)
    for entry in entries:
        try:
            info = _safe_stat(Path(entry.path))
        except ValueError:
            continue  # a link is neither followed nor removed
        if info is None:
            continue
        if stat.S_ISREG(info.st_mode) and names.fullmatch(entry.name):
            os.unlink(entry.path)
            removed = True
        elif stat.S_ISDIR(info.st_mode) and names is _ENGINE_FILE and entry.name == _DRIVER_FOLDER:
            removed |= _remove_engine_files(entry.path, _DRIVER_FILE)
    try:
        os.rmdir(folder)
        removed = True
    except OSError:
        pass  # something of the player's is still in it
    return removed


def _abi(explicit=None):
    if explicit:
        return explicit
    import order1886

    return order1886.SHADER_CACHE_ABI


def title_cache_dir(state, title_id, abi=None, environ=None):
    """Where the runtime keys this edition's pipeline cache (see order1886.py's
    ORDER1886_GPU_USER_DIR); the engine adds 'cache/<engine_cache_name>' below it."""
    return Path(state) / 'gpu' / _abi(abi) / 'cache' / engine_cache_name(title_id, environ)


def ensure_cache_home(state, abi=None) -> Path:
    """Create the GPU cache home the launcher points ORDER1886_GPU_USER_DIR at.

    path_util.cpp falls back to the shared per-user directory (XDG / %APPDATA%
    shadPS4) when that path does not exist, which quietly breaks the promise
    that caches live with the package — and makes a shipped seed bundle
    unimportable. Always called before the runtime starts.
    """
    home = Path(state) / 'gpu' / _abi(abi)
    _check_ancestors(home / 'cache')
    (home / 'cache').mkdir(parents=True, exist_ok=True)
    return home


def migrate_shared_caches(state, log=print) -> int:
    """No longer adopts anything; kept so older callers keep working.

    v0.2.24-v0.2.27 copied the shared per-user cache (XDG / %APPDATA% shadPS4)
    into the package. That folder can only hold caches written by a different
    build: a pre-v0.2.24 package or a local engine build. Since v0.2.26 their
    shader metas are refused anyway (meta format 11), so adopting them gained
    nothing but their graphics-pipeline keys, and replaying foreign keys during
    WarmUp crashes RADV (SIGSEGV in CreateCachedGraphicsPipeline, exit 139) on
    every boot. The old folder is left untouched; the cache rebuilds by playing.
    """
    return 0


# Frames that put a host fault inside the boot-time pipeline-cache replay.
_WARMUP_FAULT_FRAMES = ('PipelineCache6WarmUp', 'PipelineCache::WarmUp',
                        'LoadGraphicsPipeline', 'CreateCachedGraphicsPipeline')


def _warmup_crash(report):
    """Recognize a fatal native error while the game is still starting."""
    if report.get('status') != 'failed' or not isinstance(report.get('log'), str):
        return False
    try:
        text = Path(report['log']).read_text(encoding='utf-8', errors='replace')
    except OSError:
        return False
    _, fault, backtrace = text.rpartition('Host fault')
    if fault and any(frame in backtrace for frame in _WARMUP_FAULT_FRAMES):
        return True
    # Windows can exit through the GPU assertion handler instead of emitting a
    # native backtrace. Ignore the same assertion after the presenter is ready.
    return (report.get('exit_code') == 23
            and 'Failed to create graphics pipeline:' in text
            and 'STOP: GPU library assertion failed' in text
            and 'GPU: window and Vulkan presenter ready' not in text)


def quarantine_crashed_cache(state, log=print, *, abi=None):
    """Set aside a pipeline cache whose replay crashed the previous boot.

    WarmUp replays every recorded pipeline before the first frame, so a single
    entry the driver cannot rebuild can crash subsequent launches. Move only the
    folder the crashed session used aside, as recorded in its report; without that
    record nothing is moved. A player's files in it move along and are never deleted;
    put back, they would be in reach of the engine's own cache reset. Keep the newest
    one for diagnosis.
    Returns the quarantine path or None.
    """
    import order1886_editions as editions

    state = Path(state).absolute()
    try:
        report = json.loads((state / 'logs' / 'last-run.json').read_text(encoding='utf-8'))
    except (OSError, ValueError, RecursionError):
        return None
    if not isinstance(report, dict):
        return None
    title_id = report.get('title_id')
    abi = _abi(abi)
    if report.get('shader_cache_abi') != abi:
        return None  # a different build's cache is not used on this launch
    if title_id not in editions.TITLE_IDS or not _warmup_crash(report):
        return None
    # The switches of the session that crashed, which may differ from this launch.
    environ = report.get('runtime_environment')
    if not isinstance(environ, dict) or not all(isinstance(value, str) for value in environ.values()):
        return None
    if environ.get('ORDER1886_PIPELINE_CACHE') == '0':
        return None  # that session ran without a cache
    cache = title_cache_dir(state, title_id, abi, environ)
    _check_ancestors(cache)
    if not cache.is_dir():
        return None
    run = ''.join(ch for ch in str(report.get('started_utc') or 'last') if ch.isalnum())
    target = cache.with_name(f'{title_id}.crashed-{run}')
    if target.exists():
        return None  # this crash was already handled; the cache here is newer
    os.replace(cache, target)
    log(f'order1886 cache: the last boot crashed replaying the {title_id} pipeline cache; '
        f'moved it to {target.name} so this launch rebuilds it')
    for old in cache.parent.glob(f'{title_id}.crashed-*'):
        if old == target or not re.fullmatch(r'\d{8}T\d{6,12}Z', old.name.partition('.crashed-')[2]):
            continue
        try:
            _check_ancestors(old)
            if old.is_dir():
                _remove_engine_files(old)
        except (OSError, ValueError) as error:
            log(f'order1886 cache: kept {old.name}: {error}')
    return target


def _sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def export_shader_cache_seed(cache: Path, out: Path, title_id: str, log=print, abi=None) -> Path:
    """Bundle a captured cache directory as <out>/blobs + <out>/bundle.json.

    Run against <state>/gpu/<abi>/cache/<engine_cache_name> after playing; the driver's
    own binary files (*.bin, keyed by the capturing device) are left out — every
    other blob is engine-SPIR-V and pipeline keys, which replay on any device
    whose Shader::Profile matches (the runtime enforces that at load). Never writes over
    anything: an earlier bundle in `out` has to be moved or deleted first.
    """
    cache, out = Path(cache), Path(out)
    if abi is None and cache.parent.name == 'cache' and cache.parent.parent.parent.name == 'gpu':
        abi = cache.parent.parent.name
    abi = _abi(abi)
    blobs = out / 'blobs'
    if not cache.is_dir():
        raise ValueError(f'No cache folder to export: {cache}')
    for existing in (blobs, out / 'bundle.json'):
        if os.path.lexists(existing):
            raise ValueError(f'{existing} already exists; choose another --out folder')
    blobs.mkdir(parents=True)
    files = {}
    for entry in sorted(cache.iterdir()):
        # Only engine files: driver pipeline binaries are keyed by the capturing driver, and
        # a player's own files are not for sharing. The profile is deliberately shipped: a
        # matching device replays the seed on its very first boot, and on a mismatching one the
        # engine's own CheckCacheProfile discards and rebuilds, exactly as with an empty cache.
        if not entry.is_file() or not _ENGINE_FILE.fullmatch(entry.name):
            continue
        shutil.copy2(entry, blobs / entry.name)
        files[entry.name] = _sha256(entry)
    manifest = {
        'title_id': title_id,
        'shader_cache_abi': abi,
        'cache_name': cache.name,
        'created_utc': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()),
        'files': files,
    }
    (out / 'bundle.json').write_text(json.dumps(manifest, indent=1), encoding='utf-8')
    log(f'shader cache seed: {len(files)} blobs -> {out}')
    return out


def import_shader_cache_seeds(state, install_root=None, log=print, abi=None) -> list:
    """Place shipped seed bundles into empty per-title caches, before first play.

    A bundle is <install>/shader-cache/<TITLE_ID>/{bundle.json,blobs/} written by
    export_shader_cache_seed. Imports are all-or-nothing per bundle (verified
    against the manifest hashes), go through a staging directory and a rename,
    and never touch a cache that already has a profile.bin (a real session ran
    there). An ABI-tagged bundle that does not match this build is refused.
    Returns one receipt dict per bundle seen.
    """
    import order1886_editions as editions

    abi = _abi(abi)
    state = Path(state).absolute()
    roots = [Path(install_root)] if install_root else []
    roots += [state.parent.parent, Path.cwd()]
    seed_home = next((root / 'shader-cache' for root in roots
                      if (root / 'shader-cache').is_dir()), None)
    receipts = []
    if seed_home is None:
        return receipts
    for bundle in sorted(p for p in seed_home.iterdir() if p.is_dir()):
        title_id = bundle.name
        receipt = {'title_id': title_id, 'bundle': str(bundle)}
        receipts.append(receipt)
        if title_id not in editions.TITLE_IDS:
            receipt['skipped'] = 'not a folder named after an edition of this game'
            continue
        manifest_path = bundle / 'bundle.json'
        if not manifest_path.is_file():
            receipt['skipped'] = 'no bundle.json'
            continue
        blobs = bundle / 'blobs'
        target = title_cache_dir(state, title_id, abi)
        # Unique, so the cleanup below can only ever remove this import's own copy.
        staged = target.with_name(f'{title_id}.importing-{uuid.uuid4().hex[:16]}')
        try:
            manifest = json.loads(manifest_path.read_text(encoding='utf-8'))
            if not isinstance(manifest, dict) or not isinstance(manifest.get('files'), dict):
                raise ValueError('bundle.json is not a seed bundle')
            if manifest.get('shader_cache_abi') != abi:
                raise ValueError(f"built for {manifest.get('shader_cache_abi')}")
            _check_ancestors(target)
            if manifest.get('cache_name', target.name) != target.name:
                raise ValueError(f"captured with other shader switches: {manifest['cache_name']}")
            if (target / 'profile.bin').exists():
                raise ValueError('cache already in use')
            if target.exists() and any(target.iterdir()):
                raise ValueError('cache folder is not empty')
            staged.mkdir(parents=True)
            for name, digest in manifest['files'].items():
                if not _ENGINE_FILE.fullmatch(name):
                    raise ValueError(f'seed bundle names a file the engine does not write: {name}')
                source = blobs / name
                if not source.is_file() or _sha256(source) != digest:
                    raise ValueError(f'seed bundle blob failed verification: {title_id}/{name}')
                shutil.copyfile(source, staged / name)  # not its read-only flag
            if target.exists():
                target.rmdir()
            os.replace(staged, target)
            receipt['imported'] = len(manifest['files'])
            log(f'shader cache seed: imported {receipt["imported"]} blobs for {title_id}')
        except (OSError, ValueError) as error:  # read-only media, bad manifest, failed hashes
            receipt['skipped'] = str(error) if isinstance(error, ValueError) \
                else f'import failed: {error}'
        finally:
            shutil.rmtree(staged, ignore_errors=True)
    receipt_path = state / 'gpu' / 'shader-cache-import.json'
    try:
        _check_ancestors(receipt_path)
        receipt_path.parent.mkdir(parents=True, exist_ok=True)
        receipt_path.write_text(json.dumps(receipts, indent=1), encoding='utf-8')
    except (OSError, ValueError):
        pass
    return receipts


def prepare_cache_for_launch(state, install_root=None, log=print, *, abi=None):
    """Prepare the current build's cache, then try its matching optional seed."""
    ensure_cache_home(state, abi)
    if quarantine_crashed_cache(state, log, abi=abi):
        return []  # a seed may be what crashed; this boot rebuilds from scratch
    try:
        return import_shader_cache_seeds(state, install_root, log, abi)
    except Exception as error:  # noqa: BLE001 - a broken seed must not stop the game
        log(f'order1886 cache: {error}')
        return []


def main(argv=None):
    """Capture or install a seed bundle without the launcher:

    export:  order1886_cache.py --export <state>/gpu/<abi>/cache/<engine_cache_name> \
                 --out <install>/shader-cache/<TITLE_ID>
    import:  order1886_cache.py --import --state <install>/user/order1886
    """
    import argparse

    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--export', type=Path, help='cache directory captured by playing')
    mode.add_argument('--import', dest='do_import', action='store_true',
                      help='import every bundle under <install>/shader-cache')
    parser.add_argument('--out', type=Path, help='bundle directory for --export')
    parser.add_argument('--title', help='TITLE_ID of the --export cache (its folder name)')
    parser.add_argument('--state', type=Path, help='launcher state dir (user/order1886)')
    parser.add_argument('--install', type=Path, help='package root holding shader-cache/')
    parser.add_argument('--abi', default=None, help='shader cache ABI (default: this build)')
    args = parser.parse_args(argv)
    if args.export:
        if not args.out or not args.title:
            parser.error('--export needs --out and --title')
        try:
            export_shader_cache_seed(args.export, args.out, args.title, abi=args.abi)
        except (OSError, ValueError) as error:
            parser.error(str(error))
    else:
        if not args.state:
            parser.error('--import needs --state')
        receipts = import_shader_cache_seeds(args.state, args.install, abi=args.abi)
        for receipt in receipts:
            print(json.dumps(receipt))
        if not receipts:
            print('no bundles under <install>/shader-cache')


if __name__ == '__main__':
    main()
