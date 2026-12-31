# Writing a test plan (fp-testplan/0.1)

This page is written for the LLM (or person) that writes plans. Machine-readable schema:
`schema/fp-testplan-0.1.json`. Full example: `examples/try-it/plan.json`. Check a plan without running it
with `ep.validate(plan)` (Python / TypeScript) or the `validate_plan` MCP tool.

## Shape

```json
{
  "schema": "fp-testplan/0.1",
  "name": "short name",
  "target": {"board": "NUCLEO-F411RE", "mcu": "STM32F411RETx"},
  "images": {"app": {"file": "build/app.elf", "format": "elf"}},
  "power": {"vdd": 3.3},
  "signals": {"LED": "PA5", "TX": "PA2"},
  "timeout_s": 60,
  "steps": [ ... ]
}
```

- `signals` maps your names to **MCU pin names**. You never name station hardware; the station maps pins to
  its channels. A plan that uses a pin the board isn't wired for is rejected before anything runs.
- Steps run in order. A failed step stops the job unless it has `"continue_on_fail": true`.
- The DUT is powered on before step 0 and off after the last step.
- Use `elf` images when you can: `memory` steps by symbol need the ELF.

## Steps

| type | what it does | key fields |
|---|---|---|
| `flash` | Program an image; resets and runs it by default. A plan with `images` needs one | `image`, `verify`, `run` |
| `reset` | Pulse the reset pin (or reset via the probe) | `method`, `hold_ms` |
| `power` | Board power `on` / `off` / `cycle` | `state`, `off_ms` |
| `wait` | Sleep | `ms` |
| `console` | Wait for a regex on the board's UART console (VCOM). Resets first so boot text is caught | `pattern`, `within_ms`, `baud`, `absent` |
| `memory` | Read a variable through the debug probe | `symbol` or `address`, `ctype`, `expect` and/or `changes` |
| `current` | MCU (`idd`) or whole-board (`vbus`) current | `duration_ms`, `avg_ma`, `peak_ma` |
| `drive` | Drive a DUT **input** high/low (or release it). It stays driven through later steps until `release`, `pulse_ms`, or a `flash` or `power` step | `signal`, `level`, `pulse_ms` |
| `connect` | Join DUT pins with a jumper, e.g. TX to RX for a loopback | `signals`, `state` |
| `capture` | Record signals with the logic analyzer, run `during` actions, evaluate `checks` | `signals` (≤ 16), `duration_ms`, `during`, `checks` |
| `emulate` | Act as a peripheral for the DUT (T8) while nested `steps` run, then check what it saw | `device`, `steps`, `expect_i2c` / `expect_received_text` |
| `generate` | Signal generator output on an analog output pin (e.g. into a DUT ADC input) | `signal`, `waveform`, `hz`, `vpp`, `offset_v`, `duty_pct`, `state` |
| `scope` | Record analog signals (≤ 4) with the oscilloscope, run `during` actions (`generate`, `wait`), evaluate analog `checks` | `signals`, `duration_ms`, `samplerate_hz`, `range_v`, `during`, `checks` |

Actions allowed in `capture.during`: `drive`, `reset`, `power`, `wait`, and **`pattern`** (T7). A pattern is a
waveform played into a DUT input with ~7 ns timing:

```json
{"type": "pattern", "signal": "BTN", "square": {"hz": 100, "duty_pct": 30}, "repeat": 0, "at_ms": 20}
{"type": "pattern", "signal": "ENC_A", "edges": [[1, 250], [0, 250]], "repeat": 40, "init": "low", "at_ms": 10}
```

- `edges` is a list of `[level, microseconds]` pairs, played `repeat` times. With `square`, `repeat` is the
  number of periods.
- `repeat: 0` plays until the capture ends.
- After a finite pattern the pin holds the last level.
- Patterns with the same `at_ms` start on the same clock.
- The pin is contention-checked for both levels first.

## Joining pins (`connect`)

The rig can join DUT pins with a jumper, so firmware can receive what it sends:

```json
{"type": "connect", "signals": ["MOSI", "MISO"]}
{"type": "connect", "signals": ["MOSI", "MISO"], "state": "off"}
```

- Put it after the step that shows the firmware is running (`console`). The station checks that at most one of the pins is an
  output and refuses to join two outputs.
- A jumper stays through later steps until it is switched off, or until a `flash` or `power` step removes it.
- `list_boards` shows how many jumpers the rig has (`rig.jumpers`). They have about 100 ohms: good for a few MHz.
- CAN / TWAI without a transceiver: join TX and RX and use the controller's self-test (no-acknowledge) mode.

