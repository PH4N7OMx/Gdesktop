# JellyPlugins implementation plan

Updated November 12, 2026. The implementation is integrated in source, the old runtime has been removed, and platform workflows and packaging are in place. Native execution and visual checks on all three operating systems are outstanding.

## 1. Goal

The same `.jelly` package should run on supported Windows, Linux and macOS builds. Authors write TypeScript or JavaScript against a stable API. Users install packages, configure behavior and choose global or per-plugin access. The client shows actual actions, checks permissions and stops faulty plugins without freezing.

Release readiness requires testing installed builds on all three systems. Compilation and SDK tests alone are insufficient. Establish minimum OS versions and supported packaging formats after the platform prototype and before expanding the API.

Keep GummyGram and JellyPlugins branding and the internal jel/Jel identifiers. Replace the old implementation without migrating API 1 packages, settings or permissions. Do not change account data or adjacent client subsystems.

## 2. Starting point before replacement (legacy components removed)

- `Telegram/SourceFiles/jel/plugins/plugin_package.*`: packages, format, permissions and settings.
- `plugin_manager.*`: lifecycle, Telegram, HTTP, files, balances, Mini Apps, UI, timers, quotas and persistence. Separate these responsibilities.
- `plugin_worker.*`: QJSEngine and JSON protocol.
- `plugin_sandbox.*`: Windows AppContainer, Job Object and runtime copying. Other platforms were blocked.
- `Telegram/SourceFiles/jel/ui/settings/settings_plugins.*`: management UI.
- `jellyplugins/sdk`, `scripts`, `examples`, `tests`: public types, runtime, packaging and checks.
- `Telegram/cmake/lib_quickjs.cmake` already integrates the TelegramMessenger QuickJS-ng fork from widget-sandbox. Verify its pinned revision and suitability before considering another copy.

Use the original implementation as a reference, not a compatibility requirement. Do not run both runtimes in parallel or include unrelated uncommitted changes.

## 3. Architecture

```mermaid
flowchart TB
    UI["Plugin list, settings, access, approvals and log"]
    SERVICE["PluginService: installation and lifecycle"]
    STORE["PackageStore / StateStore: packages and state"]
    SUP["RuntimeSupervisor: host, readiness, timeouts and shutdown"]
    HOST["Dedicated plugin process: QuickJS-ng and SDK"]
    BROKER["ActionBroker: validate and snapshot the request"]
    POLICY["PermissionService: mode, rules, denials and quotas"]
    MODULES["API modules: Telegram and proposed extensions"]
    SCHED["Scheduler: intervals, time of day and recovery"]
    PLATFORM["Platform launcher and isolation: Windows / Linux / macOS"]
    UI --> SERVICE
    SERVICE --> STORE
    SERVICE --> SUP
    PLATFORM --> SUP
    SUP <--> HOST
    HOST --> BROKER
    BROKER --> POLICY
    POLICY -->|"Approval needed"| UI
    UI -->|"Decision"| POLICY
    POLICY -->|"Allowed"| MODULES
    MODULES -->|"Result"| HOST
    SCHED -->|"Events"| HOST
    SERVICE --> SCHED
```

Keep these components inside the C++/Qt project. Plugin execution needs no additional service, server, Node.js, Python or new language. Introduce interfaces at real responsibility boundaries, not a class for every method.

### Execution

- Ship a small `jelly-plugin-host` with the client instead of copying the main Telegram/GummyGram executable.
- Give each account/plugin pair a separate process and JSRuntime. Any alternative macOS transport must demonstrate equivalent instance separation in the prototype.
- Use one pinned engine on all platforms. Do not expose native modules, Node.js APIs or direct network, process or file access.
- Load JavaScript source, never untrusted QuickJS bytecode.
- Limit JS memory, stack, execution time, request size and count, and queued events. An independent watchdog stops a stalled host even outside the JS interrupt handler.
- Budget promise jobs and microtasks. Require explicit completion of asynchronous activation; a heartbeat or transport reply is not proof of readiness.
- Remove the Qt Qml dependency from plugins after replacing QJSEngine. Remove it project-wide only after confirming there are no other consumers.

### Platform layer

