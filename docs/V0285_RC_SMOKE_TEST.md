# Owner-Controlled `v0.2.85-rc` Smoke Test (~10 min)

Run on an isolated copy of player saves (do **not** alter production `v0.2.84` install).

1. **Default ON (Level 2, `0.25` compensation, 4 workers):**
   - Launch `order1886-runtime.exe` with no `ORDER1886_SHADER_LOOKAHEAD` override.
   - Confirm log contains: `ps4: shader look-ahead ready (level 2, 4 workers, compensation 1/4)`.
   - Verify: CLARITY fixes intact, Native Mouse aiming responsive, F1 menu & existing hotkeys work, cinematics/audio/QTEs clean, first-visit scene loads fast with no missing/black geometry, clean `Alt+F4` exit (`0`), no `.tmp` cache files.
2. **Rollback verification (`ORDER1886_SHADER_LOOKAHEAD=0`):**
   - Launch once with `ORDER1886_SHADER_LOOKAHEAD=0`.
   - Confirm log contains: `ps4: shader look-ahead disabled (ORDER1886_SHADER_LOOKAHEAD=0)`.
   - Confirm identical cache compatibility and rendering with zero errors.
3. Report PASS/FAIL for both checks before authorizing any push, tag, or release.
