# NM-5 camera context matrix (baseline e5b64a42)

Columns: how `camera_hook` + `runtime_pad` treat the mouse when the view is active.
Evidence codes: SRC = read in this baseline; TEST = unit coverage; HIST = prior owner/trace
records; OPEN = unmeasured.

| Context | Detection (gate) | Mouse outcome | Stick | Evidence |
|---|---|---|---|---|
| Normal look (third-person) | `b[0]≈1` (`guest_accepts_look`) | native applied 1× | suppressed (native owns) | SRC+TEST+HIST |
| Weapon ADS covered | settled (0,1,0), flags 0x2c+0x40/0x80 | native × ADS multiplier | suppressed | SRC+TEST+HIST (NM-4.2) |
| Weapon ADS open | flags 0x2c + a0 ≈ −0.07; entry via chain/`weapon_aim_blend` | native × ADS | suppressed | SRC+TEST+HIST (NM-4.3/R4) |
| Throw (grenade) aim | flags 0x0c + a0 ≈ −0.80 | native × ADS | suppressed | SRC+TEST+HIST (R2) |
| Constrained aim | flags 0x1c + settings (−0.5,−0.4) | native × ADS | suppressed | SRC+TEST (E-A18/19) |
| Aim entry/release blends | chain + endpoint proof | lerped native | suppressed | SRC+TEST+HIST (NM-4.4) |
| Blacksight aim cam | flags 0x1c/0x11c, a0 ∈ (−1.8,−0.9) | **hand-off** to stick | stick steers; mouse drives stick | SRC+TEST+HIST (R1) |
| Focus/zoom (Examine, post-focus) | flags 0x0c/0x1c, a0 ≈ −0.20, +entry/release blends | **hand-off** to stick | as above | SRC+TEST+HIST (BUG-01/03/04) |
| Camera idle (Turning Point, loading) | no yaw update > 0.25 s | **hand-off** to stick | pad feeds mouse→stick | SRC+TEST+HIST (BUG-01, C1) |
| Pause / title | integrators not called; host stale-discards | nothing applied | n/a | HIST (E-P1) |
| F1 / text / Esc / focus loss | host `SetArmed(false)`, motion discarded | nothing applied | n/a | SRC (window.cpp) |
| Original game menus | NM-5C menu pointer (cursor, stock actions) | cursor clicks | coexist | SRC+TEST+HIST (16/16, 12/12, 8/8) |
| **Essex M84 telescopic scope (NM5-R01)** | **MEASURED (NM-5B):** integrators keep firing with **all response weights = 0**, `input+0x314 = 0x0000`(+stick bits), `a0 = 0` → every gate rejects | **CONFIRMED H1: taken-and-discarded each update, no hand-off ⇒ mouse dead** | works — arrow/stick steps visible in the same rejected frames (owner + trace) | TRACE session-20261220T030929Z 308.2–421.8 s, 6 782 frames |
| **TS-28 Monocular (NM5-R02)** | **MEASURED (NM-5B):** same zero-weight muted state, `input+0x314 = 0x0000/0x0010` (restricted bit), `a0 = 0` | **CONFIRMED H1 (same mechanism, own signature)** | works — 228 stick-step frames while rejected; committed yaw swept 1.37 rad under arrow control | TRACE same file 605.6–684.1 s, 3 080 frames |
| L2 Examine camera blend (other cam in) | this controller weight 0 → gates closed, take still drains | covered by focus hand-off when a0 −0.20; other blends OPEN | — | HIST partial (E-D19) |
| QTE / cinematic cameras | never verified in native mode (§7.3) | unknown; stale-discard presumed | works | OPEN — protected regressions, do not touch unasked |
| Weapon wheel | NM-6-R2 deferred; no native handling | stick/frontend path | — | HIST (CP-092, deferred) |
| Engine mouse device (`sceMouseRead`) | stubbed "never connected"; no gameplay bindings (D4) | unused | — | SRC (runtime_services.c:626, ARCHITECTURE §2) |

## Discriminating observables (for NM-5B)
1. **Trace update presence during the specialized view** (`ORDER1886_NATIVE_MOUSE_TRACE`): records
   keep flowing with rejected flags/a0 (⇒ H1-family) vs silence > 0.25 s (⇒ idle hand-off active,
   H3-family).
2. **Flags/pad word content**: `input+0x314`, weights b0/b1, a0×10000 → which exact profile the
   scoped/monocular view reports. Known gap: `b[2]` (scope weight) is not in the trace; if H2
   (third-weight rejection) must be *positively* identified, a diagnostic-only b2 extension of the
   trace record is the smallest instrumentation (needs NM-5B authorization; not public binaries).
3. **Pad ownership**: `discarded_gate` vs stick-hand-off — derivable from trace bits (allowed bit 1,
   hand-off bits 2/6/7) plus mouse-vs-stick A/B in-scene.
4. **Legacy A/B**: run the same view with Native OFF (launcher): mouse→stick only. If Legacy also
   fails to move the view, the view ignores the right stick (H3-strict) — hand-off cannot fix it,
   native path work needed (H5/new-site). If Legacy works and Native fails, H1 (suppression+drain)
   is shown.
5. **Post-exit recovery**: after leaving the view, does normal native look resume (chain re-settles)
   or stay stuck (H6 transition-ownership leak)?
