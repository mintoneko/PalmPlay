"use strict";
const { test } = require("node:test");
const assert = require("node:assert/strict");
const { parseRange, lookup, isLocal } = require("../protocol-utils.cjs");
test("normal, open-ended and suffix video ranges are supported", () => {
  assert.equal(parseRange(null, 100), null);
  assert.deepEqual(parseRange("bytes=20-30", 100), { start: 20, end: 30 });
  assert.deepEqual(parseRange("bytes=98-", 100), { start: 98, end: 99 });
  assert.deepEqual(parseRange("bytes=-30", 100), { start: 70, end: 99 });
  assert.deepEqual(parseRange("bytes=90-500", 100), { start: 90, end: 99 });
});
test("invalid and unsatisfiable ranges are rejected", () => {
  for (const range of [
    "bytes=",
    "bytes=200-300",
    "bytes=50-40",
    "bytes=0-10,20-30",
    "bytes=-0",
    "things=20-30",
  ])
    assert.equal(parseRange(range, 100), false, range);
});
test("custom protocol has a small explicit local allowlist", () => {
  assert.ok(isLocal("palmplay://app"));
  assert.equal(
    lookup("palmplay://app/index.html", "/test").type,
    "text/html; charset=utf-8",
  );
  for (const url of [
    "https://app/index.html",
    "palmplay://bad/index.html",
    "palmplay://user@app/index.html",
    "palmplay://app/../package.json",
    "palmplay://app/%2e%2e%2fpackage.json",
    "palmplay://app/vendor/secret",
  ])
    assert.equal(lookup(url, "/test"), null, url);
});
test("local media handler streams bytes, validates MIME, and rejects unknown assets", async () => {
  const { makeLocalResponse } = require("../protocol-utils.cjs");
  const handler = makeLocalResponse(
    require("node:path").resolve(__dirname, "../ui"),
  );
  const res = await handler(
    new Request("palmplay://app/demo.mp4", {
      headers: { Range: "bytes=101-200" },
    }),
  );
  assert.equal(res.status, 206);
  assert.equal((await res.arrayBuffer()).byteLength, 100);
  assert.match(res.headers.get("content-range"), /^bytes 101-200\//);
  const denied = await handler(new Request("palmplay://app/../package.json"));
  assert.equal(denied.status, 404);
  const wasm = await handler(
    new Request("palmplay://app/vendor/wasm/vision_wasm_internal.wasm", {
      method: "HEAD",
    }),
  );
  assert.equal(wasm.headers.get("content-type"), "application/wasm");
  assert.ok(
    wasm.headers.get("content-security-policy").includes("connect-src"),
  );
});
test("camera permission allows only the app camera, never mic, other hosts, or frames", () => {
  const {
    allowCameraRequest: r,
    allowCameraCheck: c,
  } = require("../protocol-utils.cjs");
  const requestingUrl = "palmplay://app/index.html";
  const good = { requestingUrl, isMainFrame: true, mediaTypes: ["video"] };
  assert.ok(r("media", good));
  assert.equal(r("media", { ...good, mediaTypes: ["video", "audio"] }), false);
  assert.equal(r("media", { ...good, isMainFrame: false }), false);
  assert.equal(r("display-capture", good), false);
  assert.equal(
    r("media", { ...good, requestingUrl: "https://example.test" }),
    false,
  );
  assert.equal(c("media", requestingUrl, { mediaType: "audio" }), false);
  assert.ok(c("media", requestingUrl, { mediaType: "video" }));
});
test("user-initiated fullscreen is allowed locally; automatic fullscreen stays off", () => {
  const {
    allowCameraRequest: r,
    allowCameraCheck: c,
  } = require("../protocol-utils.cjs");
  const requestingUrl = "palmplay://app/index.html";
  assert.ok(r("fullscreen", { requestingUrl, isMainFrame: true }));
  assert.ok(c("fullscreen", requestingUrl, {}));
  assert.equal(
    r("automatic-fullscreen", { requestingUrl, isMainFrame: true }),
    false,
  );
});
