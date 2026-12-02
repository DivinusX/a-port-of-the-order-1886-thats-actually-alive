# SPDX-License-Identifier: GPL-2.0-or-later
"""Order asset overlays, adapted from Jgamrot/bloodborne_pc scripts/mods.py.

Donor: 52e4988f54b0626447563874bf8695633b1a4302, GPL-2.0-or-later.
Reuses the donor's mirrored-directory/link-and-copy overlay and ordered replacement
approach. Order permits only _data and its required archivemap.bin asset index.
Unlike the donor, new mods are disabled, directory links are refused, replacement
files are copied, and read-only source attributes are never changed for cleanup.
"""
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import stat
import uuid

OWNER = 'The Order: 1886 asset overlays v1\n'
# v2 (#76): overlays hold the replaced files and links to the original folders and files. They
# live in their own folder, so an older launcher (an update rollback) never meets a link it would
# refuse; v1 full mirrors in mod-overlays are removed by this version once the game is valid.
OWNER_V2 = 'The Order: 1886 asset overlays v2\n'
LEGACY_STORE = 'mod-overlays'
STORE = 'mod-overlays-v2'
FREE_MARGIN = 256 << 20  # what a copy fallback leaves free on the drive
GENERATION = re.compile(r'overlay-[0-9a-f]{32}\Z')
EXECUTABLE_SUFFIXES = {'.exe', '.dll', '.prx', '.sprx', '.elf', '.self', '.so', '.bat', '.cmd', '.ps1'}


def _component(name):
    if (not isinstance(name, str) or not name or name in ('.', '..') or name[-1] in '. '
            or any(ord(c) < 32 or c in '/\\:*?"<>|' for c in name)
            or name.split('.')[0].upper() in {'CON', 'PRN', 'AUX', 'NUL',
                                            *(f'COM{i}' for i in range(1, 10)),
                                            *(f'LPT{i}' for i in range(1, 10))}):
        raise ValueError(f'Invalid mod path component: {name!r}')


def _stat(path):
    info = path.lstat()
    if stat.S_ISLNK(info.st_mode) or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        raise ValueError(f'Links and reparse points are not supported: {path}')
    if not (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode)):
        raise ValueError(f'Not a regular file or directory: {path}')
    return info


def safe_path(path):
    """Check before resolving, so a selected junction cannot hide its redirection."""
    path = Path(path).absolute()
    for ancestor in (*reversed(path.parents), path):
        try:
            _stat(ancestor)
        except FileNotFoundError:
            pass
    return path.resolve()


def resolve_root(root, installation):
    """Saved relative mod paths use the installation, independent of process CWD."""
    if not isinstance(root, (str, Path)):
        raise ValueError('Mods folder must be a path.')
    if not str(root):
        return ''
    path = Path(root)
    return safe_path(path if path.is_absolute() else Path(installation) / path)


def _entries(folder, tolerate_case=False):
    entries, seen = [], set()
    for path in folder.iterdir():
        _component(path.name)
        key = path.name.casefold()
        if key in seen:
            # Mixed-case dumps are real: an update extraction can leave PS4/ beside
            # the base game's ps4/ (runtime_file.c fold_case() reads both at runtime).
            # Enumerating such an original game is safe on case-sensitive filesystems;
            # mod folders keep the strict rule so two mods cannot fight by case alone.
            if not tolerate_case:
                raise ValueError(f'Ambiguous filename case in {folder}: {path.name}')
        else:
            seen.add(key)
        entries.append((path, _stat(path)))
    return sorted(entries, key=lambda item: item[0].name.casefold())


def _tree(folder, tolerate_case=False):
    for path, info in _entries(folder, tolerate_case):
        yield path, info
        if stat.S_ISDIR(info.st_mode):
            yield from _tree(path, tolerate_case)


def discover(root):
    root = safe_path(root)
    if not root.is_dir():
        raise ValueError(f'Mods folder not found: {root}')
    return [path.name for path, info in _entries(root) if stat.S_ISDIR(info.st_mode)]


def validate_config(root, enabled, order):
    if type(enabled) is not bool or not isinstance(order, list) or not isinstance(root, (str, Path)):
        raise ValueError('Mods require a boolean enabled flag and an ordered list of folder names.')
    names = set()
    for name in order:
        _component(name)
        if name.casefold() in names:
            raise ValueError(f'Duplicate or ambiguous mod name: {name}')
        names.add(name.casefold())
    if not enabled or not order:
        return []
    if not isinstance(root, (str, Path)) or not str(root):
        raise ValueError('Choose a mods folder before enabling mods.')
    available = discover(root)
    for name in order:
        if name not in available:
            raise ValueError(f'Selected mod folder is missing or has different case: {name}')
    return [(name, safe_path(Path(root) / name)) for name in order]


