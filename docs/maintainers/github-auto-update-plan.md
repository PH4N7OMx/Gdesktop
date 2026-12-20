# In-app GummyGram updates via GitHub Releases

**Windows x64 portable:** automatic checks are on by default in signed builds.
An existing user's choice to turn them off is preserved. The client uses
the Telegram Desktop v2 updater
and public [GummyGram releases](https://github.com/PH4N7OMx/Gdesktop/releases)
for distribution. No update server, bot, GitHub login or client API token is
required. A new Telegram Desktop release by itself must do nothing.

## What users see

1. With automatic updates enabled, the main instance checks at startup when
   due and then every 60-120 minutes with jitter. This is polling, not push.
   A closed client checks on its next launch, not through a background service.
2. Download the matching GummyGram package in the background. Show progress
   in **Settings > Advanced > Version**. Only after verification, show
   **Update GummyGram** below the chat list and on the sign-in screen.
3. Clicking the button saves state, exits normally, installs and reopens the
   same profile. Otherwise leave the app running and apply on the next
   normal launch while auto-update remains enabled. Never interrupt a call,
   recording or upload with a forced restart.
4. **Check now** works even when automatic checks are off. A manual check
   must not turn them back on. In that mode, ask before downloading and
   installing. Offer **What's new** on the matching GitHub release page.
   Localize the controls and errors in English and Russian.

**First rollout:** users whose installed build lacks this updater or the
GummyGram trust root must install one transition release manually. Publish
that instruction in the release notes and the project channel. The next
signed release is the first one those clients can receive in-app.

## First-time setup on Windows

Run [the key tool](../../Telegram/build/gummy_update_keys.py) in an interactive
PowerShell from the repository root with Python 3.11+ and `cryptography`.
No removable drive is required. For masked fields with explicit **Paste**
buttons, run `py -B Telegram/build/gummy_update_setup.pyw` and click
**Create keys**. Alternatively, use the terminal command (input is invisible):

```powershell
py -B Telegram/build/gummy_update_keys.py init --install-public
```

Enter one strong, unique passphrase twice (minimum 16 characters; prefer a
random 24-32 character password). Both independent Ed25519 private keys are
encrypted as PKCS#8 under `%LOCALAPPDATA%\GummyGramKeys\stable-1`. Only the
three public files are installed in the checkout. The tool refuses to replace
existing keys or public trust, and does not contact GitHub. Keep a separate
backup of the encrypted keys and store the passphrase in a password manager.
Never put it in a command argument, a GitHub secret, a log or chat.

For stronger isolation, run `init <new-private-directory>` without
`--install-public` on an offline machine. Transfer only the public files
to the checkout. Encryption at rest does not protect a compromised computer.

| Output | Handling |
| --- | --- |
| `gummy-root-private.pem` | Keep offline when possible. Never upload it or expose it to a runner. |
| `gummy-release-private.pem` | Encrypted local signing key. `sign --key-file` prompts for its passphrase. CI uses only the release key, never the shared local passphrase. |
| `public/` | Copy only `root-public.pem`, `manifest.min.json` and `manifest.sig` to `Telegram/Resources/gummy-update/`. Independently compare the root fingerprint with the offline copy. Preserve exact bytes; never reformat the manifest. |

For CI, provision the **decrypted release PEM only** as `GUMMY_RELEASE_KEY`
in the protected `gummygram-stable` environment. Use a trusted secret manager
or pass it directly in memory to `gh secret set` over stdin. Do not use the
encrypted file as the secret, print the PEM, or write a plaintext copy to disk.
The local passphrase also protects the root and must stay off GitHub.

On the development machine, verify the public files with
`py -B Telegram/build/gummy_update_keys.py verify`. Do not replace the upstream
`Telegram/Resources/update/` files. For testing, generate a separate disposable
set and pass `-DGUMMYGRAM_UPDATE_KEYS_DIR=<absolute-path-to-test-public>` instead
of copying it into the repository. Never distribute a test-root client.

### Rotate the release key

Take the latest shipped **public** files to the offline machine. Verify the
root fingerprint and manifest version against the last release record. Use the
original root and its passphrase, not a fresh `init`:

```powershell
$keys = "$env:LOCALAPPDATA\GummyGramKeys"
py -B Telegram/build/gummy_update_keys.py rotate "$keys\stable-2" --root "$keys\stable-1\gummy-root-private.pem" --public "$keys\stable-1\public"
py -B Telegram/build/gummy_update_keys.py verify --public "$keys\stable-2\public"
```

The root stays the same. The new signed manifest increments `manifest_version`,
authorizes the new signer and revokes the previous ID. Ship the updated public
files and replace the environment secret together. A client with the old root
can verify the new manifest carried in the package. Revocation takes effect on
receipt, not retroactively. Generated keys have no automatic expiry; schedule
rotation. Losing the root requires a new trusted installation.

## Preparing a release

1. A fresh direct Windows x64 stable configuration enables the updater when
   the public trust directory is present. A keyless local checkout builds
   without it. For a previously configured Debug tree, explicitly pass
   `-DGUMMYGRAM_GITHUB_UPDATES=ON -DDESKTOP_APP_DISABLE_AUTOUPDATE=OFF`
   and `-DTDESKTOP_BUILD_UPDATE_TESTS=ON` with the test public directory.
   The [CMake gate](../../Telegram/cmake/gummy_updates.cmake) verifies the root
   signature and rejects upstream trust, Store, packaged and non-x64 targets.
2. Protect `dev` and the `gummygram-stable` **environment** with a branch rule
   and required reviewers. Restrict changes to workflows and signing scripts.
   Keep `GUMMY_RELEASE_KEY` out of repository variables and build jobs. Only
   the signing step reads it; that job never runs a downloaded executable.
3. After the rollout tests pass, provision production trust, increment both
   the version and build, and prepare `docs/releases/<four-part-version>.md`.
   CI enables signed updates unless the repository variable
   `GUMMYGRAM_GITHUB_UPDATES` is explicitly `false`. Missing or invalid public
   trust fails the Windows job rather than publishing an unsigned replacement.
   A push to `dev` can publish automatically; manual builds do not publish.
4. Review the exact commit before allowing the signing job. Linux, macOS and
   Windows must all succeed. The Windows verifier checks the previous public
   trust, extracts the signed package and compares all five files. The
   [smoke test](../../Telegram/build/tests/smoke_gummy_update.py) checks a
   locked main executable, rollback, retry and profile isolation. It does not
   log into Telegram or launch the full client. The launcher promotes
   `Updater.exe` separately before the other four replacements.
5. The publisher checks the draft's commit, tag and asset digests before
   making it Latest. If verification fails, inspect the draft before retrying.
   Never reuse a published version or remove the discovery asset from Latest.

## GitHub release contract

Use GitHub's [latest release asset link](https://docs.github.com/en/repositories/releasing-projects-on-github/linking-to-releases)
only for discovery. Reserve **Latest** for complete, stable GummyGram releases.
Draft, prerelease, Canary, pull request and intermediate CI artifacts are not
update sources. These are proposed paths and example versions, not live assets:

```text
GET https://github.com/PH4N7OMx/Gdesktop/releases/latest/download/gummygram-stable-v1.json
```

```json
{
  "schema": 1,
  "product": "GummyGram",
  "channel": "stable",
  "tag": "v7.5.3.2",
  "targets": {
    "win64": {
      "build": 10002,
      "size": 12345678,
      "sha256": "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"
    }
  }
}
```

The example is expanded for readability. Use the compact, sorted output from
[the packager](../../Telegram/build/gummy_updates.py), not hand-edited JSON.
The package lives in `gupdates`, with `auto.json` or `manual.json` identifying
the selected release. Persisted trust uses `tdata/gummy-update-manifest`.
Neither legacy `tupdates` nor `tdata/prefix` supplies GitHub update data.

For this example, build `10001` selects `win64` and downloads:

```text
GET https://github.com/PH4N7OMx/Gdesktop/releases/download/v7.5.3.2/td-update-win-x64-10002
```

- Treat the JSON as an **untrusted locator**, not as the signing-key manifest.
  Bound its size, validate the schema, exact product/channel, numeric tag
  components and build range. Select only a supported `Platform::AutoUpdateKey()`
  and OS baseline. Construct the URL locally from a fixed repository, validated
  tag and expected [Packer filename](../../Telegram/SourceFiles/_other/packer.cpp).
  Never accept arbitrary URLs, install paths, commands or UI text from the file.
- Pin the package to that tag, never to `latest`. A second release during a
  download must not change the bytes being resumed. Follow bounded HTTPS
  redirects only to approved GitHub release hosts. Reopen the original tag URL
  when a temporary download URL expires. Resume only for a matching range and
  file identity; restart a partial download if the server returns a full file.
- Keep one check per installation, independent of accounts. Send no Telegram
  identifiers, credentials or analytics. Respect proxy settings: if only an
  MTProto proxy is allowed, defer and explain rather than connecting directly.
  Back off on network errors, rate limits and missing assets. A missing target
  means no compatible package, not permission to try another architecture.

## Versioning independent of Telegram

Keep `AppVersion` and `AppVersionStr` for the Telegram base and existing data
compatibility. The [version source](../../Telegram/build/version) defines
`GummyRevision` (fourth component, 1-65535) and `GummyBuild` (1017-999999999).
Run `py -B Telegram/build/gummy_updates.py info` to see the effective pair.
For example, `v7.5.3.1` (build `10001`) can receive `v7.5.3.2` (build `10002`)
without any change to Telegram 7.5.3. Never reset the build number on rebase.

Use `GummyBuild` as the stable v2 update base with counter zero, not as a
Canary counter. Wire it through discovery, `RunningUpdateVersion()`, Packer
`-version`, the inner payload, the ready marker and the install-time comparison.
Keep display and OS registration strings separate from the build number.
Unsigned releases use the three-part version. Refuse reused or lower builds and never overwrite
published packages. The verified package must match the selected build exactly.

## Signing and publication

1. Generate a GummyGram root offline. Ship only its public key and the
   root-signed key manifest. Authorize a separate stable release signer and
   keep test and Canary credentials separate. Test key rotation and revocation
   before shipping. Never grant the signing role to ordinary builds or PRs.
2. Have [release.yml](../../.github/workflows/release.yml) build the app,
   `Updater` and helpers together. Finish platform signing before packing.
   For a GitHub-only pilot, restrict a dedicated release key to an isolated
   signing job in a protected GitHub environment. The offline root never
   enters Actions. The pilot uses Ed25519, not the upstream Azure signing tool.
   GitHub hosts files, not the root of trust.
3. Build and verify v2 packages against the **previous shipped client's**
   trust policy. Check the signed channel, platform, architecture, version and
   package contents. Enforce the current 256 MiB whole-download limit and
   1 GiB unpacked limit. A checksum file alone cannot authorize installation.
4. [publish-release.yml](../../.github/workflows/publish-release.yml)
   assembles a draft for the exact successful commit. Verify the expected
   asset list, checksums, index-to-package mapping and upgrade smoke tests.
   Publish and mark it Latest only when complete. Never switch Latest to
   a release without the discovery asset once the channel is live.
5. A broken release is withdrawn from discovery. Ship a corrected build with
   a higher number; never disable verification or downgrade installed clients.
   Withdrawing a release does not recall packages already downloaded.

## Delivery order and release gates

1. **Windows x64 pilot.** Test two consecutive builds with a separate test
   repository and test keys. Require `GummyGram.exe`, `Updater.exe`,
   `jelly-runtime`, the x64 widget helper and Direct3D runtime. Start with
   writable portable installs; offer manual downloads elsewhere.
2. **Stable Windows.** Ship the transition build after the pilot passes.
   Test restart from the tray, sign-in screen and chat list. Stop JellyPlugins
   and widget helpers before replacement. Preserve accounts, `tdata`, local
   archives, plugin data, grants and icon selection. Keep legacy staging and
   trust caches isolated; never apply an old `tupdates` directory blindly.
3. **Linux x64, then macOS arm64.** Check the `Telegram` filename mapping in
   the Linux installer, executable permissions and `TelegramHelpers`. Resolve
   the `Telegram.app` versus `GummyGram.app` staging paths on macOS and verify
   the complete signed, notarized bundle and helpers. Current ad-hoc signing
   is not that gate. Store, Flatpak, Snap, distro-managed and `externalupdater.d`
   installs retain their own update mechanism.

Before enabling each target, run `test_update_verify`, `test_update_unpack`
and, on Windows, `test_update_github` and `test_updater_win` with
`TDESKTOP_BUILD_UPDATE_TESTS=ON`.
Also exercise a real packaged A-to-B upgrade, skipping a version, and a second
check that offers nothing. Test invalid signatures, wrong target/channel,
replayed builds, a changed Latest mid-download, offline resume, insufficient
space, locked files, and interrupted installation. Require recovery to a
runnable version without touching profile data or creating a restart loop.
