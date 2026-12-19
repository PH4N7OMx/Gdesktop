# Справочник JellyPlugins API v2

Клиент передаёт объект `api` в функцию активации. Импортируйте только типы: при запуске нет модуля SDK. Путь ниже рассчитан на `jellyplugins/v2/examples/<имя>/index.ts`.

```ts
import type { Plugin } from "../../sdk";

const activate: Plugin = async api => {
  const last = await api.storage.get("lastRun");
  api.log.info(last === null ? "Первый запуск" : "Повторный запуск");
  await api.storage.set("lastRun", Date.now());
};

export default activate;
```

В манифесте этого примера укажите `"capabilities": ["storage"]`. Категории описывают намерения и не выдают права. Вызовы Telegram зависят от [режима доступа и правил](security.md). SDK и клиент отклоняют лишние поля.

## Telegram

Оба метода принимают `chatId` **строкой**: пользователь — положительный ID, группа — отрицательный, канал или супергруппа — с префиксом `-100`. Не передавайте `@username`, ссылку или число. Чат должен быть загружен в текущем аккаунте, иначе получите `CHAT_UNAVAILABLE`.

### `api.telegram.sendText(params)`

`SendTextParams → Promise<SendTextResult>` · категория `telegram.send`

| Поле | Тип | Требования |
|---|---|---|
| `chatId` | `string` | Обязательно. Адресат в текущем аккаунте |
| `text` | `string` | Обязательно. От 1 до 4096 кодовых единиц UTF-16 |
| `silent` | `boolean` | По умолчанию `false`. При `true` уведомление без звука |

```ts
const { messageId } = await api.telegram.sendText({ chatId, text: "Готово", silent: true });
```

`messageId` — строковый ID сообщения на сервере, не подтверждение прочтения. Поддерживается только обычный текст без разметки, вложений, ответа и предпросмотра ссылок. Нельзя отправить сообщение с оплатой Stars. Если чат недоступен для записи, вызов отклоняется с `CHAT_NOT_WRITABLE`.

**Не повторяйте отправку автоматически при `OUTCOME_UNKNOWN`.** Сообщение могло уйти, даже если клиент не получил его ID.

### `api.telegram.readHistory(params)`

`ReadHistoryParams → Promise<ReadHistoryResult>` · категория `telegram.read`

```ts
const messages = await api.telegram.readHistory({ chatId, limit: 10 });
api.log.info(`Получено сообщений: ${messages.length}`);
```

`chatId` обязателен. `limit` — целое число от 1 до 100, по умолчанию 20. Результат — `ReadonlyArray<{ id: string; text: string }>`. Служебные события пропускаются, поэтому элементов может быть меньше лимита. У медиа без подписи `text` может быть пустым. Метод запрашивает недавние сообщения, а не весь архив. Разрешение на отправку не даёт права читать историю.

## Расписание

### `api.schedule.every(id, seconds, handler, options?)`

`Promise<void>` · категория `schedule` · локально

```ts
await api.schedule.every("heartbeat", 300, async () => {
  await api.storage.set("lastRun", Date.now());
}, { first: "immediate" });
```

`id` — уникальный [ключ](#локальное-хранилище). `seconds` — целое число от 60 до 604800. `first` задаёт первый запуск нового расписания: `after-period` (по умолчанию) или `immediate` после активации. Промис `every` завершается при регистрации, не при первом запуске обработчика.

Одновременно можно зарегистрировать 16 расписаний. Возвращайте промис из обработчика: следующий запуск того же задания не начнётся, пока предыдущий не завершится. Закрытый клиент задания не выполняет. Пропущенные интервалы не воспроизводятся подряд.

### `api.schedule.cancel(id)`

`Promise<void>` · категория `schedule` · локально

`await api.schedule.cancel("heartbeat")` отменяет будущие запуски, но не прерывает текущий обработчик. После завершения отмены ID можно использовать снова.

## Локальное хранилище

Категория `storage`. Данные разделены по аккаунту и ID плагина. Ключи хранилища и расписаний соответствуют `[a-zA-Z0-9][a-zA-Z0-9_.-]{0,63}`.

| Вызов | Результат | Поведение |
|---|---|---|
| `get(key)` | `Promise<JsonValue>` | Возвращает копию значения. Отсутствующий ключ и сохранённый `null` неразличимы |
| `set(key, value)` | `Promise<boolean>` | Возвращает `true` после записи. Ошибка записи отклоняет промис |

Используйте `api.storage.get` и `api.storage.set`. Общий размер хранилища — до 64 КиБ JSON в UTF-8, глубина — до 32. Не передавайте циклические структуры, `undefined`, функции, `NaN` или `Infinity`.

## Настройки и журнал

`api.settings` — синхронный снимок JSON-настроек. Проверяйте тип каждого значения. Сохранение настроек в клиенте перезапускает активный плагин. Для изменяемых данных используйте `storage`.

`api.log.info(message)` и `api.log.error(message)` возвращают `void`. Клиент сохраняет в памяти до 100 строк на плагин, до 2000 символов в каждой. Не записывайте тексты сообщений и личные данные.

## Ошибки

`JellyError` — тип, а не класс для `instanceof`. Обрабатывайте отказ внутри обработчика: необработанное исключение при активации остановит плагин.

```ts
try {
  await api.telegram.sendText({ chatId, text: "Готово" });
} catch (error) {
  if (!(error instanceof Error) || error.name !== "JellyError" || !("code" in error)) throw error;
  if (error.code === "PERMISSION_DENIED") return;
  if (error.code === "OUTCOME_UNKNOWN") {
    api.log.error("Проверьте чат перед повторной отправкой");
    return;
  }
  throw error;
}
```

См. [коды ошибок и лимиты](errors.md), [жизненный цикл](lifecycle.md) и [примеры](examples.md).
