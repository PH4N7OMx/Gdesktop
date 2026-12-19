# JellyPlugins SDK v2

Write a TypeScript or JavaScript plugin for GummyGram, check the SDK types and package a single `.jelly` file. Node.js and npm are development tools; users do not need them to run a plugin. API 1 packages and permissions are not migrated.

```powershell
npm ci
npm run check
npm test
npm run pack:hello
```

Install `v2/examples/hello/dist/jelly.hello.jelly` in **Settings > Plugins** and enable it. Open the activity log to check activation. For an example with settings, storage and a schedule, run `node v2/pack.mjs v2/examples/counter`. Neither example needs chat access.

[API reference](../docs/JellyPlugins-documentation/en/api.md) | [Examples](../docs/JellyPlugins-documentation/en/examples.md) | [Runtime and packaging](v2/README.md) | [Implementation plan](../docs/maintainers/jellyplugins-v2-plan.md)

The SDK tests run without a Telegram account. They do not verify the native helper, OS isolation or client UI. Run the platform checks in GitHub Actions before release.