| OS | Baseline | Verification before final selection |
|---|---|---|
| Windows | AppContainer, Job Object and explicit IPC handle inheritance | Installed and portable builds, Unicode paths, standard user, launch environment, helper ACLs, no direct account data or network access |
| Linux | Minimal host, `no_new_privs`, seccomp, resource limits and evaluated filesystem restrictions such as Landlock | Kernel, libraries, loader, IPC, file, network and child process restrictions, AppImage and packages, Flatpak if shipped |
| macOS | Signed helper or XPC service with its own App Sandbox configuration | Launch from signed `.app`, supported Intel and Apple Silicon builds, IPC, instance separation, entitlements, notarization and no direct session or network access |

Neither QuickJS nor a separate process replaces OS isolation. The first prototype must establish Linux and macOS feasibility. Do not claim support based on a stub or start a plugin without mandatory restrictions. Explain failures and fixes to users and publish the supported configurations.

## 4. Access modes

The global setting applies to existing and new plugins that inherit it. A per-plugin override takes precedence. Global mode belongs to the client, while individual rules and data access are scoped to an account.

| Mode | Behavior |
|---|---|
| Always ask | Confirm every external effect and protected read. Offer a one-time grant or a switch to saved rules for this plugin. |
| Use saved rules | Apply matching saved grants. Otherwise show the actual operation and offer one-time or persistent consent. |
| Full access | Allow supported operations without individual prompts. Keep process isolation, validation, technical limits and mandatory restrictions. |

Plugins also have an inherit option. The recommended global default is **Use saved rules**.

Full access does not expose tdata, session keys, a shell, native objects or the entire filesystem. It does not remove mandatory file selection or enable unsupported payments or other missing operations. List the available API categories before enabling full access.

Explicit denials override full access. Show exceptions beside the mode. Stop all and individual disable controls must work independently of mode.

Before enabling global full access, show the number of affected plugins and explain future installations. Preserve overrides when the global mode changes. Store decisions locally and show them in the plugin card.

```mermaid
flowchart TD
    A["Actual API request"] --> V["Validate method, arguments, account and instance generation"]
    V --> D{"Explicit denial or mandatory restriction?"}
    D -->|"Yes"| NO["Reject with a reason"]
    D -->|"No"| M["Resolve individual or global mode"]
    M --> F{"Full access?"}
    F -->|"Yes"| E["Recheck conditions and execute"]
    F -->|"No"| R{"Saved rules mode and matching grant?"}
    R -->|"Yes"| E
    R -->|"No"| Q["Show actual action"]
    Q --> U{"User decision"}
    U -->|"Deny"| NO
    U -->|"Once"| E
    U -->|"Remember"| S["Show and store the exact scope"]
    S --> E
```

## 5. Confirming actual operations

1. Decode the request and check types, sizes and operation availability.
2. Build an immutable typed action containing method, account, recipient, content and all significant parameters.
3. Generate confirmation text from that action in the client. Display untrusted plugin metadata separately. A manifest name or description is not evidence of behavior.
4. Bind consent to the request ID, package digest and instance generation. Execute exactly the confirmed request.
5. Recheck current rights, instance status, updates, quotas and recipient availability. Show IDs and accounts alongside ambiguous chat names.

For sends, show chat, full text, attachments, reply and notification behavior. For history, show the chat and amount of data. For future subscriptions, describe the messages delivered. For proposed HTTP calls, show destination, method and transmitted parameters. For bot actions, distinguish the actual click from unknown downstream effects.

Do not disclose protected information before consent. This includes history and any future events, balances and files. Treat incoming events as a subscription rather than prompting for every message.

Always show the scope of a saved rule. Example scopes for current and proposed features:

- This method, chat and exact text, at most once per hour.
- Any text in this chat only after explicit selection.
- History for a selected chat within an agreed limit range.
- HTTP GET for a chosen origin, explicitly distinguishing an entire site from one URL.

An unspecified parameter must not imply consent. For future attachments and source messages, verify resource identity again and require new approval after changes. Preview a fixed resource rather than a mutable path.

Bound the approval queue, support cancellation and use a separate timeout. Waiting must not consume JS execution time or cause automatic retries. Indicate pending decisions when the window is closed without repeated popups. Only group requests visually if parameters and decisions remain separate.

## 6. API and protocol

### Proposed scope (see section 15 for implemented features)

