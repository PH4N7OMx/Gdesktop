import type {
  Capability, JellyApi, JellyError, Methods, Plugin, ReadHistoryResult, SendTextParams,
} from "../sdk";

export const capabilities: Capability[] = ["telegram.read", "telegram.send", "schedule", "storage"];

export const activate: Plugin = async (api: JellyApi) => {
  const request: SendTextParams = { chatId: "-123", text: "Example" };
  const sent: Methods["telegram.sendText"]["result"] = await api.telegram.sendText(request);
  const messages: ReadHistoryResult = await api.telegram.readHistory({ chatId: request.chatId });
  await api.storage.set("receipt", { id: sent.messageId, count: messages.length });
  await api.schedule.every("refresh", 60, async () => {
    const value = await api.storage.get("receipt");
    if (value !== null) api.log.info("Receipt available");
  }, { first: "after-period" });
  await api.schedule.cancel("refresh");
};

export function checkTypes(api: JellyApi, error: JellyError) {
  if (error.code === "FLOOD_WAIT") return error.retryAfter;
  // @ts-expect-error Chat IDs are strings, not JS numbers.
  api.telegram.readHistory({ chatId: 123 });
  // @ts-expect-error Only the documented schedule policies are supported.
  api.schedule.every("task", 60, () => {}, { first: "later" });
  // @ts-expect-error Functions cannot be persisted as JSON.
  api.storage.set("callback", () => {});
  // @ts-expect-error Settings are a read-only snapshot.
  api.settings.enabled = true;
}
