# v0.2.78-rc2 build-only CI receipt (V278-CP-013)
- Push: `6016cf4358b53886f66614325419e2efeb88d947` → `origin refs/heads/integration/v0.2.78` (fast-forward from 77244c8). No tag, no main merge.
| Run | Workflow | Event | SHA | Inputs | URL |
|---|---|---|---|---|---|
| 49941078389 | The Order 1886 Go Linux package | push (auto) | 6016cf4 | none | https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/49941078389 |
| 49941078361 | Go launcher preview checks | push (auto) | 6016cf4 | none | https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/49941078361 |
| 49941161056 | The Order 1886 Go package (Windows) | workflow_dispatch | 6016cf4358b53886f66614325419e2efeb88d947 | package_version=v0.2.78-rc2; fsr4_bundle_url=…/releases/download/v0.2.56/order1886-linux-x86_64-v0.2.56.tar.gz | https://github.com/DivinusX/a-port-of-the-order-1886-thats-actually-alive/actions/runs/49941161056 |
No separate Linux dispatch (push-triggered run on the identical commit is the candidate).

## Results
| Run | Conclusion | Notes |
|---|---|---|
| 49941078361 preview checks | **success** | npm ci/test/build + `npm audit --audit-level=high` clean (Linux and Windows jobs) — RC1's failure resolved |
| 49941078389 Linux package | **success** | artifact `order1886-linux-x86_64.tar.gz` `9d45e7d5…` (.sha256 OK) |
| 49941161056 Windows package | **success** | `order1886-win-x86_64-v0.2.78-rc2.zip` `db6e4c4b…`; native runner `build.sh --test` (services/framing-preview ok, LTO effective), FSR 4 staging, DLSS bridge (SDK 310.9.16), portable smoke, focused regressions, updater-contract gate all success |
All three runs: headSha 6016cf4358b53886f66614325419e2efeb88d947. No duplicate dispatch.
