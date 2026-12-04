const { test } = require("node:test");
const assert = require("node:assert/strict");
const F = require("../ui/features.js");
test("settings normalize malformed and out-of-range values", () => {
  assert.deepEqual(F.normalize(null), {
    volume: 0.8,
    rate: 1,
    restore: true,
    hold: 510,
    mirror: true,
    autoStop: true,
    theater: false,
    autoAdvance: true,
    muteOnStart: false,
  });
  assert.equal(F.normalize({ volume: 2, rate: 99 }).volume, 1);
  assert.equal(F.normalize({ volume: NaN, rate: 99 }).rate, 1);
  assert.equal(F.normalize({ rate: 1.75 }).rate, 1.75);
});
test("broken or unavailable storage can never block playback", () => {
  const storage = {
    getItem: () => "{invalid",
    setItem: () => {
      throw new Error("storage full");
    },
  };
  assert.deepEqual(F.readJSON(storage, "p", []), []);
  assert.equal(F.putJSON(storage, "p", {}), false);
});
test("playlist goes forward once, repeats current or wraps only when chosen", () => {
  assert.equal(F.nextIndex(0, 2, 1), 1);
  assert.equal(F.nextIndex(1, 2, 1), -1);
  assert.equal(F.nextIndex(1, 2, 1, "all"), 0);
  assert.equal(F.nextIndex(1, 2, 1, "one"), 1);
  assert.equal(F.nextIndex(0, 2, -1, "all"), 1);
  assert.equal(F.nextIndex(0, 0, 1, "all"), -1);
});
test("SRT and VTT cues parse, clip at end time and preserve literal hostile-looking text", () => {
  const v = F.parseSubtitles(
    "WEBVTT\n\n00:01.250 --> 00:02.000 align:center\n<b>第一行</b>\n\n2\n00:00:02,000 --> 00:00:03,000\n<img src=x>",
  );
  assert.equal(v.length, 2);
  assert.equal(F.cueText(v, 1.5), "第一行");
  assert.equal(F.cueText(v, 2), "<img src=x>");
  assert.equal(F.cueText(v, 3), "");
});
test("resume avoids near-start and near-end entries; history is bounded", () => {
  assert.equal(F.resumeTime({ time: 10 }, 30), 10);
  assert.equal(F.resumeTime({ time: 29 }, 30), 0);
  assert.equal(F.resumeTime({ time: 2 }, 30), 0);
  assert.deepEqual(
    Object.keys(
      F.pruning({ a: { updated: 1 }, b: { updated: 3 }, c: { updated: 2 } }, 2),
    ),
    ["b", "c"],
  );
  assert.notEqual(
    F.mediaKey({ name: "x", size: 10, lastModified: 5 }),
    F.mediaKey({ name: "x", size: 11, lastModified: 5 }),
  );
});
test("A–B loop validates a minimum interval and wraps to A", () => {
  const first = F.loopTransition({ a: null, b: null }, 5);
  assert.deepEqual(first, { a: 5, b: null });
  assert.equal(F.loopTransition(first, 5.05), null);
  const loop = F.loopTransition(first, 10);
  assert.equal(F.loopTarget(loop, 9.99), null);
  assert.equal(F.loopTarget(loop, 10), 5);
  assert.deepEqual(F.loopTransition(loop, 12), { a: 12, b: null });
});
test("playback shortcuts preserve text inputs, dialogs, and native button activation", () => {
  assert.equal(F.shortcut({ key: " ", button: true }), null);
  assert.equal(F.shortcut({ key: " ", field: true }), null);
  assert.equal(F.shortcut({ key: "f", dialog: true }), null);
  assert.equal(F.shortcut({ key: "O", ctrlKey: true }), "open");
  assert.equal(F.shortcut({ key: "ArrowLeft", shiftKey: true }), "previous");
  assert.equal(F.shortcut({ key: "F", repeat: true }), null);
});
test("display fit cycles deterministically; unsupported codecs get a different explanation than file read failures", () => {
  assert.equal(F.layoutNext("contain"), "cover");
  assert.equal(F.layoutNext("cover"), "scale-down");
  assert.equal(F.layoutNext("scale-down"), "contain");
  assert.notEqual(F.mediaError(4), F.mediaError(2));
});
test("queue editing preserves active entry when another row moves or disappears", () => {
  assert.deepEqual(F.queueEdit(["a", "b", "c"], 1, 0, 1), {
    items: ["b", "a", "c"],
    active: 0,
  });
  assert.deepEqual(F.queueEdit(["a", "b", "c"], 1, 1, 0), {
    items: ["a", "c"],
    active: -1,
  });
  assert.deepEqual(F.queueEdit(["a", "b", "c"], 2, 0, 0), {
    items: ["b", "c"],
    active: 1,
  });
});
test("jump accepts second and colon formats without accepting malformed times", () => {
  assert.equal(F.jumpSeconds("65.5"), 65.5);
  assert.equal(F.jumpSeconds("1:23"), 83);
  assert.equal(F.jumpSeconds("1:02:03"), 3723);
  assert.equal(F.jumpSeconds("1:61"), null);
  assert.equal(F.jumpSeconds("1.5:10"), null);
  assert.equal(F.jumpSeconds(""), null);
});

test("theater mode is disabled by default and requires a real boolean", () => {
  assert.equal(F.normalize({ theater: "false" }).theater, false);
  assert.equal(F.normalize({ theater: true }).theater, true);
});
test("subtitle decoding works with UTF-8, UTF-16 and older Chinese bytes", () => {
  assert.equal(F.decodeSubtitle(Buffer.from("中文")), "中文");
  assert.equal(
    F.decodeSubtitle(
      Buffer.concat([Buffer.from([255, 254]), Buffer.from("中文", "utf16le")]),
    ),
    "中文",
  );
  assert.equal(F.decodeSubtitle(Buffer.from([0xd6, 0xd0, 0xce, 0xc4])), "中文");
});
test("sleep timer recognizes only supported intervals", () => {
  assert.equal(F.timerDelay("15"), 900000);
  assert.equal(F.timerDelay(90), 5400000);
  assert.equal(F.timerDelay(0), 0);
  assert.equal(F.timerDelay(-16), 0);
});

test("startup mute and playlist auto advance are independently configurable", () => {
  const changed = F.normalize({ autoAdvance: false, muteOnStart: true });
  assert.equal(changed.autoAdvance, false);
  assert.equal(changed.muteOnStart, true);
});
test("bookmarks are sorted, deduplicated, and bounded", () => {
  assert.deepEqual(F.addBookmark([3, 8], 4), [3, 4, 8]);
  assert.deepEqual(F.addBookmark([3, 8], 3.2), [3, 8]);
  assert.equal(
    F.addBookmark(
      Array.from({ length: 25 }, (_, i) => i),
      30,
    ).length,
    25,
  );
});
test("playlist stores only unique file handles and obeys the memory guard", () => {
  const a = { name: "a", size: 1, lastModified: 1 },
    b = { name: "b", size: 1, lastModified: 1 },
    c = { name: "c", size: 1, lastModified: 1 };
  assert.deepEqual(F.uniqueFiles([{ file: a }], [a, b, b, c], 2), [b]);
  assert.deepEqual(F.uniqueFiles([{ file: a }], [b], 1), []);
});
