# JellyPlugins API v2 reference

GummyGram passes `api` to your activation function. Import types only: there is no SDK module to load at runtime. The path below assumes `jellyplugins/v2/examples/<name>/index.ts`.

```ts
import type { Plugin } from "../../sdk";

const activate: Plugin = async api => {
  const last = await api.storage.get("lastRun");
  api.log.info(last === null ? "First run" : "Returning user");
  await api.storage.set("lastRun", Date.now());
};

export default activate;
```

Declare `"capabilities": ["storage"]` in this example's manifest. Categories describe intent, not permissions. [Access modes and rules](security.md) control Telegram operations. Both the SDK and client reject unknown fields.

## Telegram

Both methods take a **string** `chatId`: a positive user ID, a negative group ID, or a channel or supergroup ID with the `-100` prefix. Do not pass a username, URL or number. The current account must have the chat loaded, or the call fails with `CHAT_UNAVAILABLE`.

### `api.telegram.sendText(params)`

`SendTextParams → Promise<SendTextResult>` · category `telegram.send`

| Field | Type | Requirements |
|---|---|---|
| `chatId` | `string` | Required. Destination in the current account |
| `text` | `string` | Required. 1–4096 UTF-16 code units |
| `silent` | `boolean` | Defaults to `false`. Set to `true` to send without a notification sound |

```ts
const { messageId } = await api.telegram.sendText({ chatId, text: "Done", silent: true });
```

`messageId` is a server message ID string, not a read receipt. Only plain text is supported. You cannot add formatting, attachments, replies or link previews, or pay Stars to send. A chat that does not accept free text messages returns `CHAT_NOT_WRITABLE`.

**Never automatically retry `OUTCOME_UNKNOWN`.** Telegram may have accepted the message even though the client did not receive its ID.

### `api.telegram.readHistory(params)`

`ReadHistoryParams → Promise<ReadHistoryResult>` · category `telegram.read`

```ts
const messages = await api.telegram.readHistory({ chatId, limit: 10 });
api.log.info(`Messages received: ${messages.length}`);
```

`chatId` is required. `limit` is an integer from 1 to 100, default 20. The result is a `ReadonlyArray<{ id: string; text: string }>`. The client skips service messages, so the array may be shorter than requested. Media without a caption may have empty `text`. This method requests recent messages, not a full archive. Permission to send does not grant permission to read.

## Scheduling

### `api.schedule.every(id, seconds, handler, options?)`

`Promise<void>` · category `schedule` · local

```ts
await api.schedule.every("heartbeat", 300, async () => {
  await api.storage.set("lastRun", Date.now());
}, { first: "immediate" });
```

`id` is a unique [key](#local-storage). `seconds` must be an integer from 60 to 604800. `first` controls the first run of a new schedule: `after-period` (default) or `immediate` after activation. The promise resolves when registration succeeds, not when the handler runs.

Each plugin can register up to 16 schedules. Return your handler's promise so the next run waits for completion. Jobs run only while the client is open. Missed intervals do not cause a burst of calls.

### `api.schedule.cancel(id)`

`Promise<void>` · category `schedule` · local

`await api.schedule.cancel("heartbeat")` cancels future runs without interrupting a running handler. You may reuse the ID once cancellation completes.

## Local storage

Category `storage`. Each plugin ID has its own store per account. Both storage keys and schedule IDs must match `[a-zA-Z0-9][a-zA-Z0-9_.-]{0,63}`.

| Call | Result | Behavior |
|---|---|---|
| `get(key)` | `Promise<JsonValue>` | Returns a copy. Missing keys and stored `null` both return `null` |
| `set(key, value)` | `Promise<boolean>` | Resolves to `true` after persistence. Write failures reject the promise |

Use `api.storage.get` and `api.storage.set`. The entire store must fit in 64 KiB of UTF-8 JSON, with a maximum depth of 32. Do not pass circular objects, `undefined`, functions, `NaN` or `Infinity`.

## Settings and logs

`api.settings` is a synchronous snapshot of the user's JSON settings. Check the type of each value. Saving settings in the client restarts an enabled plugin. Use `storage` for mutable state.

`api.log.info(message)` and `api.log.error(message)` return `void`. The client keeps up to 100 entries per plugin in memory and truncates each message to 2000 characters. Keep message contents and personal data out of logs.

## Errors

`JellyError` is a type, not a constructor for `instanceof`. Catch expected failures in your handler. An unhandled exception during activation stops the plugin.

```ts
try {
  await api.telegram.sendText({ chatId, text: "Done" });
} catch (error) {
  if (!(error instanceof Error) || error.name !== "JellyError" || !("code" in error)) throw error;
  if (error.code === "PERMISSION_DENIED") return;
  if (error.code === "OUTCOME_UNKNOWN") {
    api.log.error("Check the chat before sending again");
    return;
  }
  throw error;
}
```

See [errors and limits](errors.md), [lifecycle](lifecycle.md) and [examples](examples.md).
