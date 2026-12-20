# JellyPlugins SDK

Write a TypeScript or JavaScript plugin for GummyGram, check the SDK types and package a single `.jelly` file. Node.js and npm are development tools; users do not need them to run a plugin. API 1 packages and permissions are not migrated.

```powershell
npm ci
npm run check
npm test
npm run pack:hello
```

Install `examples/hello/dist/jelly.hello.jelly` in **Settings > JellyPlugins** and enable it. Open the activity log to check activation. For an example with settings, storage and a schedule, run `node pack.mjs examples/counter`. Neither example needs chat access.

[API reference](../docs/JellyPlugins-documentation/en/api.md) | [Examples](../docs/JellyPlugins-documentation/en/examples.md)

## Execution and permissions

```mermaid
flowchart LR
  UI[Settings and approvals] --> S[PluginService]
  S --> STORE[Atomic account and plugin state]
  S --> SUP[Supervisor and watchdog]
  SUP <--> HOST[Dedicated QuickJS host]
  HOST --> C[Client method and parameter validation]
  C --> P[Access mode and saved rules]
  P --> UI
  P --> API[TelegramApi]
  API --> HOST
```

- `contract.json` defines methods, defaults and limits. `generate.mjs` produces `sdk.d.ts`, `client/contract.generated.h` and `host/bootstrap.generated.h`. Keep descriptions in the generator: changes to the runtime catalog affect the consent revision.
- `runtime.mjs` owns the private bridge, frozen intrinsics, asynchronous activation and non-overlapping handlers. `ready` marks successful activation. `turnComplete` acknowledges a transport turn, not activation.
- `host/` is a Qt-free C++ executable using the same pinned QuickJS-ng revision as the client. It loads ESM source, not bytecode. It has no external module loader, Node.js, Python or quickjs-libc.
- `client/` uses Qt Core for package and action validation, access decisions, the platform launcher, supervisor, atomic store and monotonic scheduler.
- `Telegram/SourceFiles/jel/plugins/plugin_service.*` manages instances, approvals, schedules, limits and updates. `plugin_telegram.*` executes approved Telegram requests.
- `settings_plugins.cpp` presents the effective mode, declared capabilities, actual requests, rules, JSON settings, source, logs and package management actions.

Choose **Always ask**, **Use saved rules** or **Full access**. A plugin can inherit the global mode. Explicit denials take precedence, even in full mode. Manifest categories do not grant access. The send confirmation shows the account, recipient and ID, full text, notification behavior and disabled link previews. The user can approve once, remember the exact action, or explicitly allow different text for the same chat and notification setting. Users can remove individual rules or clear them all.

The six methods are `telegram.sendText`, `telegram.readHistory`, `schedule.every`, `schedule.cancel`, `storage.get` and `storage.set`. Local settings, storage and scheduling do not need access to chat data. HTTP, files, custom menus and forms are not part of this API.

## Packages and state

A `.jelly` package contains a versioned JSON manifest and one ESM bundle with a default activation export. Top-level await, external imports, native dependencies and archives are unsupported. Installation does not run code. Updates and rollbacks stop the previous instance, clear its grants and switch code and data together in one atomic record. The client retains one previous snapshot. The SHA-256 digest identifies content, not its publisher.

State lives under `tdata/jelly-v2/accounts/<account>/plugins` in the client working directory. Account limits live separately in `meta`. The client does not import old data. After a crash, users must enable the plugin manually. A send with an unknown outcome is not retried automatically. Schedules run only while the client is open, skip missed intervals and never overlap the same handler.

## Platforms and packaging

| Platform | Helper location | Isolation |
|---|---|---|
| Windows | `jelly-runtime/jelly-plugin-host.exe` beside the client | AppContainer with no capabilities, Job Object, three IPC handles |
| Linux | `jelly-runtime/jelly-plugin-host` or `libexec/gummygram` for system packages | no_new_privs, seccomp, closed extra descriptors and resource limits |
| macOS | `.app/Contents/Helpers/jelly-plugin-host` | Separately signed with only `com.apple.security.app-sandbox=true` |

CMake includes the helper in portable builds, updates and the Windows installer. Plugins do not require Qt Qml or a copy of the main executable in AppData. Startup fails if required isolation is unavailable.

`Telegram/build/verify_jelly_runtime.py` checks paths and architectures. `sign_jelly_host.py` signs the macOS helper separately and verifies its entitlements. The Linux policy covers x86_64 and aarch64, but CI targets x86_64. Minimum OS versions, Store, Flatpak, AppImage and signed release behavior need separate validation.

## Verification

From `jellyplugins`, run `npm run generate` only when changing SDK or runtime sources. For a clean verification, use:

```sh
npm ci
npm run check
npm test
npm run pack:hello
```

The repository directs native builds to CI. `.github/workflows/jellyplugins.yml` runs JS/TS, Python packaging checks, native host and Qt Core tests, and platform smoke tests on Linux, Windows and both macOS architectures. Release and canary workflows call it before client builds. Pull requests and manual runs are also supported.

Core tests cover access modes, parameter changes, denials, protected reads, atomic snapshots, damaged state, scheduling, asynchronous readiness and the external watchdog. `host_smoke.py` runs the native host with test fixtures and no Telegram sends. Passing these checks does not prove complete isolation.

Before release, verify Actions, approved reads and sends, multiple accounts, sleep and restart, signed installers and the UI across languages and scales. See the [implementation plan](../docs/maintainers/jellyplugins-plan.md).