def mod_files(folder):
    files = []
    for source, info in _tree(folder):
        relative = source.relative_to(folder)
        first = relative.parts[0].casefold()
        directory = stat.S_ISDIR(info.st_mode)
        if first != '_data' and not (first == 'archivemap.bin' and len(relative.parts) == 1 and not directory):
            if len(relative.parts) == 1 and not directory and source.name.casefold() in ('readme.txt', 'readme.md', 'license.txt', 'license.md'):
                continue
            raise ValueError(f'Only _data assets and archivemap.bin may be replaced: {source}')
        if directory:
            continue
        if source.suffix.casefold() in EXECUTABLE_SUFFIXES or source.name.casefold() == 'eboot.bin':
            raise ValueError(f'Executable replacement is unsupported: {source}')
        with source.open('rb') as stream:
            if stream.read(4).startswith((b'MZ', b'\x7fELF', b'\x4f\x15\x3d\x1d')):
                raise ValueError(f'Executable content is unsupported: {source}')
        files.append((relative, source))
    if not files:
        raise ValueError(f'No supported asset files in mod: {folder.name}')
    return files


def plan(game, root, enabled, order):
    selected = validate_config(root, enabled, order)
    if not selected:
        return [], []
    game = safe_path(game)
    known = {}
    for path, info in _tree(game, tolerate_case=os.name != 'nt'):
        relative = path.relative_to(game)
        known.setdefault(relative.as_posix().casefold(), []).append(
            (relative, stat.S_ISDIR(info.st_mode)))
    replacements, conflicts, owners = [], [], {}

    def canonicalize(relative):
        """Where a replacement lands in the mirror: the exact spelling wins (the guest
        opens it and runtime fold_case() finds it); a component missing in the written
        case folds to its unique same-branch variant, as before; a variant living under
        the sibling of a case-duplicated tree, or nothing at all, keeps the written
        spelling instead of jumping into the other branch."""
        canonical, tail = Path(), None
        for index, component in enumerate(relative.parts):
            candidate = (tail if tail is not None else canonical) / component
            if tail is not None:
                tail = candidate
                continue
            key = candidate.as_posix().casefold()
            directory = index < len(relative.parts) - 1
            variants = known.setdefault(key, [])
            exact = next((v for v in variants if v[0] == candidate), None)
            if exact:
                if exact[1] != directory:
                    raise ValueError(f'File/directory conflict: {relative}')
                canonical = candidate
                continue
            same_branch = [v for v in variants if v[0].parent == canonical]
            if len(same_branch) == 1:
                if same_branch[0][1] != directory:
                    raise ValueError(f'File/directory conflict: {relative}')
                canonical = same_branch[0][0]
                continue
            tail = candidate
            variants.append((candidate, directory))
        return canonical if tail is None else tail

    for name, folder in selected:
        for relative, source in mod_files(folder):
            canonical = canonicalize(relative)
            key = canonical.as_posix().casefold()
            if key in owners:
                conflicts.append((canonical.as_posix(), owners[key], name))
            owners[key] = name
            replacements.append((canonical, source))
    return replacements, conflicts


def _is_link(info):
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def _share_file(link, target, info):
    """Make link read target without a copy: (kind, None), or (None, why a copy is needed).

    Safe because nothing writes through the overlay: the runtime refuses every write below
    /app0 (runtime_file.c game_path), and a replacement only ever lands in a real directory as a
    new file. Windows keeps the donor rule for read-only originals: a hard link shares the
    read-only attribute, so removing the link later would need a chmod of the original.
    """
    if os.name != 'nt' or info.st_mode & stat.S_IWRITE:
        try:
            os.link(target, link)
            return 'hard links', None
        except OSError as error:
            reason = f'hard links are not possible here ({error.strerror or error})'
    else:
        reason = 'the original files are read-only'
    try:
        os.symlink(target, link)  # Windows: only with Developer Mode or as administrator
        return 'symbolic links', None
    except (OSError, NotImplementedError):
        return None, reason


def _link_directory(link, target):
    """A link to an unchanged original folder, or None. Junctions need no privilege on Windows."""
    if os.name == 'nt':
        try:
            import _winapi
            _winapi.CreateJunction(str(target), str(link))
            return 'folder junctions'
        except (ImportError, AttributeError, OSError):
            pass
    try:
        os.symlink(target, link, target_is_directory=True)
        return 'folder links'
    except (OSError, NotImplementedError):
        return None


