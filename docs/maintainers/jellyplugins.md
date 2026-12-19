# JellyPlugins: maintainer notes

The v2 implementation is integrated in source. Native execution and UI validation are separate release checks. See the [implementation plan](jellyplugins-v2-plan.md), [SDK architecture](../../jellyplugins/v2/README.md) and [public documentation](../JellyPlugins-documentation/README.md).

## Component boundaries

| Component | Responsibility |
|---|---|
| `jellyplugins/v2/contract.json` | Methods, normalization, budgets and inputs to SDK, bootstrap and native catalog generation |
| `v2/host` | Dedicated Qt-free QuickJS executable, IPC and mandatory isolation |
| `v2/client` | Launcher, supervisor, action validation, policy, scheduling and persistence |
| `plugin_service` | Per-account instances, approvals, state, limits and updates |
| `plugin_telegram` | Telegram operations after policy evaluation, without automatic retries |
| `settings_plugins` | Management UI and confirmation of actual operations |

The old manager, package reader, worker, sandbox, QJSEngine bootstrap and v1 SDK are no longer used. There is no compatibility mode, legacy data import or permission migration.

## Release preparation

`release.yml` and `canary.yml` call `jellyplugins-v2.yml` first. The matrix covers Windows x64, Linux x64 and macOS arm64/x64. QuickJS comes from a nested widget-sandbox submodule. The product does not require npm. Native client tests use Qt Core; the host uses QuickJS and system libraries.

CMake copies the helper to `jelly-runtime` or `Contents/Helpers`. Portable packages, updates and Inno Setup include it. `verify_jelly_runtime.py` checks presence, executable permissions and architectures before packaging. On macOS, `sign_jelly_host.py` signs the helper with only App Sandbox, then updates the outer signature. Do not use `codesign --deep` with the client's broader entitlements instead.

Run these checks without building the client:

```sh
python Telegram/build/validate_build_inputs.py
python -m unittest discover -s Telegram/build/tests
python -m unittest discover -s Telegram/build/prepare/tests
npm ci --prefix jellyplugins
npm run check --prefix jellyplugins
npm test --prefix jellyplugins
```

Follow `AGENTS.md` and leave native and full client builds to Actions. Passing SDK and source checks does not establish native readiness.

## Manual checks

Review the actual account, chat and text before sending. Check consent before reading, mode combinations, parameter changes and revocation. Cover uncertain outcomes without retries, FloodWait, account switching, wake from sleep, clean installation, updates, rollback, crash recovery and removal. Verify the installed, portable and bundled helper as a standard user, macOS signing, long strings, themes, scaling and keyboard access.

Public API pages live in `docs/JellyPlugins-documentation`. Local edits do not publish the [GitBook site](https://jellygram.gitbook.io/jelly-plugins/).
