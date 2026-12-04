const { test } = require("node:test");
const assert = require("node:assert/strict");
const { GestureEngine, classify } = require("../ui/gestures.js");
const hand = (v = {}) => ({ pinch: 0.7, palm: false, x: 0.5, y: 0.5, ...v });
test("holdup toggles once and can rearm after releasing", () => {
  const e = new GestureEngine(),
    p = hand({ palm: true });
  assert.equal(e.step(p, 0).mode, "palm");
  for (let t = 50; t < 550; t += 50) assert.equal(e.step(p, t).mode, "palm");
  assert.equal(e.step(p, 550).mode, "toggle");
  for (let t = 600; t < 1000; t += 50) assert.equal(e.step(p, t).mode, "held");
  for (let t = 1000; t < 1300; t += 50) e.step(hand(), t);
  for (let t = 1300; t < 1850; t += 50) e.step(p, t);
  assert.equal(e.step(p, 1850).mode, "toggle");
});
test("pinch latches horizontal axis then releases; receives positive seek to the right", () => {
  const e = new GestureEngine(),
    p = hand({ pinch: 0.1 });
  assert.equal(e.step(p, 10).mode, "ready");
  assert.equal(e.step(p, 110).mode, "start");
  assert.equal(e.step(p, 150).mode, "pinch");
  const r = e.step({ ...p, x: 0.8 }, 190);
  assert.equal(r.mode, "seek");
  assert.ok(r.delta > 0);
  assert.equal(e.step({ ...p, y: 0.2 }, 240).mode, "seek");
  assert.equal(e.step(hand(), 280).mode, "ready");
});
test("pinch upwards means positive volume; hand loss resets anchor", () => {
  const e = new GestureEngine(),
    p = hand({ pinch: 0.1 });
  e.step(p, 10);
  e.step(p, 110);
  const r = e.step({ ...p, y: 0.2 }, 140);
  assert.equal(r.mode, "volume");
  assert.ok(r.delta > 0);
  assert.equal(e.step(null, 400).mode, "idle");
  assert.equal(e.step(p, 430).mode, "ready");
  assert.equal(e.step(p, 540).mode, "start");
});
test("classifies pinch from 21 points and mirrors X", () => {
  const p = Array.from({ length: 21 }, () => ({ x: 0.3, y: 0.5 }));
  p[0].y = 0.8;
  p[9].y = 0.55;
  p[5].x = 0.2;
  p[17].x = 0.45;
  p[8].x = 0.31;
  const result = classify(p, 4 / 3);
  assert.ok(result.pinch < 0.1);
  assert.ok(Math.abs(result.x - 0.695) < 1e-9);
  assert.equal(result.palm, false);
  assert.equal(classify([]), null);
});
test("quiet mode holds longer; disabling mirror gives matching coordinates", () => {
  const e = new GestureEngine(750),
    p = hand({ palm: true });
  for (let t = 0; t < 750; t += 50) assert.equal(e.step(p, t).mode, "palm");
  assert.equal(e.step(p, 750).mode, "toggle");
  const points = Array.from({ length: 21 }, () => ({ x: 0.3, y: 0.5 }));
  assert.ok(Math.abs(classify(points, 1, false).x - 0.3) < 1e-9);
});
test("slow camera inference can still trigger without accepting stale gaps", () => {
  const p = hand({ palm: true }),
    e = new GestureEngine();
  assert.equal(e.step(p, 0).mode, "palm");
  assert.equal(e.step(p, 360).mode, "palm");
  assert.equal(e.step(p, 720).mode, "toggle");
  e.reset();
  assert.equal(e.step(p, 0).mode, "palm");
  assert.equal(e.step(p, 1100).mode, "palm");
});
