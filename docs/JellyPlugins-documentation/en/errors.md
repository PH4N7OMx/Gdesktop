# Errors and limits

SDK calls reject with a `JellyError`. Use `code` to decide what to do, not `message`. `stage` identifies the source, such as `validation` or `client`. `retryAfter` is a delay in seconds, or `0` if unspecified. Telegram may return additional codes. See the [error handling example](api.md#errors).

| Code | Meaning |
|---|---|
| `PERMISSION_DENIED` | User or saved rule denied the action |
| `PERMISSION_REVOKED` | Access revoked during reading |
| `REQUEST_EXPIRED` | Deadline expired |
| `OUTCOME_UNKNOWN` | Send may have succeeded; do not retry automatically |
| `CHAT_UNAVAILABLE` / `CHAT_NOT_WRITABLE` | Unloaded/unavailable peer or Stars required |
| `FLOOD_WAIT` / `RATE_LIMIT` | Respect delay/operation limits |
| `RATE_STATE_UNAVAILABLE` | Corrupted persisted rate state |
| `STORAGE_WRITE_FAILED` / `STATE_WRITE_FAILED` | Persistence failed |
| `METHOD_UNAVAILABLE` / `INVALID_PARAMETER` | Unsupported method/parameters |
| `INVALID_OBJECT` | Missing required fields, unexpected fields or incorrect object shape |
| `INVALID_JSON_VALUE` / `JSON_LIMIT` | Use plain JSON and reduce its size or nesting |
| `INVALID_SCHEDULE` / `SCHEDULE_LIMIT_OR_DUPLICATE` | Check the handler, schedule ID and active schedule count |
| `REQUEST_LIMIT` | Wait for outstanding calls before submitting more |
| `INSTANCE_STOPPED` | The plugin is stopping; do not start new calls in cleanup |

JS heap 64 MiB, stack 512 KiB, turn 250 ms, 10000 microtasks/turn, 32 pending calls, 16 schedules. The native process has separate limits. Up to 20 Telegram operations/hour/plugin and 60/account; full mode cannot bypass limits. API deadline: 30 seconds; approval: 5 minutes. Launch/isolation errors appear in status and log.
