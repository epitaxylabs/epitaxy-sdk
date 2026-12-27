"""Update docs/testplan.md and schema/ from the service (get_plan_guide).  Needs EPITAXY_API_KEY; --check only compares."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "python" / "src"))
from epitaxy import Epitaxy  # noqa: E402

HOW_TO_CHECK = ("Full example: `examples/try-it/plan.json`. Check a plan without running it\n"
                "with `ep.validate(plan)` (Python / TypeScript) or the `validate_plan` MCP tool.")

with Epitaxy() as ep:
    got = ep.plan_guide(include_schema=True)
guide, n = re.subn(r"Full example: `examples/\S+?`\. Check a plan with\n`epitaxy-station validate [^`]*`\.", HOW_TO_CHECK, got["guide"])
if n != 1:
    sys.exit("the guide's introduction changed: update HOW_TO_CHECK's pattern")
new = {ROOT / "docs" / "testplan.md": guide,
       ROOT / "schema" / "fp-testplan-0.1.json": json.dumps(got["schema"], indent=2) + "\n"}
stale = [p for p, text in new.items()
         if (json.loads(p.read_text("utf-8")) != json.loads(text) if p.suffix == ".json" else p.read_text("utf-8") != text)]
for p in stale:
    print("out of date:" if "--check" in sys.argv else "updated:", p.relative_to(ROOT))
    if "--check" not in sys.argv:
        p.write_bytes(new[p].encode("utf-8"))
if not stale:
    print("up to date")
sys.exit(1 if stale and "--check" in sys.argv else 0)
