# Smart lamp: firmware tested on a real ESP32-S3

A small but complete project: a dimmable lamp with a button, a serial remote and over-temperature protection, plus the tests
that check it on a real board. You don't need any hardware. The station presses the button, plays the remote and pretends to be the
temperature sensor.

| Test | What the station does | What must happen |
|---|---|---|
| [`1_lamp`](plans/1_lamp.json) | Pulls the button pin low twice | 1 kHz PWM at 25 %, then 50 %, then 75 % |
| [`2_remote`](plans/2_remote.json) | Answers the lamp's `READY` with `SET 40` on the UART | Lamp replies `OK 40` and goes to 40 % |
| [`3_overheat`](plans/3_overheat.json) | Plays an I²C temperature sensor that reads 80 °C | Lamp dims itself to 5 % |

## Run it

```bash
pip install platformio "git+https://github.com/epitaxylabs/epitaxy-sdk#subdirectory=python"
export EPITAXY_API_KEY=fpu_...      # https://epitaxy.dev/account/   (PowerShell: $env:EPITAXY_API_KEY = "fpu_...")

python run_demo.py --check          # build, and ask which boards can run the tests; uses no test runs
python run_demo.py                  # 3 test runs
python run_demo.py --bug            # 1 test run, meant to fail
```

The first build downloads the ESP32 tools, which takes a few minutes.

## See it catch a bug

`--bug` builds the same firmware with one realistic mistake: the temperature is scaled wrongly, so 80 °C reads as 40 °C. It compiles,
boots and dims normally, and on a desk at room temperature nobody would notice. The test does:

```
  [fail   ]  3 sensor at 80 C
      pass    frequency LAMP     1000.01 expect [990, 1010] Hz
      fail    duty LAMP          25.0002 expect [3.5, 6.5] %
```

## Make it yours

- [`src/main.cpp`](src/main.cpp) is the firmware, [`merge.py`](merge.py) makes the single image that the plans flash.
- The plans name MCU pins (`"LAMP": "GPIO4"`). `list_boards` shows which pins are wired on each board.
- `run_demo.py` exits with 0 only if every test passed, so it can run in CI as it is.
