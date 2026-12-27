"""Build the smart lamp and test it on a real ESP32-S3 through the Epitaxy SDK.

    pip install platformio "git+https://github.com/epitaxylabs/epitaxy-sdk#subdirectory=python"
    export EPITAXY_API_KEY=fpu_...
    python run_demo.py            # 3 test runs: brightness + button, serial remote, over-temperature
    python run_demo.py --bug      # 1 test run on firmware with a mistake in it: the test should fail
    python run_demo.py --check    # build and validate only; no test run is used

Exit code: 0 = every test passed, 1 = a test failed, 2 = the tests could not run.
"""
import argparse
import subprocess
import sys
from pathlib import Path

from epitaxy import Epitaxy, EpitaxyError

HERE = Path(__file__).resolve().parent


def build(env: str) -> Path:
    print(f"building {env} ...", flush=True)
    if subprocess.run([sys.executable, "-m", "platformio", "run", "-s", "-e", env], cwd=HERE).returncode:
        raise SystemExit(2)
    return HERE / ".pio" / "build" / env / "merged.bin"


def report(job) -> None:
    print(f"\n{job.summary or job.raw.get('message')}")
    if job.passed:
        return
    for name in job.artifacts:  # what the firmware itself said, next to what was measured
        if name.startswith("console_"):
            print(f"--- {name}\n{job.text(name).strip()[-600:]}")
    for problem in job.problems:
        try:
            wave = job.waveform(problem["step"], duration_us=5000)
        except EpitaxyError:
            continue  # this step recorded nothing
        print(f"--- first 5 ms recorded in step {problem['step']}")
        for name, sig in wave["signals"].items():
            print(f"{name}  {sig.get('ascii', '')}")


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--bug", action="store_true", help="test the version with a mistake in it")
    ap.add_argument("--check", action="store_true", help="build and validate only")
    a = ap.parse_args()
    sys.stdout.reconfigure(errors="replace")  # boot noise on the console is not always printable
    plans = sorted((HERE / "plans").glob("3_*.json" if a.bug else "*.json"))
    firmware = build("lamp_bug" if a.bug else "lamp")
    with Epitaxy() as ep:
        for plan in plans:
            v = ep.validate(plan)
            print(f"{plan.name}: " + (f"can run on {', '.join(v['slots'])}" if v.get("runnable") else f"cannot run: {v}"))
            if not v.get("runnable"):
                return 2
        if a.check:
            return 0
        jobs = [ep.submit(plan, files={"build/merged.bin": firmware}) for plan in plans]  # one board: they queue
        for job in jobs:
            report(job.wait(600))
        verdicts = [job.verdict for job in jobs]
        print("\n" + ", ".join(f"{p.stem}: {v or j.state}" for p, j, v in zip(plans, jobs, verdicts)))
        return 0 if all(v == "pass" for v in verdicts) else 1 if "fail" in verdicts else 2


if __name__ == "__main__":
    try:
        sys.exit(main())
    except EpitaxyError as e:
        print(f"error: {e}", file=sys.stderr)
        sys.exit(2)
