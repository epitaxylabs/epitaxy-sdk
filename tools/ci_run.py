"""Run test plans on real boards; the GitHub Action in action.yml calls this.  Usage: ci_run.py <plan or glob>...

Exit code: 0 = every test passed, 1 = a test failed, 2 = a test could not run (which says nothing about the firmware).
"""
import glob
import json
import os
import sys
from pathlib import Path

from epitaxy import Epitaxy, EpitaxyError


def main(patterns: list) -> int:
    plans = sorted({p for x in patterns for p in glob.glob(x, recursive=True)})
    if not plans:
        print(f"no plan matches {' '.join(patterns)}")
        return 2
    jobs, code, report = [], 0, []
    with Epitaxy() as ep:
        for name in plans:
            try:
                plan = json.loads(Path(name).read_text(encoding="utf-8"))
                files = {i["file"]: i["file"] for i in plan["images"].values()}
                jobs.append((name, ep.submit(plan, files=files)))
            except (EpitaxyError, OSError, ValueError, KeyError) as e:
                jobs.append((name, e))
        for name, job in jobs:
            try:
                if isinstance(job, Exception):
                    raise job
                verdict, text = job.wait(1800).verdict or "error", job.summary or ""
            except (EpitaxyError, OSError, ValueError, KeyError) as e:
                verdict, text = "error", f"{type(e).__name__}: {e}"
            code = max(code, {"pass": 0, "fail": 1}.get(verdict, 2))
            print(f"::group::{verdict}: {name}\n{text}\n::endgroup::")
            report.append(f"### {verdict}: `{name}`\n\n```\n{text}\n```\n")
    if os.environ.get("GITHUB_STEP_SUMMARY"):
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as f:
            f.write("\n".join(report))
    return code


if __name__ == "__main__":
    sys.stdout.reconfigure(errors="replace")
    sys.exit(main(sys.argv[1:]))
