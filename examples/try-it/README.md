# Tour of the plan format

[`plan.json`](plan.json) uses most of the plan format in one place: console, memory, current, captures with UART/I²C decode,
and a button-to-echo latency check. Read it next to [`docs/testplan.md`](../../docs/testplan.md).

It targets a **simulated** NUCLEO-F411RE (`"format": "sim"`; `sim_fw/demo.json` describes its behaviour), and epitaxy.dev has no
simulated station online, so it validates but cannot run there. To run something on a real board, start with
[`../smart-lamp`](../smart-lamp).
