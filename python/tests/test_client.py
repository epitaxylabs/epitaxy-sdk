import json
import re
from pathlib import Path

import httpx
import jsonschema
import pytest

from epitaxy import Epitaxy, EpitaxyError, client

ROOT = Path(__file__).resolve().parents[2]
PLANS = [p for p in ROOT.glob("examples/**/*.json") if ".pio" not in p.parts and "steps" in json.loads(p.read_text("utf-8"))]


@pytest.fixture
def api(monkeypatch):
    """An Epitaxy client whose server answers with the given replies, in order (the last one repeats)."""
    monkeypatch.setattr(client.time, "sleep", lambda s: None)

    def make(*replies):
        seen = []

        def handler(req):
            seen.append(json.loads(req.content)["params"])
            r = replies[min(len(seen), len(replies)) - 1]
            if isinstance(r, Exception):
                raise r
            if isinstance(r, int):
                return httpx.Response(r, text="no")
            return httpx.Response(200, json={"jsonrpc": "2.0", "id": 1, "result": {"structuredContent": r}})

        ep = Epitaxy(api_key="k", base_url="http://test")
        ep._http = httpx.Client(transport=httpx.MockTransport(handler))
        return ep, seen

    return make


DONE = {"job_id": "j", "state": "done", "verdict": "pass"}


def test_wait_survives_network_errors(api):
    ep, seen = api({"job_id": "j", "state": "queued", "accepted": True}, httpx.ReadTimeout("t"), 503, DONE)
    assert ep.submit({}).wait(60).passed
    assert [s["name"] for s in seen] == ["submit_test"] + ["wait_for_result"] * 3


def test_submit_is_never_repeated(api):
    ep, seen = api(httpx.ConnectError("down"))
    with pytest.raises(EpitaxyError, match="cannot reach http://test: down"):
        ep.submit({})
    assert len(seen) == 1


def test_reading_gives_up_in_the_end(api):
    ep, seen = api(502)
    with pytest.raises(EpitaxyError, match="HTTP 502"):
        ep.boards()
    assert len(seen) == 4


def test_errors_are_not_retried(api):
    for reply, text in ((401, "API key"), ({"error": "unknown job 'j'"}, "unknown job"),
                        ({"accepted": False, "errors": ["steps: Field required"]}, "steps")):
        ep, seen = api(reply)
        with pytest.raises(EpitaxyError, match=text):
            ep.submit({}) if isinstance(reply, dict) and "accepted" in reply else ep.job("j")
        assert len(seen) == 1


def test_waveform_and_cancel(api):
    ep, seen = api(DONE, {"signals": {}}, {**DONE, "state": "cancelled"})
    job = ep.job("j")
    job.waveform(3, signals=["LED"])
    assert seen[-1] == {"name": "get_waveform", "arguments": {
        "job_id": "j", "step": 3, "signals": ["LED"], "start_us": 0, "max_edges": 64}}
    assert job.cancel().state == "cancelled"


@pytest.mark.parametrize("path", PLANS, ids=lambda p: p.relative_to(ROOT).as_posix())
def test_example_plans_match_the_schema(path):
    schema = json.loads((ROOT / "schema" / "fp-testplan-0.1.json").read_text("utf-8"))
    jsonschema.validate(json.loads(path.read_text("utf-8")), schema)


def test_the_client_says_who_it_is():
    seen = []

    def handler(req):
        seen.append(req.headers["user-agent"])
        return httpx.Response(200, json={"jsonrpc": "2.0", "id": 1, "result": {"structuredContent": {}}})

    ep = Epitaxy(api_key="k", base_url="http://test")
    ep._http = httpx.Client(transport=httpx.MockTransport(handler))
    ep.boards()
    version = re.search(r'^version = "(.+)"', (ROOT / "python" / "pyproject.toml").read_text("utf-8"), re.M)[1]
    assert seen == [f"epitaxy-python/{version}"]


def test_recordings_are_saved_with_the_result(api, tmp_path, monkeypatch):
    done = {**DONE, "media": {"files": ["media_video.mp4", "media_image.jpg"], "problem": "x"}}
    ep, _ = api(done)
    job = ep.job("j")
    monkeypatch.setattr(job, "download", lambda name, dest: dest / name)
    assert job.save_media(tmp_path / "new") == [tmp_path / "new" / n for n in job.media] and (tmp_path / "new").is_dir()
    assert job.media_problem == "x"


def test_a_job_without_recordings(api, tmp_path):
    job = api(DONE)[0].job("j")
    assert job.media == [] and job.media_problem is None and job.save_media(tmp_path) == []
