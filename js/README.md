# @epitaxy/client

Test firmware on a real ESP32-S3 board, from TypeScript or JavaScript. [Epitaxy](https://epitaxy.dev) flashes your image, drives and
measures the pins with a logic analyzer, and returns pass or fail with the measured values. No dependencies. Node 18+, Deno, Bun.

```bash
npm install @epitaxy/client
export EPITAXY_API_KEY=fpu_...     # free at https://epitaxy.dev/account/ : 30 runs a month, no card
```

```ts
import { Epitaxy } from "@epitaxy/client";
import { readFile } from "node:fs/promises";

const ep = new Epitaxy();
const plan = JSON.parse(await readFile("plan.json", "utf8"));
const job = await ep.submit(plan, { files: { "build/merged.bin": await readFile("build/merged.bin") }, waitS: 300 });
console.log(job.verdict, job.summary);
```

- [Everything the client can do](https://epitaxy.dev/docs/typescript/)
- [Write a test plan](https://epitaxy.dev/docs/test-plans/)
- [Use it from an AI agent over MCP](https://epitaxy.dev/docs/agents/), without this package

MIT license.
