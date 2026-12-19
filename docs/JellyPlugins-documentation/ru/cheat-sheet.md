# Шпаргалка API

| Метод | Параметры | Результат |
|---|---|---|
| `api.telegram.sendText` | `{ chatId: string, text: string, silent?: boolean }` | `Promise<SendTextResult>` |
| `api.telegram.readHistory` | `{ chatId: string, limit?: number }` | `Promise<ReadHistoryResult>` |
| `api.schedule.every` | `(id, seconds, handler, options?)` | `Promise<void>` |
| `api.schedule.cancel` | `(id)` | `Promise<void>` |
| `api.storage.get` | `(key)` | `Promise<JsonValue>` (нет ключа — `null`) |
| `api.storage.set` | `(key, value)` | `Promise<boolean>` |
| `api.log.info / error` | `(message)` | `void` |
| `api.settings` | Свойство | Снимок настроек только для чтения |

Ограничения — в [API](api.md), правила доступа — в [разрешениях](security.md). Типы `jellyplugins/v2/sdk.d.ts` генерируются из `contract.json`. Обрабатывай отказ пользователя и `OUTCOME_UNKNOWN`; неизвестный исход отправки нельзя автоматически повторять.
