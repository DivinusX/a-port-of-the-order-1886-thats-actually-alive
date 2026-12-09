# v0.2.75 Linux Validation Handoff (CachyOS / AMD Radeon RX 9070 XT / Mesa RADV)

**Target Release Branch:** `release/v0.2.75`
**Release Scope:** Cross-platform **Windows + Linux** release (original Go/Wails launcher preserved; Royal Archives UI rejected; P3-E and experimental multiplayer excluded).
**Target Linux Hardware:** CachyOS, AMD Ryzen 9 9900X, AMD Radeon RX 9070 XT, Mesa RADV, Vulkan.
**Windows RC Status:** Build, source-to-binary, Go/Python tests, packaged original UI, and `v0.2.74 -> v0.2.75` updater gate **PASS** on Windows (details in `docs/verification/RELEASE_INTEGRITY_FINAL_REPORT.md`).

> **Status (2026-12-09): COMPLETED on CachyOS** — see [`V0275_LINUX_FINAL_VALIDATION.md`](V0275_LINUX_FINAL_VALIDATION.md). The checklist below is kept as the transfer record.

> **Important:** Neither Windows CI/builds nor WSL software Vulkan (`lavapipe`) counts as Linux/RADV runtime validation. Public `v0.2.75` publication is **HOLD / NO-GO** until native CachyOS build, packaging, smoke, and RX 9070 XT runtime validation pass on the exact `release/v0.2.75` commit.

---

## 1. Transfer Bundle & Source Verification

