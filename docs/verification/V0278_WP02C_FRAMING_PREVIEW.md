# V0278 WP-02C — Framing previews (launcher + F1)

Visual previews for the existing aspect-ratio controls completed in WP-02B. Vert+ field of view:
PR #78 by Oreo81 (restored in WP-02).

## Surfaces
- **Launcher** (authentic UI `launcher-go/order1886-frontend`, unchanged layout): Graphics > Display >
  Framing row gains a compact preview of the **requested** profile, the running profile from the
  worker snapshot (`framing.effective`), "Restart the game to apply this framing." when they differ,
  and **View comparison** (dialog with both captures + attribution).
- **F1** (`gpu/shim/ps4_overlay.cpp`, unchanged layout): the Cinematic framing row's right-hand
  information panel shows the requested framing under the existing requested/effective note and
  Restart badge; **View comparison (Tab or Triangle/Y)** chip (keyboard, controller, mouse).

## Assets (technical previews, real captures)
Source: owner OQ-07 gameplay screenshots (1936x1112, Whitechapel courtyard, same position), Original
and Vert+. The same horizontal crop (client x 120–1920) removes the window title bar and an unrelated
desktop overlay (x<118) from both, so both cover the same horizontal view. Original: the captured
2.39:1 band is trimmed to an exact 2.400:1 band (1800x750) and placed in the game's black bars in a
16:9 frame. Vert+: centred 16:9 crop of the client area. No pixels repainted.

| File | Size | Use |
|---|---|---|
| `launcher-go/order1886-frontend/assets/framing-original.jpg` | 960x540, 57 KB | launcher |
| `launcher-go/order1886-frontend/assets/framing-vertplus.jpg` | 960x540, 71 KB | launcher |
| `gpu/shim/assets/framing-original.png` | 384x216, 95 KB | F1 (embedded) |
| `gpu/shim/assets/framing-vertplus.png` | 384x216, 125 KB | F1 (embedded) |

No generated comparison artwork is used.

## Engineering
- F1 pictures are embedded into libps4gpu at configure time (CMake → generated .cpp), so Linux and
  Windows packages carry them without new files; launcher pictures ship inside the launcher via the
  existing `frontend/dist` embed (Linux workflow and `packaging/windows/order1886-go-build.ps1` both
  stage `order1886-frontend`).
- Decoded once with the existing `Ps4Png` decoder and uploaded once as registered `ImTextureData`
  (the save-list picture path) when the panel first shows them; kept for the session (2 × 384x216
  RGBA). No per-frame decode or upload; sizes scale with the menu's DPI factor.
- Tests: `framing-preview-test` (production decoder, size, band geometry; Linux and Windows lists),
  `tests/test_order1886_framing_preview.py` (launcher pictures' geometry, size budget, catalogue).
