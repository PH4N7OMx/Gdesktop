# Installation and management

1. Open **Settings → Plugins → Install plugin** and choose a `.jelly` file.
2. Check its ID, version and effective access. **View code** shows the source and SHA-256 before installation. The digest identifies content, not the publisher.
3. Choose **Install plugin** or **Replace plugin**. Neither action runs the code.
4. Open the plugin card. Choose **Plugin access**, then **Enable**. If full access applies, review the extra confirmation. Use **Pending actions** to review requests that require a decision.

The declared capabilities describe what the author expects to use, not a technical limit. A plugin that inherits full access can read chat history and send text without another prompt, subject to saved denials.

Choose a global mode or per-plugin override. Controls include stop all, disable, JSON settings, individual/all rule removal, source, log, rollback and uninstall. Updating the same ID stops the old instance, clears permissions and requires enabling the new revision. One previous code/data snapshot supports rollback; rollback clears permissions too.

Uninstall can retain local settings/storage; permissions are removed. Schedules require an open client. Unexpected shutdown requires manual enabling. Missing host or unavailable isolation fails with a status message; there is no bypass.
