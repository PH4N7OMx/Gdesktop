import type { Plugin, ScheduleHandler } from "../../sdk";

const activate: Plugin = async api => {
  const { seconds = 60 } = api.settings;
  if (typeof seconds !== "number" || !Number.isInteger(seconds) || seconds < 60 || seconds > 604800) {
    throw new Error("Set seconds to an integer between 60 and 604800.");
  }
  const increment: ScheduleHandler = async () => {
    const previous = await api.storage.get("runs");
    const runs = typeof previous === "number" ? previous + 1 : 1;
    await api.storage.set("runs", runs);
    api.log.info(`Completed runs: ${runs}`);
  };
  await api.schedule.every("counter", seconds, increment, { first: "immediate" });
};

export default activate;
