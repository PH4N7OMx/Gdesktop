import type { Plugin } from "../../sdk";

const activate: Plugin = api => {
  api.log.info("JellyPlugins activated");
};

export default activate;
