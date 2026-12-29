# epitaxy

Test firmware on a real ESP32-S3 board, from Python or CI. [Epitaxy](https://epitaxy.dev) flashes your image, drives and measures the pins
with a logic analyzer, and returns pass or fail with the measured values.

```bash
pip install epitaxy
export EPITAXY_API_KEY=fpu_...     # free at https://epitaxy.dev/account/ : 30 runs a month, no card
```

```python
from epitaxy import Epitaxy

plan = {
    "schema": "fp-testplan/0.1",
    "name": "blinky",
    "target": {"board": "ESP32-S3-DevKitC-1", "mcu": "ESP32-S3"},
    "images": {"app": {"file": "merged.bin", "format": "bin", "load_address": 0}},
    "signals": {"LED": "GPIO4"},
    "steps": [
        {"type": "flash"},
        {"type": "capture", "signals": ["LED"], "duration_ms": 500,
         "checks": [{"kind": "frequency", "signal": "LED", "expect": {"value": 10, "tol_pct": 2}}]},
    ],
}
job = Epitaxy().submit(plan, files={"merged.bin": "build/merged.bin"}, wait_s=300)
print(job.verdict)       # "pass", "fail" or "error"
print(job.summary)       # every check with its measured value
```

- [Quick start](https://epitaxy.dev/docs/quickstart/)
- [Everything the client can do](https://epitaxy.dev/docs/python/)
- [Write a test plan](https://epitaxy.dev/docs/test-plans/)
- [Use it from an AI agent over MCP](https://epitaxy.dev/docs/agents/), without this package
- [Example projects](https://github.com/epitaxylabs/epitaxy-sdk/tree/main/examples)

MIT license.