- Lifecycle: activation, readiness, shutdown, failure and handler cleanup.
- Telegram: text sending, incoming events, history and basic message actions.
- Scheduling, settings, private storage and logs.
- HTTP with URL, permission, TLS, redirect and destination validation.
- Declarative UI: buttons, message menus, forms, notifications and dialogs.

Files, attachments, balances, Mini Apps, joining channels and bot actions are optional modules. Select them by use case rather than reproducing the entire old API. Do not expose raw MTProto, client pointers or native dependency installation.

Maintain a common registry of methods, permissions, validators and action representations. Generate SDK types and permission identifiers from it. Keep specialized logic in the relevant module and avoid duplicate method catalogs.

### IPC

- Version the package, API and runtime protocol independently. Negotiate compatibility and features during the handshake.
- Use bounded length-prefixed JSON frames with partial reads, writes and backpressure. Keep logs separate from transport.
- Match instance ID, generation and request ID. Discard late and mismatched responses.
- Structure errors with `code`, message, retry guidance, `retryAfter` and stage.
- Separate startup, activation, execution, request and approval deadlines.
- Cancel outstanding work on stop or revocation. Never describe an operation already accepted by the server as cancelled.
- Bound outgoing queues. Apply aggregate and per-account limits across plugin copies.
- If the connection fails after a possible send, report an unknown outcome without automatic retries. Do not promise exactly-once delivery.

Measure initial memory, time and queue budgets with test workloads, then capture them in the specification and tests rather than scattering constants across modules.

## 7. Scheduling

- Start with intervals. Add time-of-day schedules later with explicit time zones and clock transition behavior.
- Make the first run explicit: immediate or after one period, defaulting to the latter.
- Measure intervals using a monotonic clock. Persist a timestamp for the next run and define recovery behavior.
- Skip missed runs during sleep or offline periods instead of replaying a backlog.
- Never overlap the same job. Document and limit concurrency across different handlers.
- Bind stored jobs to the account, package and schema version. Do not reuse permissions after updates or revocation.
- Show the next run only when known. Registration is not evidence of future message delivery.
- Plugins stop when GummyGram closes. There is no background service. Explain this in the UI.
- Waiting for approval must not duplicate a send. Respect FloodWait across the account.

## 8. Packages, updates and data

Keep the `.jelly` extension. The proposed versioned package includes a manifest, JavaScript and bounded resources. Choose JSON or an archive based on actual resource needs. If archives are ever introduced, check extraction limits, paths, duplicates and symbolic links.

The proposed manifest covers ID, name, version, API range, entry point, settings schema and capability categories. It declares intent but grants no access. Evaluate undeclared actions against actual requests and policy. Return structured errors for missing or incompatible APIs.

The plugin ID and author string are not proof of identity. Mark local unsigned packages as unverified. Never silently transfer trust because an ID matches.

- Installation alone does not execute code. Compare digests on reinstall and show replacements.
- Update atomically and retain the previous package for rollback. Require explicit activation of a new revision.
- Do not silently transfer per-plugin full access or saved rules to changed code. Global full access does not skip replacement checks; inherited policy applies after confirmation.
- Request fresh consent before expanding previously granted full access to new API categories.
- Separate settings, data, rules, logs and quotas by account. Code may be shared but instance state must not be merged.
- Persist atomically with schema versions and crash recovery. Never overwrite an unknown format with empty data.
- Roll back code and state together. Rollback to the old plugin system is not supported.
- Offer explicit data removal on uninstall. Settings exports should exclude session keys, saved permissions and full access by default.

## 9. Interface

### Overview

List each plugin's name, state and latest action result. Put installation, default access, pending approvals and stop-all controls at the top. Make inherited or individual access and full mode visible without drilling into settings.

### Plugin card

```text
My plugin                                Running
GummyGram | 1.0.0 | Local package

Next run: today at 21:00
Last send: 20:00 - accepted by Telegram

Access mode                 Use global settings >
Saved rules                              1 rule >
Settings                                        >
Activity log                                    >
Source, version and details                     >

                                         [ Stop ]
```

For general plugins, replace the last send with the actual last operation. Do not infer an unknown next run. Distinguish headings, secondary information and body text. Wrap long names and labels. Keep secondary actions out of the footer.

States: installed and disabled, starting, running, awaiting approval, stopped and failed. Store typed states with reason codes and localize them in the UI. Do not label recovery or pending approval as running.

