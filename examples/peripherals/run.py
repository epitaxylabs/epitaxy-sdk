"""Test every peripheral of an ESP32-S3 on a real board through the Epitaxy SDK.

    pip install platformio "git+https://github.com/epitaxylabs/epitaxy-sdk#subdirectory=python"
    export EPITAXY_API_KEY=fpu_...
    python run.py                 # all 13, one test run each
    python run.py pwm spi twai    # some of them
    python run.py --check         # build and validate only; no test run is used
    python run.py --list

Results go to results/<name>/: the console log, and for the displays a picture of what they would show.
Exit code: 0 = every test passed, 1 = a test failed, 2 = the tests could not run.
"""
import argparse
import json
import os
import subprocess
import sys
from pathlib import Path

from epitaxy import Epitaxy, EpitaxyError

HERE = Path(__file__).resolve().parent
NAMES = ["adc", "pwm", "interrupt", "uart", "spi", "i2c", "i2s", "lcd_spi", "lcd_parallel", "remote", "twai", "wifi", "ble"]


def load(name: str) -> dict:
    return json.loads((HERE / "plans" / f"{name}.json").read_text(encoding="utf-8"))


def build(names: list[str], env: dict) -> None:
    print(f"building {', '.join(names)} ... (the first time takes several minutes)", flush=True)
    args = [x for n in names for x in ("-e", n)]
    if subprocess.run([sys.executable, "-m", "platformio", "run", "-s", *args], cwd=HERE, env={**os.environ, **env}).returncode:
        raise SystemExit(2)


def test_network(boards: dict, slots: list[str]) -> dict:
    """Name and password of the test Wi-Fi network next to the board, for the build."""
    for st in boards["stations"]:
        for board in st["boards"]:
            wifi = (board.get("radio") or {}).get("wifi")
            if wifi and f"{st['station']}/{board['slot']}" in slots:
                return {"TEST_WIFI_SSID": wifi["ssid"], "TEST_WIFI_PASS": wifi["password"]}
    raise SystemExit("no board with a test Wi-Fi network is free to use")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*", metavar="name", help="which ones (default: all)")
    ap.add_argument("--check", action="store_true", help="build and validate only")
    ap.add_argument("--list", action="store_true", help="show what there is")
    a = ap.parse_args()
    sys.stdout.reconfigure(errors="replace")
    names = a.names or NAMES
    if set(names) - set(NAMES):
        ap.error(f"unknown: {', '.join(sorted(set(names) - set(NAMES)))}; there are {', '.join(NAMES)}")
    if a.list:
        for n in names:
            print(f"{n:13} {load(n)['name']}")
        return 0
    with Epitaxy() as ep:
        slots = []
        for n in names:
            v = ep.validate(load(n))
            if not v.get("runnable"):
                print(f"{n}: cannot run: {v.get('problems') or v}")
                return 2
            slots = v["slots"]
        build(names, test_network(ep.boards(), slots) if "wifi" in names else {"TEST_WIFI_SSID": "", "TEST_WIFI_PASS": ""})
        if a.check:
            print(f"{len(names)} plans can run")
            return 0
        jobs = [ep.submit(load(n), files={"build/merged.bin": HERE / ".pio" / "build" / n / "merged.bin"}) for n in names]
        for n, job in zip(names, jobs):  # one board: they queue
            job.wait(1200)
            print(f"\n{job.summary or job.raw.get('message')}", flush=True)
            out = HERE / "results" / n
            out.mkdir(parents=True, exist_ok=True)
            for f in job.artifacts:
                if f.startswith(("console_", "display_")):
                    job.download(f, out)
        verdicts = {n: job.verdict or job.state for n, job in zip(names, jobs)}
    print("\n" + "\n".join(f"{n:13} {v}" for n, v in verdicts.items()))
    return 0 if set(verdicts.values()) == {"pass"} else 1 if "fail" in verdicts.values() else 2


if __name__ == "__main__":
    try:
        sys.exit(main())
    except EpitaxyError as e:
        print(f"error: {e}", file=sys.stderr)
        sys.exit(2)
