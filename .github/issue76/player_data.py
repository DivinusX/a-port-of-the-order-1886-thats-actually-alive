"""Disposable player data for the updater test: synthetic settings, saves and a v0.2.66 overlay."""
import json, os, sys
from pathlib import Path

state = Path(sys.argv[1]) / 'user' / 'order1886'
saves = state / 'savedata' / '1' / 'CUSA00035'
for name in ('Profile', 'Playthrough00', 'Playthrough01'):
    (saves / name).mkdir(parents=True, exist_ok=True)
    (saves / name / 'data.bin').write_bytes(os.urandom(64 * 1024))
    (saves / (name + '.sce_sys')).mkdir(exist_ok=True)
    (saves / (name + '.sce_sys') / 'param.bin').write_bytes(os.urandom(1024))
(state / 'settings.json').write_text(json.dumps({
    'game_dir': 'D:/i76/game', 'display_mode': 'windowed', 'mods_enabled': True, 'mod_order': ['One'],
    'button_prompts': 'xbox', 'show_fps': False, 'game_menu': True}, indent=2), encoding='utf-8')
(state / 'runtime.ini').write_text('display_mode=windowed\nshow_fps=0\n', encoding='utf-8')
legacy = state / 'mod-overlays'
generation = legacy / ('overlay-' + 'c' * 32)
(generation / '_data').mkdir(parents=True)
(legacy / '.order1886-owned').write_text('The Order: 1886 asset overlays v1\n', encoding='utf-8')
(generation / '_data' / 'asset').write_bytes(os.urandom(4096))
(legacy / 'active.json').write_text(json.dumps({'active': generation.name}), encoding='utf-8')
print('player files:', sum(1 for p in state.rglob('*') if p.is_file()))
