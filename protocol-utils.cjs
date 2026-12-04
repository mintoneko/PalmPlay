"use strict";
const { join } = require("node:path");
const { createReadStream } = require("node:fs");
const { stat } = require("node:fs/promises");
const { Readable } = require("node:stream");
const assets = new Map([
  ["/index.html", "text/html; charset=utf-8"],
  ["/style.css", "text/css; charset=utf-8"],
  ["/app.js", "text/javascript; charset=utf-8"],
  ["/features.js", "text/javascript; charset=utf-8"],
  ["/gestures.js", "text/javascript; charset=utf-8"],
  ["/demo.mp4", "video/mp4"],
  ["/vendor/vision_bundle.mjs", "text/javascript"],
  ["/vendor/hand_landmarker.task", "application/octet-stream"],
  ...["vision_wasm_internal", "vision_wasm_nosimd_internal"].flatMap((n) => [
    ["/vendor/wasm/" + n + ".js", "text/javascript"],
    ["/vendor/wasm/" + n + ".wasm", "application/wasm"],
  ]),
]);
function isLocal(raw) {
  try {
    const url = new URL(raw);
    return (
      url.protocol === "palmplay:" &&
      url.host === "app" &&
      !url.username &&
      !url.password
    );
  } catch {
    return false;
  }
}
function lookup(raw, root) {
  if (!isLocal(raw)) return null;
  const { pathname } = new URL(raw);
  const type = assets.get(pathname);
  return type
    ? { file: join(root, ...pathname.slice(1).split("/")), type }
    : null;
}
function parseRange(value, size) {
  if (value === null) return null;
  const match = /^bytes=(\d*)-(\d*)$/.exec(value);
  if (!match || (!match[1] && !match[2]) || size <= 0) return false;
  const [, a, b] = match;
  const start = a ? Number(a) : Math.max(0, size - Number(b));
  const end = a && b ? Math.min(size - 1, Number(b)) : size - 1;
  return Number.isSafeInteger(start) &&
    Number.isSafeInteger(end) &&
    start <= end &&
    start < size
    ? { start, end }
    : false;
}
function makeLocalResponse(root) {
  return async function localResponse(request) {
    const found = lookup(request.url, root);
    if (!found) return new Response(null, { status: 404 });
    if (!["GET", "HEAD"].includes(request.method))
      return new Response(null, { status: 405 });
    try {
      const size = (await stat(found.file)).size;
      const range = parseRange(request.headers.get("Range"), size);
      if (range === false)
        return new Response(null, {
          status: 416,
          headers: { "Content-Range": "bytes */" + size },
        });
      const headers = {
        "Content-Type": found.type,
        "Content-Length": String(range ? range.end - range.start + 1 : size),
        "Accept-Ranges": "bytes",
        "X-Content-Type-Options": "nosniff",
        "Content-Security-Policy":
          "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; style-src 'self'; img-src 'self' data: blob:; media-src 'self' blob:; connect-src 'self'; worker-src 'self' blob:; base-uri 'none'; object-src 'none'; frame-ancestors 'none'",
      };
      if (range)
        headers["Content-Range"] =
          "bytes " + range.start + "-" + range.end + "/" + size;
      const body =
        request.method === "HEAD"
          ? null
          : Readable.toWeb(createReadStream(found.file, range || undefined));
      return new Response(body, { status: range ? 206 : 200, headers });
    } catch (e) {
      if (e.code !== "ENOENT") console.error(e);
      return new Response(null, { status: 404 });
    }
  };
}
function allowCameraRequest(permission, d) {
  if (!isLocal(d?.requestingUrl) || d.isMainFrame !== true) return false;
  return (
    permission === "fullscreen" ||
    (permission === "media" &&
      Array.isArray(d.mediaTypes) &&
      d.mediaTypes.length === 1 &&
      d.mediaTypes[0] === "video")
  );
}
function allowCameraCheck(permission, origin, d) {
  if (!isLocal(d?.requestingUrl || origin) || d?.isMainFrame === false)
    return false;
  return (
    permission === "fullscreen" ||
    (permission === "media" &&
      ["video", "unknown", undefined].includes(d?.mediaType))
  );
}
module.exports = {
  isLocal,
  lookup,
  parseRange,
  makeLocalResponse,
  allowCameraRequest,
  allowCameraCheck,
};