Planned settings include fields, toggles, chat, site and schedule selectors, with an optional JSON editor. The source viewer should use monospace text, search, copy and line numbers. Show the installed revision and only show TypeScript when its source exists. Separate user events from diagnostics and hide sensitive details by default.

Errors should include an explanation, a diagnostic code and an action such as retrying startup, changing access or opening the log. Check keyboard control, focus, screen readers, light and dark themes, scaling, narrow windows and both English and Russian. Inspect full-size UI captures.

## 10. New SDK and retirement of the old system

- Define the API and package format around actual use cases without an API 1 adapter or legacy `JellyPlugin.default` IIFE support.
- Retire the old manager, worker, sandbox, launcher integration, runtime, packer, examples, tests and documentation as they are replaced. Preserve shared dependencies.
- Reject old packages with a clear unsupported-format message. Do not execute them, restore grants or import old settings, rules or state.
- Do not read legacy plugin directories. Any separate cleanup must be confined to plugin data and leave Telegram accounts and unrelated user files untouched.
- Include a neutral hello example. Intercept API calls in scheduling and Telegram integration tests. Select additional examples for the supported API rather than recreating every older example.
- Provide types, packaging, validation and client compatibility checks in the SDK.
- Label simulated execution clearly and use mock action adapters. A simulation does not establish future behavior of arbitrary scripts.
- Supplement SDK tests with actual host checks. Node.js VM results do not establish QuickJS compatibility.
- Maintain English and Russian public documentation for installation, access, modes, limitations and complete examples. Replace old instructions without a migration guide. Keep maintainer notes separate.
- In this workspace, deliver user-ready `.jelly` packages to `C:\Users\aver\Documents\JellyPlugins`. This is not the internal client runtime directory.

## 11. Milestones and acceptance criteria

| Phase | Work | Required result |
|---|---|---|
| 0. Define the contract | API, package format, access model, IPC, platforms and retirement scope | Documented contracts, selected features and measurable criteria without legacy compatibility commitments |
| 1. Host on three platforms | QuickJS, handshake, test plugin, launcher, packaging and restrictions | Same package activates on Windows, Linux and macOS. Host stalls and exits leave the client functional. Verify restrictions. |
| 2. Lifecycle and protocol | States, queues, cancellation, recovery, limits and errors | Readiness follows asynchronous activation. Reject stale replies and invalid frames. |
| 3. Access and actions | Global and per-plugin modes, typed actions, approvals and saved rules | Test every combination. Execute confirmed parameters only and apply policy to reads. |
| 4. Core scenarios | Telegram, schedules, storage, settings and neutral fixtures | Hello and schedule/read tests behave consistently on all platforms. State and limits persist. |
| 5. Optional APIs | HTTP and selected file, menu, attachment or other features | Implement and verify the selected scope without recreating the entire old API. |
| 6. UI and tools | List, cards, rule editor, log, source viewer, SDK and bilingual documentation | Inspect installed builds visually and functionally. Make diagnostics actionable. |
| 7. Legacy removal and release | Finish replacement, clean install, new package updates and packaging | No old runtime remains. Reject legacy packages and verify JellyPlugins on all three platforms. |

Start platform testing in phase 1 and repeat it at every milestone. Use a minimal working UI in phases 3 and 4 so approval testing does not wait for the final layout. Remove legacy components as they are replaced, then check for stale integrations and dependencies in phase 7. No migration or parallel runtimes.

```mermaid
flowchart LR
    A["Contract and retirement scope"] --> B["Host and isolation on all platforms"]
    B --> C["Lifecycle and IPC"]
    C --> D["Access modes and actual approvals"]
    D --> E["Core scenarios and SDK"]
    E --> F["Optional APIs and complete UI"]
    F --> G["Legacy removal, packaging and release"]
```

## 12. Pre-release checks

