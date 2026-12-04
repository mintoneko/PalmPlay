/* Landmark geometry and gesture state, independent of camera and DOM. */
(function (root) {
  "use strict";
  const clamp = (x, min, max) => Math.max(min, Math.min(max, x));
  function classify(p, aspect = 1, mirror = true) {
    if (!p || p.length < 21) return null;
    const d = (a, b) => Math.hypot((p[a].x - p[b].x) * aspect, p[a].y - p[b].y);
    const scale = Math.max((d(0, 9) + d(5, 17)) / 2, 0.001);
    const fingers = [
      [5, 6, 8],
      [9, 10, 12],
      [13, 14, 16],
      [17, 18, 20],
    ];
    const straight = ([a, b, c]) => {
      const ux = (p[b].x - p[a].x) * aspect,
        uy = p[b].y - p[a].y;
      const vx = (p[c].x - p[b].x) * aspect,
        vy = p[c].y - p[b].y;
      return (
        ux * vx + uy * vy > 0.64 * Math.hypot(ux, uy) * Math.hypot(vx, vy) &&
        d(0, c) > d(0, b) + scale * 0.13
      );
    };
    return {
      pinch: d(4, 8) / scale,
      palm: fingers.every(straight) && d(4, 5) > 0.4 * scale,
      x: mirror ? 1 - (p[4].x + p[8].x) / 2 : (p[4].x + p[8].x) / 2,
      y: (p[4].y + p[8].y) / 2,
    };
  }
  class GestureEngine {
    constructor(holdMs = 510) {
      this.setHold(holdMs);
    }
    setHold(ms) {
      this.holdMs = [350, 510, 750].includes(ms) ? ms : 510;
      this.reset();
    }
    reset() {
      this.drag = null;
      this.pinchStart = null;
      this.palmStart = null;
      this.palmLocked = false;
      this.lastToggle = -Infinity;
      this.lastSeen = null;
      this.lastPalm = null;
    }
    step(p, t) {
      if (!p || (this.lastSeen !== null && t - this.lastSeen > 950)) {
        this.pinchStart = null;
        this.palmStart = null;
        if (!p) {
          if (this.lastSeen === null || t - this.lastSeen > 180) {
            this.drag = null;
            this.palmLocked = false;
          }
          return { mode: "idle" };
        }
        this.drag = null;
        this.palmLocked = false;
      }
      this.lastSeen = t;
      if (
        (this.drag || p.pinch < 0.34) &&
        this.lastPalm !== null &&
        t - this.lastPalm > 160
      )
        this.palmLocked = false;
      if (this.drag) {
        if (p.pinch > 0.51) {
          this.drag = null;
          return { mode: "ready" };
        }
        const d = this.drag;
        d.x += 0.45 * (p.x - d.x);
        d.y += 0.45 * (p.y - d.y);
        const dx = d.x - d.x0,
          dy = d.y - d.y0;
        if (!d.axis && Math.max(Math.abs(dx), Math.abs(dy)) > 0.042) {
          if (Math.abs(dx) > 1.12 * Math.abs(dy)) d.axis = "seek";
          else if (Math.abs(dy) > 1.12 * Math.abs(dx)) d.axis = "volume";
        }
        return d.axis
          ? { mode: d.axis, delta: d.axis === "seek" ? dx : -dy }
          : { mode: "pinch" };
      }
      if (p.pinch < 0.34) {
        this.palmStart = null;
        if (this.pinchStart === null) this.pinchStart = t;
        if (t - this.pinchStart >= 90) {
          this.drag = { axis: null, x: p.x, y: p.y, x0: p.x, y0: p.y };
          this.pinchStart = null;
          return { mode: "start" };
        }
        return { mode: "ready" };
      }
      this.pinchStart = null;
      if (p.palm) {
        this.lastPalm = t;
        if (this.palmStart === null) this.palmStart = t;
        if (
          !this.palmLocked &&
          t - this.palmStart >= this.holdMs &&
          t - this.lastToggle >= 900
        ) {
          this.lastToggle = t;
          this.palmLocked = true;
          return { mode: "toggle" };
        }
        return {
          mode: this.palmLocked ? "held" : "palm",
          progress: clamp((t - this.palmStart) / this.holdMs, 0, 1),
        };
      }
      if (this.lastPalm === null || t - this.lastPalm > 160)
        this.palmLocked = false;
      this.palmStart = null;
      return { mode: "ready" };
    }
  }
  const api = { classify, GestureEngine };
  if (typeof module !== "undefined") module.exports = api;
  else root.PalmGestures = api;
})(globalThis);
