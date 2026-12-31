# Epitaxy SDK

English | [简体中文](README.zh-CN.md)

[![CI](https://github.com/epitaxylabs/epitaxy-sdk/actions/workflows/ci.yml/badge.svg)](https://github.com/epitaxylabs/epitaxy-sdk/actions/workflows/ci.yml)
[![PyPI](https://img.shields.io/pypi/v/epitaxy)](https://pypi.org/project/epitaxy/)
[![npm](https://img.shields.io/npm/v/@epitaxy/client)](https://www.npmjs.com/package/@epitaxy/client)

**Real hardware tests for AI-written firmware.** [Epitaxy](https://epitaxy.dev) flashes your firmware onto a real
MCU dev board, drives its pins, measures them with logic analyzers, scopes and current sense, and returns
pass/fail against your test plan, with the measurements and captures behind every verdict.

![Demo: an AI agent's ESP32-S3 firmware compiles, but the LED data pin gives 0 pulses on a real board. Without a board the agent changes the wrong part. With a board it finds the fault, and the fixed firmware gives 468,012 pulses a second.](docs/media/epitaxy-demo.gif)

This repo has the client side: Python and TypeScript clients, MCP setup for coding agents, the test-plan format,
and runnable examples. Questions, ideas and board requests go to
[Discussions](https://github.com/epitaxylabs/epitaxy-sdk/discussions).

> **[Documentation](https://epitaxy.dev/docs/)**: quick start, guides, a page for each peripheral, and the complete reference.
>
> The API is versioned by the plan schema (`fp-testplan/0.1`); breaking changes get a new version.

**Try it now, without an account.** Our example firmware, a real board:

```bash
claude mcp add --transport http epitaxy https://epitaxy.dev/mcp
```

Then ask: *"Run an Epitaxy example with a mistake in it, and show me what the test found."*

## 1. Get an API key

Sign up at **[epitaxy.dev](https://epitaxy.dev)**, open **Account → API keys → Create key**, and export it:

```bash
export EPITAXY_API_KEY=fpu_...
```

New accounts start on the free plan: 30 test runs a month. A run is one job that ends in a pass or fail verdict,
and includes its first minute of board time; time beyond that is billed per second ($0.15 a minute). Runs that end
in an error, or are lost to a station fault, are free.

## 2. Use it from a coding agent (MCP)

```bash
claude mcp add --transport http epitaxy https://epitaxy.dev/mcp \
  --header "Authorization: Bearer $EPITAXY_API_KEY"
```

Any MCP client that speaks streamable HTTP works the same way: URL `https://epitaxy.dev/mcp`, header
`Authorization: Bearer <key>`. [Settings for Codex, Cursor, VS Code, OpenCode, Pi, Kimi Code and Qwen Code](https://epitaxy.dev/docs/agents/).
The agent gets these tools:

| Tool | What it does |
|---|---|
| `list_boards` | Boards online, their wired and capturable pins, rig capabilities |
| `get_plan_guide` | The plan-writing guide (and JSON schema) |
| `validate_plan` | Schema check + which boards could run it; nothing runs |
| `submit_test` | Submit a plan with firmware (`files_base64`, or `uploads` for big files); optional `wait_s` |
| `wait_for_result` / `get_result` | Job state, verdict, per-check results |
| `get_waveform` | What a capture or scope step recorded: edges, frequency, high time, an ASCII trace |
| `get_artifact` / `get_artifact_url` | Console and logs as text; download URL for any artifact (captures) |
| `create_upload_url` | Presigned upload for firmware over ~3 MB |
| `list_jobs` / `cancel_job` | Your recent jobs; cancel one that is queued or running |

Then ask: *"Write firmware for the ESP32-S3-DevKitC-1 that blinks GPIO4 at 10 Hz, 50% duty, and verify it on real
hardware."* `list_boards` shows which boards are online, their wired pins, and radio settings.

## 3. Use it from code

### Python

```bash
pip install epitaxy
```

```python
from epitaxy import Epitaxy

ep = Epitaxy()                                    # EPITAXY_API_KEY from the environment
job = ep.submit("plan.json", files={"build/merged.bin": "build/merged.bin"}, wait_s=120)
print(job.verdict)                                # "pass" | "fail" | "error"
print(job.summary)
print(job.text("console_1.txt"))                  # text artifacts
print(job.waveform(2))                            # what capture step 2 recorded: edges, frequency, ASCII trace
job.download("capture_3.npz", "out/")             # any artifact, e.g. logic captures (numpy .npz)
```

### TypeScript / JavaScript

Zero dependencies; Node 18+, Deno, Bun or the browser.

```bash
npm install @epitaxy/client
```

```ts
import { Epitaxy } from "@epitaxy/client";
import { readFile } from "node:fs/promises";

const ep = new Epitaxy();                          // EPITAXY_API_KEY from the environment
const plan = JSON.parse(await readFile("plan.json", "utf8"));
const job = await ep.submit(plan, { files: { "build/merged.bin": await readFile("build/merged.bin") }, waitS: 120 });
console.log(job.verdict, job.summary);
```

Both clients repeat calls that only read (such as waiting for a result) after a network error. Submitting is never repeated,
so a test cannot run twice by accident. `job.cancel()` also stops a running job, after its current step.

### GitHub Actions

```yaml
- uses: epitaxylabs/epitaxy-sdk@v0
  with:
    plans: tests/*.json                  # every plan is one test run
    api-key: ${{ secrets.EPITAXY_API_KEY }}
```

Build the firmware in an earlier step. Each plan's image path is relative to `working-directory` (default: the repository). The measured
values appear in the job summary, and the job fails when a test does.

### Anything else

It's JSON-RPC over HTTPS. One call:

```bash
curl -s https://epitaxy.dev/mcp \
  -H "Authorization: Bearer $EPITAXY_API_KEY" -H "Content-Type: application/json" \
  -H "Accept: application/json, text/event-stream" \
  -d '{"jsonrpc":"2.0","id":1,"method":"tools/call","params":{"name":"list_boards","arguments":{}}}'
```

## 4. Write a test plan

A plan says which board, which firmware, which pins matter, and what to do and check. A minimal one
([`examples/plans/blinky.json`](examples/plans/blinky.json)):

```json
{
  "schema": "fp-testplan/0.1",
  "name": "blinky acceptance",
  "target": { "board": "ESP32-S3-DevKitC-1", "mcu": "ESP32-S3" },
  "images": { "app": { "file": "build/merged.bin", "format": "bin", "load_address": 0 } },
  "signals": { "LED": "GPIO4" },
  "steps": [
    { "type": "flash" },
    { "type": "console", "pattern": "app ready", "within_ms": 3000 },
    { "type": "capture", "signals": ["LED"], "duration_ms": 500,
      "checks": [
        { "kind": "frequency", "signal": "LED", "expect": { "value": 10, "tol_pct": 2 } },
        { "kind": "duty", "signal": "LED", "expect": { "value": 50, "tol": 2 } } ] }
  ]
}
```

- Step types: flash, reset, power, supply, wait, drive, connect, pattern, console, memory, current, capture, generate, scope,
  emulate, wifi, ble (what a board supports is in `list_boards`).
- Capture (logic) checks: frequency, duty, pulse_width, edge_count, level, latency, uart, spi, i2c, can, i2s, ir, lcd.
- Scope (analog) checks: vfreq, vpp, vmean, vrms, vmin, vmax, shape. For boards with analog pins in `list_boards`.
- Stimulus: PIO-timed patterns during a capture. Emulated peripherals: I²C target with registers, UART peer with scripted replies.

Full guide: [`docs/testplan.md`](docs/testplan.md). JSON schema: [`schema/fp-testplan-0.1.json`](schema/fp-testplan-0.1.json).
Agents can fetch both with `get_plan_guide`.

## Examples

| Path | What |
|---|---|
| [`examples/smart-lamp/`](examples/smart-lamp/) | **Start here.** A complete ESP32-S3 project: firmware, three test plans, and a script that builds it and tests it on a real board |
| [`examples/peripherals/`](examples/peripherals/) | One small program and test plan for each peripheral: ADC, PWM, interrupts, UART, SPI, I2C, I2S, displays, infrared, TWAI/CAN, Wi-Fi, BLE |
| [`examples/plans/blinky.json`](examples/plans/blinky.json) | Minimal plan for your own ESP32-S3-DevKitC-1 build |
| [`examples/esp32s3/`](examples/esp32s3/) | Test firmware (PlatformIO) and plans for the ESP32-S3: pins and UART, Wi-Fi (HTTP + MQTT), BLE |
| [`examples/try-it/`](examples/try-it/) | Tour of the plan format, for reading: it targets a simulated board that is not online |
| [`examples/python/run_plan.py`](examples/python/run_plan.py) | Validate, run, print the summary and console; exit code = verdict (CI-friendly) |
| [`examples/js/run-plan.mjs`](examples/js/run-plan.mjs) | The same in Node |

## Results

Every job returns a verdict per step and per check, with the measured value and the expectation, e.g.
`frequency LED  10.0 Hz  expect [9.8, 10.2]`. Artifacts include console logs, flash logs, emulator transcripts,
`result.json`, and raw logic captures: `capture_N.npz` holds `samples` (one uint32 word per sample), `samplerate`, and the signal `names` with their `bits` in the word. They're kept for
30 days.

## Development

`python/`: `pip install -e .[dev]`, then `pytest`. `js/`: `npm ci`, `npm run build` (commit `dist/`), `npm test`. CI runs both and
checks every example plan against the schema. `docs/testplan.md` and `schema/` are copies: when the plan format changes on the
service, `python tools/update_plan_format.py` (needs an API key) fetches the current ones.

## License

MIT. See [LICENSE](LICENSE).