Transfer the verified Git bundle from the Windows host (`C:\Projects\order1886-perf-evidence\v0.2.75-rc\bundle\`):

- `order1886-v0.2.75-rc-linux.bundle`
- `order1886-v0.2.75-rc-linux.bundle.sha256`

On the CachyOS machine (in an existing clone that already has `cbf8f7e` / `origin/release/v0.2.74`):

```sh
sha256sum -c order1886-v0.2.75-rc-linux.bundle.sha256
git -C <clone> fetch origin release/v0.2.74   # ensures prerequisite cbf8f7e is present
git -C <clone> bundle verify /path/to/order1886-v0.2.75-rc-linux.bundle
git -C <clone> fetch /path/to/order1886-v0.2.75-rc-linux.bundle \
  'refs/heads/release/v0.2.75:refs/heads/release/v0.2.75' \
  'refs/tags/v0.2.75-rc-*:refs/tags/v0.2.75-rc-*'
git -C <clone> worktree add -f ../order1886-v75-linux release/v0.2.75
cd ../order1886-v75-linux
git config core.autocrlf false
git -c protocol.file.allow=always submodule update --init
git status -sb
```

Verify:
- `HEAD` equals the final `release/v0.2.75` commit SHA recorded in `docs/verification/RELEASE_INTEGRITY_FINAL_REPORT.md`.
- `git diff --stat cbf8f7e -- launcher-go/order1886-frontend/ launcher/` is empty (original launcher UI preserved).
- `docs/releases/v0.2.75.platforms` does **not** exist (`order1886-release.yml` builds both Windows and Linux).

---

## 2. Native Build & Automated Checks

```sh
bash build.sh --test 2>&1 | tee /tmp/v75-linux-build-test.log
cat out/runtime-build.json
```

Mandatory checks:
1. `out/runtime-build.json`: `source_dirty: false`, `source_revision` matches `HEAD`, `source_files_sha256 == 5bb888f20a68148e5600220d780df58a188ada0dc156ce40f8fb9e116cda3123`.
2. Native targets pass: `draw-pipe-copies-test` (#91 Stage A/B), `vk-device-loss-test`, `shader-cache-version-test` (18 / shaderext 50), `spirv-stage-builtins-test`, `vk-subgroup-size-test`, `blob-index-test`, `artifact-capture-test`, `order-spirv-test`, `order-shader-math-test`.
3. `spirv-val --target-env vulkan1.3` passes 3/3 dumped modules:
   ```sh
   ./out/gpu/spirv-stage-builtins-test /tmp/v75-stage-spv
   for f in /tmp/v75-stage-spv/*.spv; do spirv-val --target-env vulkan1.3 "$f"; done
   ```
4. Python suites:
   ```sh
   python3 -m unittest discover -s tests
   python3 -m unittest -v \
     tests/test_order1886_f1_persistence.py \
     tests/test_order1886_shader_cache_abi_pkg1c.py \
     tests/test_order1886_subgroup_stage_policy.py \
     tests/test_order1886_recomplauncher.py \
     tests/test_order1886_menu_settings.py \
     tests/test_order1886_launcher_layout.py \
     tests/test_order1886_cache.py \
     tests/test_order1886_package_zip.py \
     tests/test_order1886_release_receipt.py \
     tests/test_order1886_packaging_coverage.py
   ```
   Confirm `0` new Python failures relative to `v0.2.74` (`cbf8f7e`), and all 6 Linux ABI tests in `test_order1886_shader_cache_abi_pkg1c.py` pass!
5. Go tests:
   ```sh
   (cd launcher-go && go vet ./... && go test ./... && go test -tags noui .)
   ```

---

## 3. Linux Package Build & Portable Smoke

Follow `.github/workflows/order1886-go-linux-package.yml`:

```sh
# 1. Stage original frontend and build Wails + WebKit-free entry (-tags noui)
(
  cd launcher-go
  rm -rf frontend/dist && cp -r order1886-frontend frontend/dist
  wails build -clean -skipbindings -s -platform linux/amd64 -tags webkit2_41
  CGO_ENABLED=0 go build -tags noui -trimpath -ldflags '-s -w' -o build/entry/order1886-entry .
)

# 2. Build PyInstaller worker
python3 -m PyInstaller --noconfirm --clean --console --onedir --log-level WARN \
  --name order1886-worker --paths "$PWD" \
  --hidden-import numpy --collect-submodules PIL --collect-all unicorn \
  --add-data "$PWD/scripts:scripts" \
  --distpath out/worker-dist --workpath out/worker-build --specpath out \
  launcher/order1886_worker.py

# 3. Package & run relocated portable smoke (including bundled libps4gpu.so closure)
python3 packaging/linux/order1886-go-package.py \
  --runtime out/order1886-runtime \
  --gpu out/gpu/libps4gpu.so \
  --launcher "launcher-go/build/bin/The Order 1886" \
  --entry launcher-go/build/entry/order1886-entry \
  --worker out/worker-dist/order1886-worker
```

Verify inside the resulting `The Order 1886` package & `order1886-linux-x86_64.tar.gz`:
- `package-manifest.json`: `source_dirty: false`, `source_revision == HEAD`, `update_abi == "order1886-update-2"`, `platform == "linux-x86_64"`, `recomplauncher.json` present.
- `bin/order1886-launcher` embeds the original 10 files of `launcher-go/order1886-frontend/` verbatim (zero `royal/` files).
- Executable permissions (`0755`) preserved on `The Order 1886`, `Play The Order 1886`, `bin/order1886-launcher`, `bin/order1886-runtime`, `bin/order1886-runtime.bin`, `bin/order1886_fsr3.so`, `bin/order1886-worker/order1886-worker`.
- `order1886-go-smoke.py` passes cleanly (including WebKit-free fallback diagnostics).

---

## 4. Mandatory Physical RX 9070 XT / RADV Runtime Verification

Run with **isolated state** and **copied saves** (never `user/order1886`):

1. **v17 -> v18 Shader Cache Migration + `spirv-val` + Wave 64:**
   - Seed a v17 `(11, 17)` cache, launch under `ORDER1886_VK_VALIDATION=1` and `ORDER1886_WAVE_STATS=1`.
   - Confirm `binary version` refusals of v17 entries, rewrite as `(11, 18)`, `0` `VUID-StandaloneSpirv-Flat-06202`, `0` `spirv-val` failures on resulting `.spv`, wave 64 across stages, gameplay/QTE/cinematics intact.
2. **Packaged Go Launcher (`bin/order1886-launcher`) + F1 Restart Persistence + F7/F8/F10:**
   - Verify original launcher UI opens cleanly under WebKitGTK 4.1 (`Home`, `Graphics`, `Game`, `Controls`, `Saves and achievements`, `System`).
   - Launch from packaged launcher with pre-seeded 5 runtime-owned keys (`overlay_scale`, `overlay_corner`, `overlay_opacity`, `overlay_layout`, `vibration`) and no `settings.json`.
   - Open F1, toggle settings (e.g., `vsync`, `presentation_filter`), trigger F7/F8/F10 captures, close with F1 open (`WM_CLOSE` / clean exit 0).
   - Restart launcher, verify `settings.json` imported F1 edits, all 5 runtime-owned keys preserved, second Play boots with persisted settings and v18 cache reuse (`0` binary-version refusals).
3. **Swapchain Resize & Device-Loss Breadcrumbs/Exit 23:**
   - Run 60 window resizes + `VK_LAYER_ORDER1886_fault` (`present`) with `ORDER1886_GPU_BREADCRUMBS=1` (`VK_LOADER_LAYERS_DISABLE=~implicit~`).
   - Confirm 0 `Skipping frame`, `GPU breadcrumbs: device lost`, exit code `23`.
4. **Linux Upgrade Compatibility Check:**
   - Extract the built `order1886-linux-x86_64.tar.gz` over an isolated `v0.2.74` Linux installation populated with `user/order1886/` saves/settings/mods; verify user data survives and packaged launcher/runtime boots cleanly (`update.go` reports manual/RecompLauncher update channel as designed).

Record all hashes, logs, and verdicts in `docs/verification/2026-12-09-v0.2.75-linux-validation.md` and report to the project owner before tagging/pushing `v0.2.75`.