## Emulating a peripheral (T8)

The rig plays the device the firmware talks to, such as a sensor or a modem. The nested `steps` run while the
device is live. Afterwards the station checks what the emulator saw.

```json
{"type": "emulate",
 "device": {"kind": "i2c_target", "scl": "SCL", "sda": "SDA", "addr": 72, "registers": {"0x00": "0c 80"}},
 "steps": [{"type": "console", "pattern": "temp_raw=3200", "within_ms": 500, "from_reset": false}],
 "expect_i2c": [{"addr": 72, "rw": "write", "data": "00"}, {"addr": 72, "rw": "read", "data": "0c 80"}]}
```

- **`i2c_target`:** a register-file device. A write's first byte sets the register pointer; further bytes are
  stored, and reads auto-increment. The rig provides the 2.2 k pull-ups. A DUT addressing the wrong address
  shows up as an `ack: false` transaction.
- **`uart_peer`:** set `listen` to the DUT's TX pin and `talk` to its RX pin, plus `baud`, `echo`, and
  `replies: [{"match": "AT\r\n", "reply": "OK\r\n"}]` (text, or hex with `match_is_hex`/`reply_is_hex`). Check
  what the DUT sent with `expect_received_text` / `expect_received_hex`.
- **Nested steps:** `wait`, `reset`, `console`, `memory`, `current` and `capture`. Use `"from_reset": false` on
  console steps unless you want the DUT reset while the device is live.
- **Time limit:** the whole block holds the rig, so keep it under 60 s.
- **SPI targets:** not on R1, which has only two stimulus buses. They need v0.9's four.

## Capture checks (`checks[].kind`)

| kind | measures | `expect` unit |
|---|---|---|
| `frequency` | rising-edge rate | Hz |
| `duty` | % high over whole periods | % |
| `pulse_width` | `polarity` high/low, `stat` min/max/mean | µs |
| `edge_count` | number of `rising`/`falling`/`any` edges | count |
| `level` | `high`/`low` throughout, or `at_ms` | — |
| `latency` | **every** `start` edge → first `end` edge at or after it; all must be in range. A missing answer shows as a long time. `"stat": "first"` = only the first one. 0 = in the same sample | µs |
| `uart` | decode TX line; `contains_text`, `contains_hex`, `pattern`. Characters with a wrong stop or parity bit do not count | — |
| `spi` | decode with `sck`, `mosi`, `miso`, `cs`, `mode`; `expect` = transfers in order (one per CS frame) | hex |
| `i2c` | decode `scl`/`sda`; `expect` = transactions `{addr, rw, data, ack}` in order | hex |
| `can` | decode CAN / TWAI on a controller's TX or RX; `bitrate`, `expect` = frames `{id, extended, data, rtr, ack}` in order | hex |
| `i2s` | decode `bclk`/`ws`/`data`; `bits`, `sample_rate`, and per channel (`left`, `right`) `tone_hz` and `peak_pct` | Hz, % of full scale |
| `ir` | decode NEC remote-control frames, with or without carrier; `expect` = `{address, command}` in order, `carrier_hz`, `idle` | — |
| `lcd` | decode a display bus: SPI (`sck`, `mosi`) or 8-bit parallel (`wr`, `data` = D0..D7), with `dc` and `cs`; `expect` = commands `{cmd, data}` in order, `pixels` = `{x, y, rgb}` | — |

`spi` also fails when most changes on `mosi` come on the clock edge where `mode` reads the data: the sender uses the wrong clock
phase, even if the bytes look right.

`spi` and `lcd` ignore spikes on the clock, chip-select and D/C lines (shorter than 60 ns and than half a clock pulse): they are
crosstalk in the wiring. The result says how many there were.

Numbers in JSON are decimal: CAN id 0x123 is 291, display command 0x2C is 44. An `lcd` check also draws what the display would
show, as the artifact `display_N.png` (RGB565 pixels, after the usual 0x2A / 0x2B / 0x2C commands).

Numeric expectations: `{"min": a, "max": b}`, or `{"value": v, "tol": t}` / `{"value": v, "tol_pct": p}`.

## Analog: `generate` and `scope`

Analog pins are listed per board in `list_boards` as `analog_inputs` (scope channels) and `analog_outputs`
(signal generator channels); name them in `signals` like any pin. A plan can `require` the instruments:
`"requires": {"scope": {"analog_channels": 2}, "signal_generator": {"channels": 1}}`.

