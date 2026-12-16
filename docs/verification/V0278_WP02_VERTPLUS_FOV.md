# V0278 WP-02 — PR #78 True Vert+ FOV Restoration (16:9)

**Branch:** `research/v0278-vertplus` (base `bf425d0`, v0.2.77)
**Scope:** restore the silently dropped PR #78 (Oreo81, `4120a55`, merged at `b7714e0`, lost at
lineage-join merge `7a43f40`) with the hardening required by the Phase 0 audit, plus recovery of
DivinusX's unit tests from `origin/test/pr78-vert-fov`.

## What shipped

`scripts/order1886_display.py`:
- `FOV_FIX_VERSION = 1`, `FOV_ORIGINAL` (0.5625), `FOV_16X9` (0.759375 = 0.5625 × 2.4 ÷ 16/9),
  7 `FOV_SITES` doubles, 3 prefix-guarded `ASPECT_FLOAT_SITES` (`2.4f → 16/9f`), `FLOAT_2_4`/
  `FLOAT_16X9` — byte-identical site table to PR #78; Oreo81's derivation comment preserved.
- `recipe('16:9')` gains `fov_fix_version` → `recipe_sha256('16:9')` changes → stale v0.2.77
  Hor- `prepared.json`/`boot-linked.bin` caches invalidate automatically via
  `order1886.py::prepare_game`. `recipe('original')` is byte-for-byte unchanged.
- `apply_fov_fix(data, start, size)`: all-or-nothing across all 10 sites; accepts original or
  already-patched bytes (idempotent); on any mismatch changes nothing and reports the RVAs;
  hardened beyond PR #78 with prefix bounds guards (`rva < len(prefix)` / `rva > size`) so the
  prefix slice can never wrap negative.
- `apply_prepared`: 16:9 only; file written only when bytes actually change; `0x147f5d0` (the
  back-conversion double) intentionally never touched.
- Pre-existing baseline defect fixed: `original` + missing derived image now returns the profile
  without reading/creating the file (`test_original_profile_never_touches_missing_derived_image`
  errored with `FileNotFoundError` at the baseline). `original` still applies `UI_SITES`
  (glyph fix) on existing images.

`tests/test_order1886_display.py` (+4 tests, DivinusX's PR-branch tests recovered and adapted,
plus one new cache-invalidation test): apply-once + idempotence (`changed_sites=10` then `0`),
single-site mismatch keeps the aspect patch and changes no FOV bytes, `original` framing carries
no `fov_fix`/`fov_fix_version`, `FOV_FIX_VERSION` bump changes `recipe_sha256('16:9')` but not
`recipe_sha256('original')`.

`.github/workflows/order1886-go-linux-package.yml`: `test_order1886_display.py` and
`test_order1886_prepatched_source.py` added to the focused-regression loop (the display suite was
previously executed by no workflow).

## Verification (Linux)

- `python3 -m unittest discover -s tests -p test_order1886_display.py`: **9/9 OK** (incl. the
  previously failing missing-image test).
- Consumer suites: `test_order1886.py` 37, `test_order1886_prepatched_source.py` 8,
  `test_order1886_frame_rate.py` 15, `test_order1886_patches.py` 22,
  `test_order1886_post_effects.py` 10 (1 skip), `test_order1886_run_report.py` 3,
  `test_order1886_game_language.py` 5, `test_order1886_resolution.py` 7 — **all OK**.
- Signature validity against real CUSA00785 01.02 `eboot.bin` (read-only): 11/11 sites verified
  in Phase 0 (`V278-CP-000/001`), zero RVA overlap with `UI_SITES` or Native Mouse hooks.

## Attribution & provenance

- FOV site table, derivation and comments: **Oreo81**, PR #78 (`4120a55`, 2026-11-29), itself
  ported from `saxons-kicks/theorder1886-port` (`TheOrder1886-Orbis.xml` "Aspect Ratio - 16:9").
- Unit-test contract: **DivinusX** (`72627ee`, `4118fea`, `9c74a8c` on `test/pr78-vert-fov`).
- Loss mechanism: lineage-join merge `7a43f40` took production lineage wholesale (CP-182);
  restoration adds guards and recipe versioning absent from the original PR.

## Open items / residual risk

- **Owner qualification outstanding (gate NOT waived):** OQ-03 same-scene FOV proof (horizontal
  coverage unchanged, vertical expanded), OQ-04 HUD/menus/ADS/cinematics/QTE at 16:9 Vert+ and
  Original, OQ-05 Native/Legacy Mouse interaction. 21:9/32:9 behavior follows the engine's
  aspect handling; this patch targets 16:9 framing only — ultrawide presentations remain
  owner-observed items.
- Prepatched dumps: a dump with baked-in Vert+ constants selecting `original` framing reverts
  the aspect instruction at `0x44ce86` but PR #78 semantics leave FOV doubles as found; recorded
  as known behavior (matches the original PR contract), not silently changed.
- Independent review: performed by a separate OMP reviewer subagent (disclosed: not a human
  reviewer); findings recorded in the campaign evidence directory.

v0.2.78 remains STRICT NO-GO for publication; no push/merge/tag performed.
