# Examples

Both examples run locally without reading chats or sending messages. Run these commands from `jellyplugins` after `npm ci`.

| Example | What it demonstrates | Package command |
|---|---|---|
| `v2/examples/hello` | Activation and logging | `npm run pack:hello` |
| `v2/examples/counter` | Settings, scheduling and persistent state | `node v2/pack.mjs v2/examples/counter` |

Install `v2/examples/counter/dist/jelly.counter.jelly`, enable it and open the activity log. The first run should show `Completed runs: 1`. The counter increments once a minute by default. Save `{"seconds": 120}` in plugin settings: the plugin restarts with the new interval and keeps its count. A failed write does not produce a success message.

[Your first plugin](quickstart.md) · [API reference](api.md)

Runtime tests intercept API calls without real Telegram sends. Native protocol/isolation tests use separate fixtures. Passing JS tests is not native isolation evidence.