1. Test supported architectures on all three systems using real installed and portable builds. Verify host isolation and absence of direct account data and network access.
2. Cover every combination of global and personal modes, saved denials, mode changes while awaiting approval, shutdown and revocation during execution.
3. Confirm consent stays bound to the reviewed text, chat and any future attachments or HTTP parameters. Check display names, reused IDs and updated code under the same ID.
4. Keep history and any future subscription data private until authorized. Generate confirmation labels from validated parameters in the client.
5. Verify bounded handling of stalled execution, promise queues, memory pressure, invalid and oversized frames, event bursts, slow IPC consumers and standalone helper launch.
6. Cover intervals, sleep, clock and time zone changes, restarts, lengthy approvals, FloodWait and unknown network outcomes.
7. Test two accounts, two plugins and copies of the same plugin. Keep state and permissions separate by instance.
8. Check clean installation, legacy package rejection without grant import, damaged data, plugin updates, crash recovery, rollback and full uninstall.
9. If HTTP is introduced, verify TLS, redirect and destination policy, DNS changes, local and private addresses, response limits and timeouts. Full mode must retain mandatory restrictions.
10. Review the UI on all three systems across scales, themes and languages, including keyboard and accessibility. Check for overlap in footer buttons and long labels.

Report SDK, native host and core, platform integration and packaging results separately in CI. Check interactive and signed builds where runners support them, and label unavailable checks as not run. This plan does not override local build rules.

## 13. First practical milestone

Start with phases 0 and 1: a minimal standalone host, a neutral package and activation, shutdown and isolation checks on all three systems. Begin with an intercepted timer action without sending messages. Then integrate actual send confirmation and verify the selected access modes. Do not treat the design as validated before the platform prototype succeeds.

## 14. Technical references

These references establish the availability of platform mechanisms, not the readiness of this implementation. Verify the existing TelegramMessenger fork separately.

- [QuickJS-ng C API](https://quickjs-ng.github.io/quickjs/developer-guide/intro/): runtime, context, exceptions, execution and memory controls, and restrictions on loading untrusted bytecode.
- [Windows AppContainer](https://learn.microsoft.com/en-us/windows/win32/secauthz/implementing-an-appcontainer): process launch and restrictions.
- [Linux Landlock](https://docs.kernel.org/userspace-api/landlock.html): unprivileged restrictions and feature detection.
- [Apple App Sandbox](https://developer.apple.com/library/archive/documentation/Miscellaneous/Reference/EntitlementKeyReference/Chapters/EnablingAppSandbox.html): entitlements and child process versus XPC isolation.

## 15. Implementation status as of November 12, 2026

The new path is integrated with `Main::Session` and client settings. The legacy manager, package module, worker, sandbox, embedded SDK 1 and plugin dependency on Qt Qml were removed. Previous data is not imported.

- A shared contract drives JS and C++ validation, SDK generation and bootstrap generation. Text sending, history reading, intervals, local storage and settings are implemented. HTTP, files, menus and declarative forms remain future work.
- A separate Qt-free host uses pinned QuickJS-ng. It implements asynchronous readiness, JS and microtask budgets, transport acknowledgements, an external watchdog, bounded queues and instance generations.
- Windows uses AppContainer and a Job Object, Linux uses no_new_privs and seccomp, and macOS uses a dedicated App Sandbox entitlement. These paths have not been tested natively here. There is no unisolated fallback.
- Client source includes global and individual modes, saved grants and denials, actual text and chat confirmation, pending requests, timeouts and revocation. Full access applies only to the implemented client API. Manifest categories do not grant access.
- One atomic file stores the package, settings, storage and rules. There is one rollback snapshot. Changed revisions require reactivation. Account limits persist separately. Unknown sends are not retried automatically. Recovery after a crash requires manual activation.
- The management page includes distinct text styles, a wide monospace source viewer, wrapped labels, JSON settings, removable rules, logs, rollback and removal. Visual verification is pending.
- CMake, portable and update packages, the Windows installer and macOS bundle include the helper. Packaging checks architectures and signs the macOS helper separately without the main application's broader entitlements.
- `jellyplugins.yml` defines native host, core, protocol and isolation checks on Linux x64, Windows x64 and macOS arm64/x64. Release and canary workflows invoke it before client builds. Linux test dependencies include ICU. QuickJS is initialized separately. No successful remote results were recorded at this milestone.
- The neutral hello example was retained and the recurring send example removed. Public English and Russian documentation covers the implemented API 2 baseline only.

Local JS, TypeScript, Python packaging and build-input checks do not prove C++ compilation or UI and sandbox behavior. Release requires successful Actions runs, manual read and send scenarios, multiple accounts, sleep and restart checks, and signed installed builds. Optional phase 5 APIs are not part of this baseline.
