# v0.2.78 WP-01 — PlayGo & Game Progression Linux Qualification Readiness (Issue #40)

- **Status:** **READY FOR MANUAL OWNER QUALIFICATION — NOT YET QUALIFIED**
- **Work Package:** WP-01 (PlayGo & Game Progression — Issue #40)
- **Branch:** `research/v0278-playgo` (forked from published `v0.2.77` `bf425d018d440daabc4530769dce57aab51c7cdc`)
- **Implementation Commits:**
  - `04edaf6f3f7a0a638554cdc2575cdc2ad85860f8` — 4-tier PlayGo metadata precedence, strict PFS `archivemap.bin` fallback (`max_chunk_id + 1`), fail-closed malformed handling, separated `playgo_content_ready`, shared atomic chunk validator across `locus`/`progress`/`eta`/`prefetch`, TDD tests.
  - `f9c397a836e705d305a3b0620b1d4976801b8ba0` — Independent senior review remediation (bounded `<chunk_info ...>` / `chunk_count="..."` XML parser + NUL rejection, `playgo_read_exact` negative I/O error separation, `PLAYGO_O_DIRECTORY` `0x20000` on `/app0/_data`, `PLAYGO_ALREADY_INITIALIZED` `0x80B20006` / `PLAYGO_ALREADY_STARTED` `0x80B20007`, `pthread_mutex_t playgo_lock` serialization, `hdr_file_size < bytes_read` check, expanded TDD tests).
- **Attribution:** Credit `kevnician` for Issue #40 root-cause analysis and initial fix proposal.

---

## 1. Verified Build Identity & Automated Regression Results

Built cleanly from `f9c397a836e705d305a3b0620b1d4976801b8ba0` (`source_dirty: false`) on Linux x86-64:

- **Compiler:** `clang version 23.1.7` (`ORDER1886_LTO=ON`, `ORDER1886_PGO=off`)
- **Build Command:** `bash build.sh --test`
- **Built UTC:** `2026-12-16T08:40:19.289663+00:00`
- **Runtime ABI / Format / Cache:** `order1886-native-1` / `PS4BOOT5` / `native-ps4-v1`
- **Runtime Binary SHA-256:** `0d209c3505814e177ac9060bf915a71d5b3e87982eb5bc0e7071faff4dc06bb7`
- **Source Files SHA-256:** `b0ba95da195ba5705efdbb1cd840f8ec07df6e3a0183e21fc33d05785e20bb6b`
- **Native Test Suite (`build.sh --test`):** **PASS** (exit 0; all GPU, runtime, `services-test`, `event-flag`, ISA, and Native Mouse C/C++ suites passed).
- **Python Suites:**
  - `test_issue40_*.py`: **4/4 PASS**
  - `test_order1886_trophies.py`: **10/10 PASS** (1 Windows-only skip)
  - `test_order1886_guest_log.py`: **13/13 PASS**
  - `test_issue92_content_validation.py`: **19/19 PASS** (1 Windows-only skip)
- **Non-Game Real-Filesystem PlayGo Probe (`CUSA00785`):**
  - Full `CUSA00785` (with `sce_sys/playgo-chunk.dat`):
    `Runtime: PlayGo initialized; 100 chunks (sce_sys/playgo-chunk.dat), core content present locally` — **PASS** (`{0,1,2,6,9,11,14}` → `LocalFast`/1-of-1/ETA=0; `100` & `0xFFFF` → `PLAYGO_BAD_CHUNK`).
  - Disposable PFS-only symlink mirror (omitting `playgo-chunk.dat`, `playgo-chunk.sha`, `playgo-manifest.xml`, and `sce_sys/app/`):
    `archivemap.bin` verified at 9,268 bytes (772 entries, unique chunk IDs `[0, 2, 6, 9, 11, 14]`, `max_chunk_id + 1 = 15`), and the probe printed:
    `Runtime: PlayGo initialized; 15 chunks (archivemap.bin (PKG playgo-chunk.dat absent)), core content present locally` — **PASS** (`{0,1,2,6,9,11,14}` → `LocalFast`/1-of-1/ETA=0; `15` & `0xFFFF` → `PLAYGO_BAD_CHUNK`).

> **Compilation vs. Qualification:** Build success, unit tests, and non-game probes do **not** constitute gameplay qualification. Native Windows validation remains deferred until a native Windows machine is available (MinGW cross-compilation is supplementary only).

---

## 2. Preserved Owner Qualification Matrix (OQ-01 through OQ-06)

The full v0.2.78 qualification matrix is preserved without scope reduction:

| ID | Category | Current Gate Status |
|---|---|---|
| **OQ-01** | **WP-01 PlayGo (with PKG metadata)** | **READY FOR MANUAL OWNER EXECUTION** (`100 chunks`) |
| **OQ-02** | **WP-01 PlayGo (PFS-only mirror, without PKG metadata)** | **READY FOR MANUAL OWNER EXECUTION** (`15 chunks` via `archivemap.bin`) |
| **OQ-03** | **WP-02 Vert+ Same-Scene FOV Proof** | Preserved for WP-02 / integrated qualification |
| **OQ-04** | **WP-02 UI / Menus / Aiming / Cinematics / QTE** | Preserved for WP-02 / integrated qualification |
| **OQ-05** | **WP-02 × Native/Legacy Mouse & Controls Regression** | Preserved for integrated qualification (F1, settings persistence, hotkeys, and controls spot-checked during OQ-01/OQ-02) |
| **OQ-06** | **Windows Cross-Platform Qualification** | Deferred until native Windows host is available |

---

## 3. Manual Owner Qualification Checklist (WP-01 Linux)

1. **OQ-01 (With `sce_sys/playgo-chunk.dat`):**
   - Launch against unmodified `CUSA00785` with an isolated `--state-dir` and `--in-game-menu`.
   - Confirm PlayGo log prints `100 chunks (sce_sys/playgo-chunk.dat), core content present locally`.
   - Verify boot, Chapter I ("Elementary, My Dear Perceval") → Chapter II transition, F1 menu & settings persistence, hotkeys (F7/F8/F9/F10), mouse/controller controls, cinematics/QTEs, and clean exit.
2. **OQ-02 (Simulated PFS-Only `uroot` Mirror, Without PKG PlayGo Metadata):**
   - Launch against the disposable symlink mirror omitting `playgo-chunk.dat`, `playgo-chunk.sha`, `playgo-manifest.xml`, and `sce_sys/app/`, using a separate isolated `--state-dir` and `--in-game-menu`.
   - Confirm PlayGo log prints `15 chunks (archivemap.bin (PKG playgo-chunk.dat absent)), core content present locally`.
   - Verify **Chapter I ("Elementary, My Dear Perceval") → Chapter II** transition completes without hanging or `\nEncountered an error:\n:\n` spam.
   - Verify **checkpoint save**, **Chapter Select** (loading a chapter beyond chunk 1), **clean shutdown**, **relaunch**, and **Continue** from the saved checkpoint.
   - Confirm F1 menu, settings persistence across relaunch, hotkeys, and Native/Legacy Mouse / controller behavior remain intact.

---

## 4. Evidentiary Boundary — Local Qualification vs. Contributor Reproduction

Passing `OQ-01` and `OQ-02` qualifies WP-01 locally on `CUSA00785` across both PKG-metadata and simulated PFS-only `uroot` layouts. It does **not** claim an independent local reproduction of Issue #40 on the contributor's (`kevnician`) affected `CUSA00076` installation or save checkpoint (which was not supplied locally).