```json
{"type": "scope", "signals": ["DAC"], "duration_ms": 20, "samplerate_hz": 1000000, "range_v": [-5, 5],
 "during": [{"type": "generate", "signal": "GEN", "waveform": "sine", "hz": 1000, "vpp": 2.0, "offset_v": 0}],
 "checks": [{"kind": "vfreq", "signal": "DAC", "expect": {"value": 1000, "tol_pct": 1}},
            {"kind": "vpp", "signal": "DAC", "expect": {"value": 2.0, "tol_pct": 10}},
            {"kind": "shape", "signal": "DAC", "waveform": "sine", "min_match": 0.98}]}
```

- Waveforms: `sine`, `square`, `triangle`, `sawtooth`, `pulse`, `dc`, `noise`. `vpp` is peak-to-peak and
  `offset_v` the centre.
- Analog checks: `vfreq` (Hz, mid-level crossings with 10 % hysteresis), `vpp`, `vmean`, `vrms`, `vmin`, `vmax`
  (volts; min/max/pp use the 0.5 / 99.5 percentiles so single spikes don't count), and `shape`: correlation
  with an ideal `sine` / `square` / `triangle` / `sawtooth` at the measured frequency (1 = identical; a clean
  signal scores > 0.98).
- Generators started in `scope.during` stop when the scope step ends; a standalone `generate` runs until the
  job ends or a `generate` with `"state": "off"`. Generators start before recording begins (some stations
  can't change outputs while recording), so `at_ms` may be ignored.
- Capture at least 10 periods, with a sample rate of ≥ 100 samples per period for good `shape` scores.
  `get_waveform` on a scope step shows a min/max envelope and a sparkline.

## Programmable power supply (`supply`)

Boards with a programmable supply list their rails in `list_boards` as `supplies`, e.g.
`{"VIN": {"max_v": 5.5, "max_a": 1.0}}`. A `supply` step sets a rail, switches it, waits `settle_ms`, then
measures; checks are optional:

```json
{"type": "supply", "rail": "VIN", "voltage_v": 3.3, "current_limit_ma": 200, "settle_ms": 200,
 "expect_current_ma": {"max": 120}, "expect_mode": "CV"}
{"type": "supply", "rail": "VIN", "state": "off"}
```

- Results always carry the measured `voltage_v`, `current_ma` and `mode`. `CC` means the supply is limiting
  the current (a short, a stuck regulator, or inrush above the limit); `CV` is normal.
- A rail's `max_v` / `max_a` are hard limits: plans asking for more don't match the board.
- Every rail the plan switched on is switched off when the job ends, pass or fail.
- Typical uses: power the DUT from a known voltage, measure run/sleep current on VIN, brown-out tests
  (step the voltage down and check the console or a pin), and current-limit tests (expect `CC`).

## Wi-Fi (`wifi`)

Boards with a test Wi-Fi network show it in `list_boards` as `radio.wifi`:

```json
"radio": {"wifi": {"ssid": "epx-sz01-A", "password": "…", "security": "wpa2", "band": "2.4GHz",
                   "gateway": "192.168.4.1", "internet": false, "services": ["http", "mqtt", "ntp"],
                   "shared_air": true}}
```

Build the SSID and password into the firmware. `gateway` is the DUT's DHCP and DNS server and also runs the
listed `services`: an HTTP server on port 80, an MQTT broker on 1883 and NTP. The network does not reach the
internet unless `internet` is true, so point the firmware at `gateway`, not at cloud hosts.

The network comes up as the job starts (before the DUT is powered, so it can join while booting) and goes down
when the job ends. A `wifi` step watches what the DUT does on the network for up to `duration_ms`, and ends
early once every expectation has passed:

```json
{"type": "wifi", "duration_ms": 10000,
 "http_routes": [{"method": "GET", "path": "/api/time", "body": "2026-12-01T00:00:00Z"}],
 "mqtt_send": [{"topic": "dev/cmd", "payload": "led on", "at_ms": 3000}],
 "expect": [{"event": "join", "within_ms": 5000, "rssi_dbm": {"min": -70}},
            {"event": "http", "method": "GET", "path": "/api/*"},
            {"event": "mqtt_publish", "topic": "dev/+/temp", "count": {"min": 3}},
            {"event": "mqtt_deliver", "topic": "dev/cmd"}]}
```

- Events: `join`, `auth_fail` (wrong password), `leave`, `dhcp`, `dns` (`name`), `ntp`, `http` (a request from
  the DUT: `method`, `path` with `*` wildcards), `mqtt_subscribe` (`topic` = the DUT's filter), `mqtt_publish`
  (from the DUT; `topic` may use `+`/`#`), `mqtt_deliver` (an `mqtt_send` reached the subscribed DUT), `udp`.
  `contains` matches the request body or MQTT payload.
- `count` defaults to "at least once"; `{"max": 0}` means "never" (for example
  `{"event": "join", "count": {"max": 0}}` with a deliberately wrong password). An "at most" expectation
  watches the whole window.
- The window starts when the network is up and the DUT has last (re)started (`since: "boot"`, the default), so a
  join during boot counts, and neither the flashing time nor what the previous firmware did does. `since: "ap_up"`
  counts from when the network last came up, across resets; `since: "step"` looks only at this step.
- Reconnect tests: `{"type": "wifi", "ap": "off", "duration_ms": 2000}` takes the network down; a later
  `{"type": "wifi", "since": "step", "expect": [{"event": "join", "within_ms": 10000}]}` brings it back and
  checks that the firmware rejoined.
- `http_routes` stay in place for the rest of the job; unrouted requests get 404.
- Results carry `join_ms`, `rssi_dbm`, `ip` and a count per event type; every event is in the step's
  `wifi_N.json` artifact (`get_artifact`).
- `shared_air: true` means other slots' radios are in range: recognise your device by its own name or topics,
  not by "any device".
- Pair it with a `supply` or `current` step to measure current while the radio is busy.

## BLE (`ble`)

Boards with a BLE tester show it in `list_boards` as `radio.ble`, a central (scanner and GATT client) near the
board: `{"role": "central", "phy": ["1M", "2M"], "scan": true, "gatt": true, "shared_air": true, "adv_interval": true}`.
If `adv_interval` is false, the tester listens only part of the time: leave out `adv_interval_ms` (the step would end in
`error`) and use a `scan_ms` of at least 30 advertising intervals. Read `notes` if present.

A `ble` step scans for `scan_ms`, picks the DUT's adverts by `target`, checks them, then optionally connects and
runs GATT operations in order:

```json
{"type": "ble", "target": {"name": "epx-sensor-7f3a"}, "scan_ms": 3000,
 "rssi_dbm": {"min": -75}, "adv_interval_ms": {"value": 100, "tol": 15}, "advertises": ["180f"],
 "ops": [{"op": "services", "expect_services": ["180f", "2a19"]},
         {"op": "read", "char": "2a19", "expect": {"number": {"min": 1, "max": 100}, "format": "u8"}},
         {"op": "write", "char": "6e400002-b5a3-f393-e0a9-e50e24dcca9e", "value_text": "led on"},
         {"op": "notify", "char": "2a19", "duration_ms": 2000, "count": {"min": 5}}]}
```

- `shared_air: true` means other slots' devices are in range. Give the firmware a unique advertised name (for
  example with part of the chip ID) and match on `target.name`; a loose target such as a common service UUID may
  match several devices (the result says so and uses the one heard most).
- `target` takes `name`, `name_prefix`, `address` and/or `service_uuid`. UUIDs can be 16-bit (`180f`) or 128-bit.
- Advert checks: `rssi_dbm` and `adv_interval_ms` (medians; BLE adds a 0-10 ms random delay to every advert),
  `advertises` (service UUIDs), `manufacturer_data_hex` (must appear in the manufacturer data).
- `"present": false` passes only if the DUT is NOT advertising (sleep modes, advertising timeouts).
- Values: `{"hex": "5a"}` (exact bytes), `{"text": "ok"}` (UTF-8 substring) or `{"number": {...}, "format":
  "u16le"}` (u8, i8, u16le, i16le, u32le, i32le, u16be, i16be, u32be, i32be, f32le).
- `notify` subscribes for `duration_ms`; `count` checks how many arrived and `expect` passes if any one matches.
- A write the device refuses, or a characteristic that doesn't exist, fails that operation with the reason.
- Results carry the address, name, adverts heard, median RSSI and interval, and each read value; the
  `ble_N.json` artifact has every advert and operation.

## Pictures, video and sound (`media`)

Boards with a camera show it in `list_boards` as `camera`, with what it can record. Ask for it at the top level of the plan:

```json
"media": ["image", "video"]
```

- `video` and `audio` run from power-on to the end of the test, at most 300 s. With both, the sound is in the video file.
- `image` is one picture at the end, while the board is still on.
- The files come with the result: `media_video.mp4`, `media_audio.m4a`, `media_image.jpg`. Get them with `get_artifact_url`.
- They are for people to look at. No check reads them, and a camera fault never changes the verdict: `result.media.problem` says what went wrong.

## Triggers (`capture.trigger`, `scope.trigger`)

Without a trigger a record starts as soon as the step runs. With one, the station waits for an event and places
it in the record:

```json
"trigger": {"signal": "CLK", "edge": "rising", "position_pct": 20, "timeout_ms": 1000}
"trigger": {"signal": "BTN", "pulse": {"polarity": "negative", "min_us": 50}, "timeout_ms": 2000}
"trigger": {"signal": "VOUT", "edge": "falling", "level_v": 1.65, "hysteresis_v": 0.05, "position_pct": 50}
```

- `signal`: any plan signal on the logic analyzer or on a scope input. Mixed-signal works where the station
  supports it: a `capture` can trigger on an analog pin and vice versa. The trigger pin need not be recorded.
- `edge`: `rising`, `falling` or `either`; or `pulse`: a `positive`/`negative` pulse longer than `min_us`,
  shorter than `max_us`, or between both. `level_v` / `hysteresis_v` apply to analog sources.
- `position_pct`: where the trigger sits in the record, as the share of the record **before** it:
  0 = everything after the trigger, 50 = centred, 100 = everything before it.
- `mode`: `normal` (default) waits; if nothing happens within `timeout_ms` the step **fails** ("no trigger"),
  which is itself a useful check ("this pin must pulse within 2 s"). `auto` records anyway after the timeout
  and reports `triggered: false`.
- Results give `trigger_us` (time of the trigger from the record start) and `triggered`; `get_waveform` shows
  `trigger_us` too. Check times are still measured from the record start.
- Only stations whose logic analyzer / scope list `trigger` in `list_boards` setup can run triggered steps.

## Rules that avoid false failures

1. **Let the firmware boot before measuring.** After `flash`/`reset`/`power`, add a `console` step that
   waits for a ready message, or a `wait` covering the boot time. A capture started at reset records the boot.
2. **Only drive inputs.** Before driving, the station pulls the pin weakly and checks it follows. If the
   firmware drives that pin, the step fails ("does not follow a weak pull") instead of fighting it.
3. **Make captures long enough** to contain several periods or the whole transaction. A periodic event
   every 100 ms needs a capture over 200 ms.
4. **Inside `capture.during`, time with `at_ms`** (offset from capture start), not `wait` steps. Leave
   ~20 ms before the first action.
   - `at_ms` is approximate: the action can land up to ~30 ms later in the record. Make `duration_ms` at least
     `at_ms` + `pulse_ms` + 50. Timing **between recorded signals** is exact, so check `latency` from the input's
     own edge, never from `at_ms`.
   - For a short record or an exact position, add a `trigger` on the driven signal.
   - `pulse_ms` is accurate to a few ms (usually 1-2 ms long). For exact widths use a `pattern`.
   - The safety check of rule 2 can put a brief (~0.2 ms) extra pulse on the pin. In a capture it runs before the
     recording starts, so checks and triggers don't see it, but the firmware does (it may count one extra press).
     Exception: if `during` also has a `reset` or `power` action, the check runs just before each `drive`, inside
     the recording. A `drive` step outside a capture always has it just before the drive.
5. **Keep tolerances realistic:** jumper wires and ~10 ns LA resolution (100 MS/s). Fast timing (< 1 µs)
   needs a sample rate set explicitly (`samplerate_hz`).
   The station may use the next rate its instrument supports; the result's `samplerate_hz` is the real one.
   A recording holds about 16 million samples: 1.5 s at the default 10 MHz. Longer ones are recorded at a lower rate, but not
   if they have a bus check (`uart`, `spi`, `i2c`, `can`, `i2s`, `lcd`) or a `samplerate_hz`: then the step ends in an error.
6. Protocol limits on this station: UART ≤ 3 Mbaud, SPI ≤ 10 MHz, I²C ≤ 1 MHz.
7. **"Power off" may not be exactly 0 V.** Weak pull-ups on the connected pins can leave the board's supply at a
   few hundred mV (0.65 V measured on an ESP32-S3): too low to run, but don't expect 0 V, and don't rely on
   `power: cycle` to clear RAM. Have the firmware report its reset reason instead.

## Not in 0.1 yet

RTT console, SPI target emulation (needs 4 stimulus buses), arbitrary-waveform generation and spectral checks
(THD, noise floor), power-cycle brown-out profiles (T13 beyond `power: cycle`).
