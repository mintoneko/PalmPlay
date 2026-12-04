/* Runs real renderer and media model using Chromium plus the same protocol handler.
 * Optional PALM_HAND_FIXTURE points to a JPEG crop of a photographed open palm. */
const { test } = require("node:test");
const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const { join, resolve } = require("node:path");
const { chromium } = require("playwright");
const { makeLocalResponse } = require("../protocol-utils.cjs");
const ui = resolve(__dirname, "../ui");
const fixture = process.env.PALM_HAND_FIXTURE;
test("complete player flows", { timeout: 50000 }, async (t) => {
  const browser = await chromium.launch({
    executablePath: process.env.PALM_CHROMIUM,
    args: ["--mute-audio", "--disable-gpu"],
  });
  t.after(() => browser.close());
  const page = await browser.newPage({
    viewport: { width: 1280, height: 900 },
  });
  const errors = [];
  page.on("pageerror", (e) => errors.push(e.message));
  const handler = makeLocalResponse(ui);
  await page.route("**/*", async (r) => {
    const u = new URL(r.request().url());
    if (u.origin !== "https://palm.test") return r.abort();
    if (u.pathname === "/hand.jpg" && fixture)
      return r.fulfill({ path: fixture, contentType: "image/jpeg" });
    const result = await handler(
      new Request(
        "palmplay://app" + (u.pathname === "/" ? "/index.html" : u.pathname),
        { headers: r.request().headers() },
      ),
    );
    return r.fulfill({
      status: result.status,
      headers: Object.fromEntries(result.headers),
      body: Buffer.from(await result.arrayBuffer()),
    });
  });
  await page.addInitScript((hasFixture) => {
    navigator.mediaDevices.getUserMedia = async () => {
      const c = document.createElement("canvas");
      c.width = 640;
      c.height = 480;
      const ctx = c.getContext("2d");
      let img;
      if (hasFixture) {
        img = new Image();
        img.src = "/hand.jpg";
        await img.decode();
      }
      const draw = () => {
        ctx.fillStyle = "#24242b";
        ctx.fillRect(0, 0, 640, 480);
        if (img) ctx.drawImage(img, 140, 45, 360, 382);
      };
      draw();
      const stream = c.captureStream(24);
      window.palmTrack = stream.getTracks()[0];
      const interval = setInterval(() => {
        if (window.palmTrack.readyState === "ended") clearInterval(interval);
        else draw();
      }, 42);
      return stream;
    };
  }, !!fixture);
  await page.goto("https://palm.test/");
  if (process.env.PALM_SCREENSHOT)
    await page.screenshot({ path: process.env.PALM_SCREENSHOT });
  const close = (id) => page.locator("#" + id + " form button").click();
  const media = page.locator("#video");
  const loaded = () =>
    page.waitForFunction(
      () => document.querySelector("#video").duration === 32,
    );
  const position = async (x) => {
    await media.evaluate((v, x) => {
      v.pause();
      v.currentTime = x;
    }, x);
    await page.waitForFunction(
      (x) => Math.abs(document.querySelector("#video").currentTime - x) < 0.4,
      x,
    );
  };
  await page.locator("#demo").click();
  await loaded();
  await page.locator("#forward").click();
  await page.waitForFunction(
    () => document.querySelector("#video").currentTime >= 10,
  );
  const buffer = readFileSync(join(ui, "demo.mp4"));
  await page.locator("#file").setInputFiles([
    { name: "一.mp4", mimeType: "video/mp4", buffer },
    { name: "二.mp4", mimeType: "video/mp4", buffer },
  ]);
  await loaded();
  assert.equal(await page.locator("#filename").textContent(), "一.mp4");
  await page.locator("#queueOpen").click();
  assert.equal(await page.locator("#queueList li").count(), 3);
  await page.locator("#queueNext").click();
  await loaded();
  await close("queueDialog");
  assert.equal(await page.locator("#filename").textContent(), "二.mp4");
  await position(8);
  await media.evaluate((v) => v.dispatchEvent(new Event("timeupdate")));
  await page.locator("#queueOpen").click();
  await page.locator("#queuePrevious").click();
  await loaded();
  await page.locator("#queueNext").click();
  await loaded();
  await close("queueDialog");
  await page.waitForFunction(
    () => document.querySelector("#video").currentTime >= 7.8,
  );
  await page.locator("#subtitleOpen").click();
  await page
    .locator("#subtitleFile")
    .setInputFiles({
      name: "简体.srt",
      mimeType: "application/x-subrip",
      buffer: Buffer.from("1\n00:00:05,000 --> 00:00:07,000\n中文 <img src=x>"),
    });
  await page.waitForFunction(() =>
    document.querySelector("#subtitleName").textContent.includes("1 条"),
  );
  await close("subtitleDialog");
  await position(5.8);
  await page.waitForFunction(
    () => document.querySelector("#caption").textContent === "中文 <img src=x>",
  );
  assert.equal(await page.locator("#caption img").count(), 0);
  await position(5);
  await page.locator("#loopSet").click();
  await position(7);
  await page.locator("#loopSet").click();
  await media.evaluate((v) => v.play());
  await position(7.1);
  await media.evaluate((v) => v.play());
  await page.waitForFunction(
    () => document.querySelector("#video").currentTime < 6,
  );
  await page.locator("#loopClear").click();
  await page.locator("#settingsOpen").click();
  await page.locator("#rateSelect").selectOption("1.75");
  assert.equal(await media.evaluate((v) => v.playbackRate), 1.75);
  await close("settings");
  await page.locator("#theaterToggle").click();
  assert.equal(await page.locator("#gesturePanel").isVisible(), false);
  await page.locator("#theaterToggle").click();
  assert.equal(await page.locator("#gesturePanel").isVisible(), true);
  await page.locator("#jumpOpen").click();
  await page.locator("#jumpInput").fill("0:04");
  await page.locator("#jumpForm button").click();
  await page.waitForFunction(
    () => document.querySelector("#video").currentTime >= 4,
  );
  await page.locator("#bookmarkOpen").click();
  await page.locator("#bookmarkAdd").click();
  assert.equal(await page.locator("#bookmarkList li").count(), 1);
  await close("bookmarkDialog");
  await page.locator("#sleepOpen").click();
  await page.locator("#sleepMinutes").selectOption("5");
  assert.match(await page.locator("#sleepStatus").textContent(), /将于/);
  await page.locator("#sleepMinutes").selectOption("0");
  assert.match(await page.locator("#sleepStatus").textContent(), /未设置/);
  await close("sleepDialog");
  await media.evaluate((v) => v.play());
  if (fixture) {
    await page.locator("#cameraToggle").click();
    await page.waitForFunction(() =>
      document.querySelector("#preview").classList.contains("active"),
    );
    await page.waitForFunction(
      () =>
        document.querySelector("#indicator span").textContent === "手势已识别",
    );
    assert.equal(await media.evaluate((v) => v.paused), true);
    await page.evaluate(() => {
      window.pose = { pinch: 0.7, x: 0.5, y: 0.5 };
      PalmGestures.classify = () => window.pose;
    });
    await page.waitForFunction(
      () => document.querySelector("#indicator span").textContent === "已就绪",
    );
    await page.evaluate(() => (window.pose.pinch = 0.1));
    await page.waitForFunction(
      () => document.querySelector("#indicator span").textContent === "已捏合",
    );
    const old = await media.evaluate((v) => v.currentTime);
    await page.evaluate(() => (window.pose.x = 0.7));
    await page.waitForFunction(
      (old) => document.querySelector("#video").currentTime > old + 3,
      old,
    );
    await page.evaluate(() => (window.pose = { pinch: 0.7, x: 0.5, y: 0.5 }));
    await page.waitForFunction(
      () => document.querySelector("#indicator span").textContent === "已就绪",
    );
    await media.evaluate((v) => (v.volume = 0.2));
    await page.evaluate(() => (window.pose.pinch = 0.1));
    await page.waitForFunction(
      () => document.querySelector("#indicator span").textContent === "已捏合",
    );
    await page.evaluate(() => (window.pose.y = 0.25));
    await page.waitForFunction(
      () => document.querySelector("#video").volume > 0.5,
    );
    await page.locator("#cameraToggle").click();
    assert.equal(
      await page.evaluate(() => window.palmTrack.readyState),
      "ended",
    );
    await page.locator("#cameraToggle").click();
    await page.waitForFunction(() =>
      document.querySelector("#preview").classList.contains("active"),
    );
    assert.match(await page.locator("#localBadge").textContent(), /摄像头开启/);
    await page.locator("#cameraToggle").click();
    assert.equal(
      await page.evaluate(() => window.palmTrack.readyState),
      "ended",
    );
  }
  assert.deepEqual(errors, []);
});