def _owned_root(state, create=False, name=LEGACY_STORE, owner=OWNER):
    root = safe_path(Path(state) / name)
    if not root.exists():
        if not create:
            return None
        root.mkdir()
    marker = root / '.order1886-owned'
    if not any(root.iterdir()) and create:
        marker.write_text(owner, encoding='utf-8')
    if not marker.is_file() or _stat(marker).st_nlink != 1 or marker.read_text(encoding='utf-8') != owner:
        raise ValueError(f'Not an owned Order mod overlay folder: {root}')
    for path, info in _entries(root):
        if GENERATION.fullmatch(path.name) and stat.S_ISDIR(info.st_mode):
            continue
        if path.name not in ('.order1886-owned', 'active.json', 'active.tmp') or not stat.S_ISREG(info.st_mode) or info.st_nlink != 1:
            raise ValueError(f'Unexpected overlay entry: {path}')
    _active_record(root)
    return root


def _active_record(root):
    """{'active': generation} (v1), plus 'key' (v2: what the generation was built from)."""
    active = root / 'active.json'
    if not active.exists():
        return {}
    value = json.loads(active.read_text(encoding='utf-8'))
    allowed = {'active'} if root.name == LEGACY_STORE else {'active', 'key'}
    if (not isinstance(value, dict) or 'active' not in value or not set(value) <= allowed
            or not isinstance(value['active'], str) or not GENERATION.fullmatch(value['active'])
            or not isinstance(value.get('key', ''), str)):
        raise ValueError('Malformed active mod overlay record.')
    return value


def _remove(root, directory):
    """Legacy (v1) generations: real files and folders only, so a redirect means tampering."""
    if directory.parent != root or not GENERATION.fullmatch(directory.name) or safe_path(directory) != directory:
        raise ValueError(f'Refusing overlay cleanup outside owned storage: {directory}')
    # Case collisions are allowed here: this generation is ours to delete, and it was built
    # from a mixed-case dump (PS4/ beside ps4/). Only redirects are rejected before removal.
    list(_tree(directory, tolerate_case=True))
    shutil.rmtree(directory)  # Never chmod: a hard link can share source attributes.


def _cleanup(root, keep=None):
    directories = [path for path in root.iterdir() if GENERATION.fullmatch(path.name) and path != keep]
    for directory in directories:
        list(_tree(directory, tolerate_case=True))
    for directory in directories:
        _remove(root, directory)
    if keep is None:
        (root / 'active.json').unlink(missing_ok=True)
    (root / 'active.tmp').unlink(missing_ok=True)


def _unlink_tree(path):
    """Delete a v2 generation without following anything: a link (symbolic, junction, or one
    planted later) is removed as a link, so its target is never visited, never chmod'ed."""
    info = path.lstat()
    if _is_link(info):
        try:
            os.unlink(path)
        except OSError:
            if os.name != 'nt':
                raise
            os.rmdir(path)  # a directory junction or symbolic link: removes only the link
    elif stat.S_ISDIR(info.st_mode):
        for child in list(path.iterdir()):
            _unlink_tree(child)
        os.rmdir(path)
    else:
        os.unlink(path)


def _remove_generation(root, directory):
    if directory.parent != root or not GENERATION.fullmatch(directory.name) or safe_path(directory) != directory:
        raise ValueError(f'Refusing overlay cleanup outside owned storage: {directory}')
    _unlink_tree(directory)


def _remove_generations(root, keep=None):
    for directory in [path for path in root.iterdir() if GENERATION.fullmatch(path.name) and path != keep]:
        _remove_generation(root, directory)
    if keep is None:
        (root / 'active.json').unlink(missing_ok=True)
    (root / 'active.tmp').unlink(missing_ok=True)


def _size(count):
    return f'{count / 1e9:.1f} GB' if count >= 1e9 else f'{max(1, round(count / 1e6)) if count else 0} MB'


def _same_bytes(first, second):
    """Byte-for-byte comparison. Not filecmp: the frozen worker bundles only the standard modules
    its analysed code imports, and scripts/ are data to PyInstaller (CI smoke, v0.2.67-rc2)."""
    with open(first, 'rb') as a, open(second, 'rb') as b:
        while True:
            block = a.read(1 << 20)
            if block != b.read(1 << 20):
                return False
            if not block:
                return True


