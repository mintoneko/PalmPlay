(function (root) {
  "use strict";
  const defaults = {
    volume: 0.8,
    rate: 1,
    restore: true,
    hold: 510,
    mirror: true,
    autoStop: true,
  };
  const rates = [0.5, 0.75, 1, 1.25, 1.5, 1.75, 2];
  function clamp(v, a, b) {
    return Math.min(b, Math.max(a, v));
  }
  function normalize(v = {}) {
    v = v && typeof v === "object" ? v : {};
    return {
      volume: Number.isFinite(v.volume)
        ? clamp(v.volume, 0, 1)
        : defaults.volume,
      rate: rates.includes(v.rate) ? v.rate : 1,
      restore: typeof v.restore === "boolean" ? v.restore : true,
      hold: [350, 510, 750].includes(v.hold) ? v.hold : 510,
      mirror: v.mirror !== false,
      autoStop: v.autoStop !== false,
      theater: v.theater === true,
      autoAdvance: v.autoAdvance !== false,
      muteOnStart: v.muteOnStart === true,
    };
  }
  function readJSON(storage, key, fallback) {
    try {
      const str = storage.getItem(key);
      return str === null ? fallback : JSON.parse(str);
    } catch {
      return fallback;
    }
  }
  function putJSON(storage, key, v) {
    try {
      storage.setItem(key, JSON.stringify(v));
      return true;
    } catch {
      return false;
    }
  }
  function nextIndex(current, count, step, mode = "off") {
    if (!Number.isInteger(count) || count <= 0) return -1;
    if (current < 0) return 0;
    if (mode === "one" && step === 1) return current;
    const next = current + step;
    if (next >= 0 && next < count) return next;
    if (mode === "all") return (next + count) % count;
    return -1;
  }
  function subtitleTime(value) {
    const m = /^(?:(\d{1,3}):)?([0-5]\d):([0-5]\d)[.,](\d{3})$/.exec(value);
    return m
      ? Number(m[1] || 0) * 3600 +
          Number(m[2]) * 60 +
          Number(m[3]) +
          Number(m[4]) / 1000
      : NaN;
  }
  function parseSubtitles(raw) {
    const blocks = raw
      .replace(/^\uFEFF/, "")
      .replace(/\r\n?/g, "\n")
      .split(/\n\s*\n/);
    const cues = [];
    for (const block of blocks) {
      const lines = block.split("\n");
      if (/^(WEBVTT|NOTE|STYLE|REGION)(\s|$)/.test(lines[0] || "")) continue;
      const i = lines.findIndex((l) => l.includes("-->"));
      if (i < 0) continue;
      const match = /^\s*(\S+)\s+-->\s+(\S+)/.exec(lines[i]);
      if (!match) continue;
      const a = subtitleTime(match[1]),
        b = subtitleTime(match[2]);
      const text = lines
        .slice(i + 1)
        .join("\n")
        .replace(/<\/?(?:i|b|u|c(?:\.[^>]+)?|v(?: [^>]+)?)>/gi, "")
        .trim()
        .slice(0, 1000);
      if (Number.isFinite(a) && Number.isFinite(b) && a < b && text)
        cues.push({ a, b, text });
      if (cues.length >= 20000) break;
    }
    return cues.sort((a, b) => a.a - b.a);
  }
  function cueText(cues, t) {
    const hits = [];
    for (const cue of cues) {
      if (cue.a > t) break;
      if (cue.b > t) hits.push(cue.text);
    }
    return hits.slice(-4).join("\n");
  }
  function mediaKey(file) {
    return JSON.stringify([file.name, file.size, file.lastModified]);
  }
  function resumeTime(entry, duration) {
    return Number.isFinite(entry?.time) &&
      entry.time >= 3 &&
      entry.time < duration - 4
      ? entry.time
      : 0;
  }
  function pruning(history, max = 100) {
    return Object.fromEntries(
      Object.entries(history)
        .filter(([, v]) => Number.isFinite(v?.updated))
        .sort((a, b) => b[1].updated - a[1].updated)
        .slice(0, max),
    );
  }
  function loopTransition(loop, t) {
    if (loop.a === null || loop.b !== null) return { a: t, b: null };
    return t >= loop.a + 0.35 ? { a: loop.a, b: t } : null;
  }
  function loopTarget(loop, t) {
    return loop.a !== null && loop.b !== null && t >= loop.b ? loop.a : null;
  }
  function shortcut(e) {
    if (e.isComposing || e.altKey) return null;
    const key = e.key?.toLowerCase();
    if ((e.ctrlKey || e.metaKey) && !e.shiftKey && key === "o") return "open";
    if ((e.ctrlKey || e.metaKey) && !e.shiftKey && key === "g" && !e.dialog)
      return "jump";
    if (e.ctrlKey || e.metaKey || e.dialog || e.field) return null;
    if (e.repeat && [" ", "f", "m", "p", "g", "l", "?"].includes(key))
      return null;
    if (key === " " && e.button) return null;
    if (e.shiftKey && key === "arrowleft") return "previous";
    if (e.shiftKey && key === "arrowright") return "next";
    return (
      {
        " ": "play",
        arrowleft: "back",
        arrowright: "forward",
        arrowup: "louder",
        arrowdown: "quieter",
        f: "full",
        m: "mute",
        p: "queue",
        g: "camera",
        l: "loop",
        "?": "help",
      }[key] || null
    );
  }
  function layoutNext(layout) {
    return (
      { contain: "cover", cover: "scale-down", "scale-down": "contain" }[
        layout
      ] || "contain"
    );
  }
  function mediaError(code) {
    return (
      {
        1: "播放已取消，重新打开文件可重试。",
        2: "读取视频失败，文件可能已移动或无法访问。",
        3: "视频无法解码。请试试 H.264/AAC 格式的 MP4 或 VP8/VP9 格式的 WebM。",
        4: "这个文件格式或编码暂不支持。请试试 MP4 或 WebM。",
      }[code] || "无法播放此文件。"
    );
  }
  // Queue entries use array indices; preserve the active entry when rows move.
  function queueEdit(items, active, index, direction) {
    if (!Number.isInteger(index) || index < 0 || index >= items.length)
      return { items, active };
    const next = items.slice();
    if (direction === 0) {
      next.splice(index, 1);
      return {
        items: next,
        active: index === active ? -1 : index < active ? active - 1 : active,
      };
    }
    const target = index + direction;
    if (
      (direction !== 1 && direction !== -1) ||
      target < 0 ||
      target >= next.length
    )
      return { items, active };
    [next[index], next[target]] = [next[target], next[index]];
    return {
      items: next,
      active: active === index ? target : active === target ? index : active,
    };
  }
  function jumpSeconds(raw) {
    const parts = String(raw).trim().split(":");
    if (parts.length > 3 || parts.some((p) => !/^\d+(?:\.\d+)?$/.test(p)))
      return null;
    if (
      parts.slice(0, -1).some((p) => p.includes(".")) ||
      (parts.length > 1 && parts.slice(1).some((p) => Number(p) >= 60))
    )
      return null;
    const value = parts.reduce((n, p) => n * 60 + Number(p), 0);
    return Number.isFinite(value) ? value : null;
  }
  // Read explicit UTF BOMs first; older Chinese subtitles often use GB18030.
  function decodeSubtitle(data) {
    const b = data instanceof Uint8Array ? data : new Uint8Array(data);
    if (b[0] === 0xff && b[1] === 0xfe)
      return new TextDecoder("utf-16le").decode(b);
    if (b[0] === 0xfe && b[1] === 0xff)
      return new TextDecoder("utf-16be").decode(b);
    try {
      return new TextDecoder("utf-8", { fatal: true }).decode(b);
    } catch {
      return new TextDecoder("gb18030").decode(b);
    }
  }
  function timerDelay(minutes) {
    return [5, 15, 30, 60, 90].includes(Number(minutes))
      ? Number(minutes) * 60000
      : 0;
  }
  // Store at most 25 marked times and avoid near-identical duplicates.
  function addBookmark(entries, t) {
    if (!Number.isFinite(t) || t < 0) return entries;
    if (entries.some((v) => Math.abs(v - t) < 0.5)) return entries;
    return [...entries, t].slice(-25).sort((a, b) => a - b);
  }
  // Bound retained File handles and avoid keeping duplicate copies of the same selection.
  function uniqueFiles(queue, incoming, max = 150) {
    const keys = new Set(
      queue.filter((v) => v.file).map((v) => mediaKey(v.file)),
    );
    const items = [];
    for (const file of incoming) {
      if (queue.length + items.length >= max) break;
      const key = mediaKey(file);
      if (!keys.has(key)) {
        keys.add(key);
        items.push(file);
      }
    }
    return items;
  }
  const api = {
    normalize,
    rates,
    clamp,
    readJSON,
    putJSON,
    nextIndex,
    parseSubtitles,
    cueText,
    mediaKey,
    resumeTime,
    pruning,
    loopTransition,
    loopTarget,
    shortcut,
    layoutNext,
    mediaError,
    queueEdit,
    jumpSeconds,
    decodeSubtitle,
    timerDelay,
    addBookmark,
    uniqueFiles,
  };
  if (typeof module !== "undefined") module.exports = api;
  else root.PalmFeatures = api;
})(globalThis);
