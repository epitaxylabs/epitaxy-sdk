# Test every peripheral of an ESP32-S3

Thirteen small programs, each with a test plan that checks it on a real ESP32-S3-DevKitC-1. Every page in the
[documentation](https://epitaxy.dev/docs/peripherals/) explains one of them, with results.

| Name | What the test proves |
|---|---|
| `adc` | Readings follow the input: 0, 30, 70 and 100 % |
| `pwm` | Servo pulse, fan PWM, and a motor bridge with 1 µs of dead time |
| `interrupt` | Interrupt latency, and 250 of 250 pulses counted |
| `uart` | A dialogue with an emulated modem; telemetry at 921600 baud with parity |
| `spi` | Modes 0 and 3, sent and received (MOSI joined to MISO) |
| `i2c` | Write to and read from an emulated memory chip |
| `i2s` | Sample rate, tones and levels of stereo audio, played and recorded |
| `lcd_spi`, `lcd_parallel` | Display commands, and the picture itself, reconstructed from the bus |
| `remote` | Infrared codes sent with a 38 kHz carrier, and received (RMT) |
| `twai` | CAN frames with bit stuffing and CRC (TX joined to RX) |
| `wifi` | Join, DHCP, NTP, HTTP, MQTT |
| `ble` | Adverts, read, write, notify, and advertising again after a disconnect |

```bash
pip install platformio "git+https://github.com/epitaxylabs/epitaxy-sdk#subdirectory=python"
export EPITAXY_API_KEY=fpu_...
python run.py --check         # build and validate; uses no test run
python run.py pwm             # one test run
python run.py                 # all of them: 13 test runs
```

The first build takes several minutes. Console logs and display pictures go to `results/`.

USB is not here: the chip's own USB port isn't connected to the test station yet.