def _legacy_unrecoverable(generation, game, replacements):
    """Why removing a v1 generation could lose data, or None when every file is regenerable.

    A file may go only when it is a hard link to the current game file at the same path (no data
    of its own), or a byte-identical copy of that game file or of the current replacement for
    that path. Anything else (a file the player put there, an asset of a mod no longer selected,
    a copy that differs from the game) keeps the whole generation. Links were never part of a v1
    generation, so _tree refuses any link or reparse point before a byte is compared.
    """
    sources = {relative.as_posix(): source for relative, source in replacements}  # last one wins
    for path, info in _tree(generation, tolerate_case=True):
        if not stat.S_ISREG(info.st_mode):
            continue
        relative = path.relative_to(generation).as_posix()
        original = game / relative
        try:
            if os.path.samefile(path, original):
                continue
        except OSError:
            pass
        for candidate in (original, sources.get(relative)):
            if (candidate is not None and candidate.is_file() and candidate.stat().st_size == info.st_size
                    and _same_bytes(path, candidate)):
                break
        else:
            return f'{relative} is neither part of the current game folder nor of the selected mods'
    return None


def _remove_legacy(state, game, replacements, log):
    """Remove full-copy overlays of v0.2.66 and earlier (user/order1886/mod-overlays, #76).

    Runs under the caller's session lock, after the v2 overlay was published (or when none is
    needed), so no runtime can be using a v1 generation. Only the launcher-owned folder
    (_owned_root: marker, generation names, no other entries) is touched, and a generation goes
    only when every file in it is regenerable (_legacy_unrecoverable). Otherwise it stays, the
    reason is logged, and play continues. An interrupted removal leaves owned leftovers that the
    next run checks and removes the same way.
    """
    try:
        owned = _owned_root(state)
        if owned is None:
            return
        generations = [path for path in owned.iterdir() if GENERATION.fullmatch(path.name)]
        if not generations:
            _cleanup(owned)  # a stale active.json or active.tmp only
            return
        log(f'Mod overlay: checking {len(generations)} overlay(s) from an earlier version before removing them.')
        copied = 0
        for generation in generations:
            reason = _legacy_unrecoverable(generation, game, replacements)
            if reason:
                log(f'Mod overlay: left {owned} in place because {reason}. Delete it yourself once you '
                    'no longer need it; the game folder and saves do not depend on it.')
                return
            copied += sum(info.st_size for _, info in _tree(generation, tolerate_case=True)
                          if stat.S_ISREG(info.st_mode) and info.st_nlink == 1)
        _cleanup(owned)
    except (OSError, ValueError) as error:
        log(f'Mod overlay: left {Path(state) / LEGACY_STORE} in place: {error}')
        return
    log(f'Mod overlay: removed {len(generations)} overlay(s) from an earlier version '
        f'({_size(copied)} of them were copies, not links).')


def _key(game, replacements, touched):
    """What a generation depends on: the game folders it reads beside replaced files, and the
    replacement sources. Unchanged folders are links, so their content cannot go stale."""
    def fact(path):
        info = path.stat()
        return [info.st_size, info.st_mtime_ns, info.st_ino]
    listings = {}
    for relative in sorted(touched, key=lambda path: path.as_posix()):
        folder = game / relative
        if folder.is_dir():
            listings[relative.as_posix()] = sorted([entry.name, entry.is_dir(), *fact(entry)] for entry in folder.iterdir())
    record = {'layout': 2, 'game': str(game), 'folders': listings,
              'replacements': [[relative.as_posix(), str(source), *fact(source)] for relative, source in replacements]}
    return hashlib.sha256(json.dumps(record, sort_keys=True).encode('utf-8')).hexdigest()


def _materialize(game, overlay, replacements):
    """Real folders only where a file is replaced; everything else points at the original."""
    replaced = {relative for relative, _ in replacements}
    touched = {parent for relative in replaced for parent in relative.parents}
    shared, copies = Counter(), []

    def walk(relative, whole):
        (overlay / relative).mkdir(exist_ok=True)
        folder = game / relative
        if not folder.is_dir():
            return  # a folder a mod adds
        for source, info in _entries(folder, tolerate_case=os.name != 'nt'):
            child = relative / source.name
            target = overlay / child
            if stat.S_ISDIR(info.st_mode):
                if whole or child in touched:
                    walk(child, whole)
                elif kind := _link_directory(target, source):
                    shared[kind] += 1
                else:
                    walk(child, True)  # no folder links here: share the files one by one
            elif child not in replaced:
                kind, reason = _share_file(target, source, info)
                if kind:
                    shared[kind] += 1
                else:
                    copies.append((target, source, info.st_size, reason))

    walk(Path('.'), False)
    return shared, copies, touched


