import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import { Epitaxy, EpitaxyError } from "../dist/index.js";

const DONE = { job_id: "j", state: "done", verdict: "pass" };

/** A client whose server answers with the given replies, in order (the last one repeats). */
function api(...replies) {
  const seen = [];
  const fetch = async (_url, init) => {
    seen.push(JSON.parse(init.body).params);
    const r = replies[Math.min(seen.length, replies.length) - 1];
    if (r instanceof Error) throw r;
    if (typeof r === "number") return new Response("no", { status: r });
    return Response.json({ jsonrpc: "2.0", id: 1, result: { structuredContent: r } });
  };
  return [new Epitaxy({ apiKey: "k", baseUrl: "http://test", fetch }), seen];
}

test("waiting survives network errors", async () => {
  const [ep, seen] = api({ job_id: "j", state: "queued", accepted: true }, new Error("reset"), 503, DONE);
  assert.ok((await (await ep.submit({})).wait(60)).passed);
  assert.deepEqual(seen.map((s) => s.name), ["submit_test", "wait_for_result", "wait_for_result", "wait_for_result"]);
});

test("submitting is never repeated", async () => {
  const [ep, seen] = api(new Error("down"));
  await assert.rejects(ep.submit({}), (e) => e instanceof EpitaxyError && /cannot reach http:\/\/test: down/.test(e.message));
  assert.equal(seen.length, 1);
});

test("waveform arguments", async () => {
  const [ep, seen] = api(DONE, { signals: {} });
  await (await ep.job("j")).waveform({ step: 3, signals: ["LED"] });
  assert.deepEqual(seen[1], { name: "get_waveform", arguments: { job_id: "j", step: 3, signals: ["LED"] } });
});

test("the client says who it is", async () => {
  let agent;
  const fetch = async (_url, init) => {
    agent = new Headers(init.headers).get("user-agent");
    return Response.json({ jsonrpc: "2.0", id: 1, result: { structuredContent: {} } });
  };
  await new Epitaxy({ apiKey: "k", baseUrl: "http://test", fetch }).boards();
  const { version } = JSON.parse(readFileSync(new URL("../package.json", import.meta.url), "utf8"));
  assert.equal(agent, `epitaxy-js/${version}`);
});

test("recordings", async () => {
  const [ep] = api({ ...DONE, media: { files: ["media_video.mp4"], problem: "x" } });
  const job = await ep.job("j");
  assert.deepEqual([job.media, job.mediaProblem], [["media_video.mp4"], "x"]);
  const [plain] = api(DONE);
  assert.deepEqual((await plain.job("j")).media, []);
});