def build_overlay(game, state, root='', enabled=False, order=None, extra=(), log=None):
    """Build under the caller's Order session_lock; publish only a complete generation.

    The backend owns the lock through preparation, this call, and runtime exit.
    Read-only UI discovery/planning never creates or removes an overlay. extra holds
    (path relative to the game, generated file) pairs the backend owns, such as the selected
    button prompts; they are applied after the enabled mods and so take priority.

    The overlay holds copies of the replaced files only. Unchanged folders are links to the
    original folders and the other files of a folder with a replacement are hard or symbolic
    links; a file is copied only where no link is possible, after a free-space check (#76).
    An identical game folder and mod list reuses the published generation.
    """
    log = log or (lambda line: None)
    game, state = safe_path(game), safe_path(state)
    if state == game or game in state.parents:
        raise ValueError('Mod overlay state must be outside the original game folder.')
    for name in (STORE, LEGACY_STORE):
        destination = state / name
        if game == destination or game in destination.parents or destination in game.parents:
            raise ValueError('The game folder must not overlap managed mod overlay storage.')
    replacements, _ = plan(game, root, enabled, [] if order is None else order)
    mod_files_present = bool(replacements)
    replacements = replacements + [(Path(relative), safe_path(source)) for relative, source in extra]
    if not replacements:
        owned = _owned_root(state, name=STORE, owner=OWNER_V2)
        if owned:
            _remove_generations(owned)
        _remove_legacy(state, game, replacements, log)
        return game
    if mod_files_present:
        mod_root = safe_path(root)
        for name in (STORE, LEGACY_STORE):
            destination = state / name
            if (destination == mod_root or destination in mod_root.parents or mod_root in destination.parents
                    or mod_root == game or game in mod_root.parents or mod_root in game.parents):
                raise ValueError('Game, mods, and overlay folders must not contain one another.')
    owned = _owned_root(state, create=True, name=STORE, owner=OWNER_V2)
    touched = {parent for relative, _ in replacements for parent in relative.parents}
    key = _key(game, replacements, touched)
    record = _active_record(owned)
    current = owned / record['active'] if record else None
    if current is not None and record.get('key') == key and current.is_dir() and not _is_link(current.lstat()):
        _remove_generations(owned, keep=current)
        _remove_legacy(state, game, replacements, log)
        log('Mod overlay: game folder and mods unchanged; reusing the overlay.')
        return current
    overlay = owned / ('overlay-' + uuid.uuid4().hex)
    overlay.mkdir()
    try:
        shared, copies, _ = _materialize(game, overlay, replacements)
        if copies:
            needed = sum(size for _, _, size, _ in copies)
            if shutil.disk_usage(overlay).free < needed + FREE_MARGIN:
                _remove_legacy(state, game, replacements, log)  # verified regenerable; may hold the space
            free = shutil.disk_usage(overlay).free
            if free < needed + FREE_MARGIN:
                raise ValueError(f'The mod overlay has to copy {len(copies)} game files ({_size(needed)}) '
                                 f'because {copies[0][3]}, and leaves {_size(FREE_MARGIN)} free on the drive, '
                                 f'but only {_size(free)} is free in {state}. '
                                 'Free some space, or keep the game folder and this installation on the same drive.')
            for target, source, _, _ in copies:
                shutil.copyfile(source, target)
        for relative, source in replacements:
            target = overlay / relative
            # Never write through a link: every folder down to the replacement is our own.
            folder = overlay
            for part in relative.parts[:-1]:
                folder = folder / part
                if folder.is_symlink() or folder.exists():
                    info = folder.lstat()
                    if _is_link(info) or not stat.S_ISDIR(info.st_mode):
                        raise ValueError(f'Refusing to write a replacement through a link: {relative}')
                else:
                    folder.mkdir()
            if target.exists() or target.is_symlink():
                if _is_link(target.lstat()):
                    raise ValueError(f'Refusing to replace a link: {relative}')
                target.unlink()
            safe_path(source)
            _stat(source)
            shutil.copyfile(source, target)
        temporary = owned / 'active.tmp'
        temporary.write_text(json.dumps({'active': overlay.name, 'key': key}), encoding='utf-8')
        temporary.replace(owned / 'active.json')
    except BaseException:
        _remove_generation(owned, overlay)
        raise
    _remove_generations(owned, keep=overlay)
    _remove_legacy(state, game, replacements, log)
    detail = ', '.join(f'{count} {kind}' for kind, count in sorted(shared.items())) or 'nothing'
    copied = f'; {len(copies)} files copied ({_size(sum(c[2] for c in copies))}) because {copies[0][3]}' if copies else ''
    log(f'Mod overlay: {len(replacements)} replaced files; shared with the original game: {detail}{copied}.')
    return overlay
