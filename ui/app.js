(() => {
  "use strict";
  const $ = (id) => document.getElementById(id);
  const media = $("video"),
    stage = $("stage"),
    seek = $("seek"),
    vol = $("vol"),
    camera = $("camera"),
    canvas = $("overlay"),
    player = $("player");
  const F = PalmFeatures;
  const prefs = F.normalize(
    F.readJSON(localStorage, "palmplay:preferences", null),
  );
  const savePrefs = () =>
    F.putJSON(localStorage, "palmplay:preferences", prefs);
  const engine = new PalmGestures.GestureEngine(prefs.hold);
  // Wall-clock deadline keeps the timer correct after a suspended window resumes.
  let deadline = 0,
    sleepTimeout;
  function syncSleep() {
    if (deadline && Date.now() >= deadline) {
      deadline = 0;
      media.pause();
      $("sleepMinutes").value = "0";
      announce("已按时暂停");
    }
    $("sleepOpen").textContent = deadline ? "定时暂停 · 已开启" : "定时暂停";
    $("sleepStatus").textContent = deadline
      ? "将于 " + new Date(deadline).toLocaleTimeString() + " 暂停。"
      : "当前未设置。";
  }
  $("sleepOpen").onclick = () => {
    syncSleep();
    $("sleepDialog").showModal();
  };
  $("sleepMinutes").onchange = (e) => {
    clearTimeout(sleepTimeout);
    const delay = F.timerDelay(e.target.value);
    deadline = delay ? Date.now() + delay : 0;
    if (delay) sleepTimeout = setTimeout(syncSleep, delay);
    syncSleep();
  };
  window.addEventListener("focus", syncSleep);

  function syncTheater() {
    document.body.classList.toggle("theater", prefs.theater);
    $("theaterToggle").setAttribute("aria-pressed", String(prefs.theater));
    $("theaterToggle").textContent = prefs.theater
      ? "显示手势面板"
      : "影院模式";
  }
  $("theaterToggle").onclick = () => {
    prefs.theater = !prefs.theater;
    syncTheater();
    savePrefs();
  };
  syncTheater();
  const clamp = (x, min, max) => Math.max(min, Math.min(max, x));
  const setIcon = (button, name) =>
    button.querySelector("use").setAttribute("href", "#i-" + name);
  let objectUrl = null,
    sourceActive = false,
    timer = 0,
    dragging = false;
  const restored = F.readJSON(localStorage, "palmplay:history", {});
  let history =
    restored && typeof restored === "object" ? F.pruning(restored) : {};
  let playingKey = null,
    lastSave = 0,
    positionReady = false;
  function savePosition(force = false) {
    if (
      !positionReady ||
      !prefs.restore ||
      !playingKey ||
      !sourceActive ||
      !duration()
    )
      return;
    if (!force && Date.now() - lastSave < 2500) return;
    lastSave = Date.now();
    history[playingKey] = { time: media.currentTime, updated: lastSave };
    history = F.pruning(history);
    F.putJSON(localStorage, "palmplay:history", history);
  }
  function announce(message) {
    const osd = $("osd");
    osd.textContent = message;
    osd.hidden = false;
    clearTimeout(timer);
    timer = setTimeout(() => {
      osd.hidden = true;
    }, 1600);
  }
  function touchRange(el, p) {
    el.style.setProperty("--fill", clamp(p, 0, 100) + "%");
  }
  function fmt(s) {
    if (!Number.isFinite(s)) s = 0;
    s = Math.max(0, Math.floor(s));
    return (
      (s >= 3600
        ? Math.floor(s / 3600) +
          ":" +
          String(Math.floor(s / 60) % 60).padStart(2, "0")
        : Math.floor(s / 60)) +
      ":" +
      String(s % 60).padStart(2, "0")
    );
  }
  function duration() {
    return Number.isFinite(media.duration) ? media.duration : 0;
  }
  function update() {
    $("elapsed").textContent = fmt(media.currentTime);
    $("duration").textContent = fmt(duration());
    seek.disabled = !(duration() > 0);
    seek.max = duration() || 1;
    if (!dragging) seek.value = Math.min(media.currentTime, duration());
    touchRange(seek, (100 * Number(seek.value)) / (duration() || 1));
    setIcon($("play"), media.paused ? "play" : "pause");
    $("play").setAttribute("aria-label", media.paused ? "播放" : "暂停");
    const silent = media.muted || media.volume === 0;
    setIcon($("mute"), silent ? "mute" : "volume");
    $("mute").setAttribute("aria-label", silent ? "恢复声音" : "静音");
    vol.value = silent ? 0 : Math.round(media.volume * 100);
    touchRange(vol, Number(vol.value));
  }
  function setTime(t) {
    if (duration() > 0) {
      media.currentTime = clamp(t, 0, duration());
      update();
    }
  }
  function setVolume(v, feedback = false) {
    media.muted = false;
    media.volume = clamp(v, 0, 1);
    prefs.volume = media.volume;
    savePrefs();
    update();
    if (feedback) announce("音量 " + Math.round(media.volume * 100) + "%");
  }
  function toggle(fb = false) {
    if (!sourceActive) {
      if (fb) announce("请先打开视频");
      else $("file").click();
      return;
    }
    if (media.paused) {
      media
        .play()
        .then(() => {
          if (fb) announce("播放");
        })
        .catch((e) => {
          if (e.name !== "AbortError" && !media.error)
            announce("无法自动播放，请点播放按钮");
        });
    } else {
      media.pause();
      if (fb) announce("暂停");
    }
  }
  function load(src, name, file) {
    savePosition(true);
    positionReady = false;
    playingKey = file ? F.mediaKey(file) : null;
    lastSave = 0;
    clearSubtitles();
    clearLoop();
    if (objectUrl) URL.revokeObjectURL(objectUrl);
    objectUrl = file ? src : null;
    sourceActive = true;
    stage.classList.add("loaded");
    $("empty").hidden = true;
    $("dimensions").textContent = "打开中";
    $("filename").textContent = name;
    document.title = name + " · PalmPlay";
    media.src = src;
    media.load();
    media.play().catch((e) => {
      if (e.name !== "AbortError" && e.name !== "NotSupportedError")
        announce("视频已打开，点播放开始");
    });
  }
  let ab = { a: null, b: null };
  function syncLoop() {
    const setting = $("loopSet");
    setting.setAttribute("aria-pressed", String(ab.a !== null));
    setting.textContent =
      ab.b !== null
        ? "A–B " + fmt(ab.a) + " / " + fmt(ab.b)
        : ab.a !== null
          ? "设 B 点"
          : "设 A 点";
    $("loopClear").hidden = ab.a === null;
  }
  function clearLoop() {
    ab = { a: null, b: null };
    syncLoop();
  }
  function markLoop() {
    if (!duration()) {
      announce("请先打开视频");
      return;
    }
    const next = F.loopTransition(ab, media.currentTime);
    if (!next) {
      announce("B 点要在 A 点之后");
      return;
    }
    ab = next;
    syncLoop();
    announce(ab.b === null ? "A 点 " + fmt(ab.a) : "开始区间循环");
  }
  $("loopSet").onclick = markLoop;
  $("loopClear").onclick = clearLoop;
  media.addEventListener("timeupdate", () => {
    if (media.paused) return;
    const target = F.loopTarget(ab, media.currentTime);
    if (target !== null) setTime(target);
  });
  let cues = [],
    offset = 0,
    subtitleSequence = 0;
  function showCaption() {
    const text = F.cueText(cues, media.currentTime - offset),
      caption = $("caption");
    if (caption.textContent !== text) caption.textContent = text;
    caption.hidden = !text;
  }
  function clearSubtitles() {
    subtitleSequence++;
    cues = [];
    offset = 0;
    $("subtitleDelay").value = "0";
    $("subtitleName").textContent = "尚未添加字幕";
    showCaption();
  }
  $("subtitleOpen").onclick = () => $("subtitleDialog").showModal();
  $("subtitleAdd").onclick = () => $("subtitleFile").click();
  $("subtitleRemove").onclick = clearSubtitles;
  $("subtitleDelay").oninput = (e) => {
    offset = clamp(Number(e.target.value) || 0, -60, 60);
    showCaption();
  };
  $("subtitleFile").onchange = async (e) => {
    const file = e.target.files[0];
    e.target.value = "";
    if (!file) return;
    if (file.size > 4 * 1024 * 1024) {
      $("subtitleName").textContent = "字幕文件过大";
      return;
    }
    const key = ++subtitleSequence;
    try {
      const data = await file.arrayBuffer();
      const text = F.decodeSubtitle(data);
      if (key !== subtitleSequence) return;
      const next = F.parseSubtitles(text);
      if (!next.length) {
        $("subtitleName").textContent = "没有可用的字幕条目";
        return;
      }
      cues = next;
      $("subtitleName").textContent = file.name + " · " + cues.length + " 条";
      showCaption();
    } catch {
      $("subtitleName").textContent = "无法读取字幕";
    }
  };
  for (const event of ["timeupdate", "seeked"])
    media.addEventListener(event, showCaption);
  let queue = [],
    current = -1,
    repeat = "off";
  function renderBookmarks() {
    const list = $("bookmarkList");
    list.replaceChildren();
    const item = queue[current];
    $("bookmarkAdd").disabled = !item || !duration();
    (item?.marks || []).forEach((t, index) => {
      const li = document.createElement("li"),
        jump = document.createElement("button"),
        remove = document.createElement("button");
      jump.textContent = fmt(t);
      jump.onclick = () => {
        setTime(t);
        $("bookmarkDialog").close();
      };
      remove.textContent = "移除";
      remove.setAttribute("aria-label", "移除 " + fmt(t));
      remove.onclick = () => {
        item.marks.splice(index, 1);
        renderBookmarks();
      };
      li.append(jump, remove);
      list.append(li);
    });
  }
  $("bookmarkOpen").onclick = () => {
    renderBookmarks();
    $("bookmarkDialog").showModal();
  };
  $("bookmarkAdd").onclick = () => {
    const item = queue[current];
    if (item && duration()) {
      item.marks = F.addBookmark(item.marks || [], media.currentTime);
      renderBookmarks();
    }
  };
  function renderQueue() {
    const list = $("queueList");
    list.replaceChildren();
    $("queueOpen").textContent = queue.length
      ? "播放列表 · " + queue.length
      : "播放列表";
    $("queuePrevious").disabled = current <= 0;
    $("queueNext").disabled = current < 0 || current >= queue.length - 1;
    if (!queue.length) {
      const empty = document.createElement("li");
      empty.textContent = "还没有视频";
      list.append(empty);
      return;
    }
    queue.forEach((item, i) => {
      const li = document.createElement("li"),
        button = document.createElement("button");
      button.type = "button";
      button.textContent = item.name;
      if (i === current) button.setAttribute("aria-current", "true");
      button.addEventListener("click", () => playItem(i));
      const actions = document.createElement("div");
      actions.className = "queue-row-actions";
      for (const [label, glyph, direction] of [
        ["上移", "↑", -1],
        ["下移", "↓", 1],
        ["移除", "×", 0],
      ]) {
        const control = document.createElement("button");
        control.type = "button";
        control.textContent = glyph;
        control.setAttribute("aria-label", label + " " + item.name);
        control.disabled =
          direction !== 0 &&
          (i + direction < 0 || i + direction >= queue.length);
        control.onclick = () => {
          const edit = F.queueEdit(queue, current, i, direction);
          queue = edit.items;
          current = edit.active;
          renderQueue();
        };
        actions.append(control);
      }
      li.append(button, actions);
      list.append(li);
    });
  }
  function playItem(i) {
    const item = queue[i];
    if (!item) return;
    current = i;
    if (item.file) load(URL.createObjectURL(item.file), item.name, item.file);
    else load("./demo.mp4", item.name, false);
    renderQueue();
  }
  function pushFiles(files) {
    const items = Array.from(files).filter(
      (f) =>
        f.type.startsWith("video/") ||
        /\.(mp4|m4v|mov|mkv|avi|webm|ogv|mpeg|mpg)$/i.test(f.name),
    );
    if (!items.length) {
      announce("没有找到视频文件");
      return;
    }
    const fresh = F.uniqueFiles(queue, items);
    if (!fresh.length) {
      const existing = queue.findIndex(
        (item) => item.file && F.mediaKey(item.file) === F.mediaKey(items[0]),
      );
      if (existing >= 0) playItem(existing);
      else announce("列表已满，最多可保留 150 项。");
      return;
    }
    const first = queue.length;
    queue.push(...fresh.map((file) => ({ file, name: file.name })));
    playItem(first);
  }
  $("queueOpen").onclick = () => {
    renderQueue();
    $("queueDialog").showModal();
  };
  $("queueAdd").onclick = () => $("file").click();
  $("queuePrevious").onclick = () => playItem(current - 1);
  $("queueNext").onclick = () => playItem(current + 1);
  $("queueClear").onclick = () => {
    queue = [];
    current = -1;
    renderQueue();
  };
  $("repeat").onclick = () => {
    const modes = ["off", "all", "one"];
    repeat = modes[(modes.indexOf(repeat) + 1) % modes.length];
    $("repeat").textContent =
      "循环：" + { off: "关闭", all: "列表", one: "单个" }[repeat];
  };
  media.addEventListener("ended", () => {
    if (ab.b !== null && ab.b >= duration() - 0.25) {
      setTime(ab.a);
      media.play().catch(() => {});
      return;
    }
    if (current >= 0 && (prefs.autoAdvance || repeat === "one"))
      playItem(F.nextIndex(current, queue.length, 1, repeat));
  });
  $("open").onclick = $("choose").onclick = () => $("file").click();
  $("file").onchange = (e) => {
    if (e.target.files.length) pushFiles(e.target.files);
    e.target.value = "";
  };
  $("demo").onclick = () => {
    let index = queue.findIndex((item) => !item.file);
    if (index < 0) {
      if (queue.length >= 150) {
        announce("列表已满");
        return;
      }
      index = queue.push({ name: "示例 · 暮色轨道" }) - 1;
    }
    playItem(index);
  };
  $("play").onclick = () => toggle();
  $("back").onclick = () => setTime(media.currentTime - 10);
  $("forward").onclick = () => setTime(media.currentTime + 10);
  $("mute").onclick = () => {
    if (media.volume === 0) setVolume(0.5);
    else media.muted = !media.muted;
    update();
  };
  vol.oninput = () => setVolume(Number(vol.value) / 100);
  seek.addEventListener("pointerdown", () => {
    dragging = true;
  });
  for (const event of ["pointerup", "pointercancel", "blur"])
    window.addEventListener(event, () => {
      if (dragging) {
        dragging = false;
        update();
      }
    });
  seek.oninput = () => {
    setTime(Number(seek.value));
    touchRange(seek, (100 * Number(seek.value)) / (duration() || 1));
  };
  media.addEventListener("click", () => toggle());
  stage.addEventListener("dblclick", (e) => {
    if (e.target === media) fullscreen();
  });
  function fullscreen() {
    if (document.fullscreenElement) document.exitFullscreen().catch(() => {});
    else if (player.requestFullscreen)
      player.requestFullscreen().catch(() => {
        if (sourceActive && media.webkitEnterFullscreen)
          media.webkitEnterFullscreen();
        else announce("此浏览器不支持全屏");
      });
    else if (sourceActive && media.webkitEnterFullscreen)
      media.webkitEnterFullscreen();
    else announce("此浏览器不支持全屏");
  }
  $("full").onclick = fullscreen;
  function setRate(rate) {
    prefs.rate = rate;
    media.defaultPlaybackRate = rate;
    media.playbackRate = rate;
    $("speed").textContent = rate + "×";
    $("speed").setAttribute("aria-label", "播放速度 " + rate + " 倍");
    $("rateSelect").value = String(rate);
    savePrefs();
  }
  $("speed").onclick = () =>
    setRate(F.rates[(F.rates.indexOf(prefs.rate) + 1) % F.rates.length]);
  $("settingsOpen").onclick = () => $("settings").showModal();
  $("rateSelect").onchange = (e) => setRate(Number(e.target.value));
  $("autoAdvanceSwitch").checked = prefs.autoAdvance;
  $("autoAdvanceSwitch").onchange = (e) => {
    prefs.autoAdvance = e.target.checked;
    savePrefs();
  };
  $("startMutedSwitch").checked = prefs.muteOnStart;
  $("startMutedSwitch").onchange = (e) => {
    prefs.muteOnStart = e.target.checked;
    savePrefs();
  };
  $("resumeSwitch").checked = prefs.restore;
  $("resumeSwitch").onchange = (e) => {
    prefs.restore = e.target.checked;
    savePrefs();
  };
  $("clearHistory").onclick = () => {
    history = {};
    playingKey = null;
    F.putJSON(localStorage, "palmplay:history", {});
    announce("播放进度已清除");
  };
  media.addEventListener("loadedmetadata", () => {
    positionReady = true;
    if (prefs.restore && playingKey) {
      const t = F.resumeTime(history[playingKey], duration());
      if (t) {
        setTime(t);
        announce("继续播放 " + fmt(t));
      }
    }
  });
  media.addEventListener("timeupdate", () => savePosition());
  media.addEventListener("pause", () => savePosition(true));
  window.addEventListener("pagehide", () => savePosition(true));
  setRate(prefs.rate);
  let fit = "contain";
  $("fitMode").onclick = () => {
    fit = F.layoutNext(fit);
    stage.dataset.fit = fit;
    $("fitMode").textContent =
      "画面：" +
      { contain: "适应", cover: "填满", "scale-down": "原始大小" }[fit];
  };
  media.addEventListener("loadedmetadata", () => {
    $("dimensions").textContent = media.videoWidth
      ? media.videoWidth + "×" + media.videoHeight
      : "本地播放";
  });
  for (const event of [
    "loadedmetadata",
    "durationchange",
    "timeupdate",
    "play",
    "pause",
    "ended",
    "volumechange",
  ])
    media.addEventListener(event, update);
  media.addEventListener("error", () => {
    if (!sourceActive) return;
    sourceActive = false;
    stage.classList.remove("loaded");
    $("empty").hidden = false;
    $("dimensions").textContent = "本地播放";
    $("filename").textContent = "未打开视频";
    document.title = "PalmPlay · 手势视频播放器";
    announce(F.mediaError(media.error?.code));
    update();
  });
  $("jumpOpen").onclick = () => {
    if (!duration()) {
      announce("请先打开视频");
      return;
    }
    $("jumpInput").value = fmt(media.currentTime);
    $("jumpError").textContent = "";
    $("jumpDialog").showModal();
    $("jumpInput").select();
  };
  $("jumpForm").onsubmit = (e) => {
    e.preventDefault();
    const seconds = F.jumpSeconds($("jumpInput").value);
    if (seconds === null || seconds > duration()) {
      $("jumpError").textContent =
        "输入有效时间，不能超过 " + fmt(duration()) + "。";
      return;
    }
    setTime(seconds);
    $("jumpDialog").close();
  };
  $("helpOpen").onclick = () => $("helpDialog").showModal();
  window.addEventListener("keydown", (e) => {
    const target = e.target instanceof HTMLElement ? e.target : null;
    const action = F.shortcut({
      key: e.key,
      ctrlKey: e.ctrlKey,
      metaKey: e.metaKey,
      shiftKey: e.shiftKey,
      altKey: e.altKey,
      repeat: e.repeat,
      isComposing: e.isComposing,
      field: !!target?.closest("input,select,textarea,[contenteditable]"),
      button: !!target?.closest("button"),
      dialog: !!document.querySelector("dialog[open]"),
    });
    if (!action) return;
    const calls = {
      jump: () => $("jumpOpen").click(),
      open: () => $("file").click(),
      play: () => toggle(),
      back: () => setTime(media.currentTime - 10),
      forward: () => setTime(media.currentTime + 10),
      louder: () => setVolume(media.volume + 0.05, true),
      quieter: () => setVolume(media.volume - 0.05, true),
      full: fullscreen,
      mute: () => $("mute").click(),
      queue: () => $("queueOpen").click(),
      camera: () => $("cameraToggle").click(),
      loop: markLoop,
      help: () => $("helpOpen").click(),
      previous: () => playItem(current - 1),
      next: () => playItem(current + 1),
    };
    e.preventDefault();
    calls[action]();
  });
  let dragCount = 0;
  function filesEvent(e) {
    return Array.from(e.dataTransfer?.types || []).includes("Files");
  }
  window.addEventListener("dragenter", (e) => {
    if (filesEvent(e)) {
      e.preventDefault();
      dragCount++;
      $("drop").hidden = false;
    }
  });
  window.addEventListener("dragover", (e) => {
    if (filesEvent(e)) {
      e.preventDefault();
      e.dataTransfer.dropEffect = "copy";
    }
  });
  window.addEventListener("dragleave", (e) => {
    if (filesEvent(e) && --dragCount <= 0) {
      dragCount = 0;
      $("drop").hidden = true;
    }
  });
  window.addEventListener("drop", (e) => {
    if (!filesEvent(e)) return;
    e.preventDefault();
    dragCount = 0;
    $("drop").hidden = true;
    pushFiles(e.dataTransfer.files);
  });
  media.volume = prefs.volume;
  media.muted = prefs.muteOnStart;
  update();

  const ctx = canvas.getContext("2d");
  const links = [
    [0, 1, 2, 3, 4],
    [0, 5, 6, 7, 8],
    [5, 9, 10, 11, 12],
    [9, 13, 14, 15, 16],
    [13, 17, 18, 19, 20],
    [17, 0],
  ];
  let recognizer,
    stream,
    frame = 0,
    sequence = 0,
    loading = false,
    prevTime = -1,
    prevWall = 0,
    anchorTime = 0,
    anchorVolume = 0,
    span = 0,
    prevUi = "";
  function draw(p) {
    if (!camera.videoWidth || !camera.videoHeight) return;
    if (
      canvas.width !== camera.videoWidth ||
      canvas.height !== camera.videoHeight
    ) {
      canvas.width = camera.videoWidth;
      canvas.height = camera.videoHeight;
    }
    const w = canvas.width,
      h = canvas.height;
    ctx.clearRect(0, 0, w, h);
    if (!p) return;
    ctx.strokeStyle = "#b6fae0";
    ctx.fillStyle = "#d7fff0";
    ctx.lineWidth = w / 230;
    ctx.lineJoin = "round";
    ctx.lineCap = "round";
    for (const line of links) {
      ctx.beginPath();
      line.forEach((n, i) => {
        ctx[i ? "lineTo" : "moveTo"](p[n].x * w, p[n].y * h);
      });
      ctx.stroke();
    }
    for (const point of p) {
      ctx.beginPath();
      ctx.arc(point.x * w, point.y * h, w / 150, 0, Math.PI * 2);
      ctx.fill();
    }
  }
  function cameraUi(label, active, info) {
    const key = [label, active, info].join("|");
    if (key === prevUi) return;
    prevUi = key;
    $("indicator").classList.toggle("on", active);
    $("indicator").lastElementChild.textContent = label;
    $("cameraStatus").textContent = info;
    $("localBadge").lastElementChild.textContent = active
      ? "摄像头开启 · 本地处理"
      : "本地处理";
    $("localBadge").classList.toggle("camera-on", active);
  }
  function process(now) {
    if (!stream) return;
    if (
      camera.readyState >= 2 &&
      camera.currentTime !== prevTime &&
      now - prevWall >= 55
    ) {
      prevTime = camera.currentTime;
      prevWall = now;
      try {
        const p = recognizer.detectForVideo(camera, now).landmarks[0];
        draw(p);
        const result = engine.step(
          PalmGestures.classify(
            p,
            camera.videoWidth / camera.videoHeight,
            prefs.mirror,
          ),
          now,
        );
        const progress = $("palmProgress");
        progress.hidden = result.mode !== "palm";
        progress.value = result.progress || 0;
        switch (result.mode) {
          case "toggle":
            toggle(true);
            cameraUi("手势已识别", true, "张开手掌 · 播放 / 暂停");
            break;
          case "held":
            cameraUi("手势已识别", true, "收手后再次张开，可再次触发。");
            break;
          case "palm":
            cameraUi("识别中", true, "保持手掌张开…");
            break;
          case "start":
            anchorTime = media.currentTime;
            anchorVolume = media.muted ? 0 : media.volume;
            span = clamp(duration(), 10, 120); // axis locks until fingers separate
          case "pinch":
            cameraUi("已捏合", true, "保持捏合，左右调进度，上下调音量。");
            break;
          case "seek":
            cameraUi("进度", true, "松开手指即可结束。");
            if (duration()) {
              const target = anchorTime + result.delta * span * 2;
              if (Math.abs(target - media.currentTime) >= 0.16) setTime(target);
              announce(
                "进度 " + fmt(media.currentTime) + " / " + fmt(duration()),
              );
            } else announce("请先打开视频");
            break;
          case "volume":
            cameraUi("音量", true, "松开手指即可结束。");
            setVolume(anchorVolume + result.delta * 2.2, true);
            break;
          case "ready":
            cameraUi("已就绪", true, "已检测到手，试试张开手掌。");
            break;
          default:
            cameraUi("等待手势", true, "把一只手放在画面中央。");
        }
      } catch (e) {
        console.error(e);
        stop("识别中断。请重新开启摄像头。");
        return;
      }
    }
    frame = requestAnimationFrame(process);
  }
  async function createRecognizer() {
    const { FilesetResolver, HandLandmarker } = await import(
      "./vendor/vision_bundle.mjs"
    );
    const wasm = await FilesetResolver.forVisionTasks("./vendor/wasm");
    return await HandLandmarker.createFromOptions(wasm, {
      baseOptions: {
        modelAssetPath: "./vendor/hand_landmarker.task",
        delegate: "CPU",
      },
      runningMode: "VIDEO",
      numHands: 1,
      minHandDetectionConfidence: 0.6,
      minHandPresenceConfidence: 0.56,
      minTrackingConfidence: 0.55,
    });
  }
  // Dispose the WASM task as well as capture tracks. Turning off gestures frees the model heap.
  function stop(info = "开启后，把一只手放在画面中央。") {
    sequence++;
    loading = false;
    cancelAnimationFrame(frame);
    frame = 0;
    const old = stream;
    stream = null;
    if (old) old.getTracks().forEach((t) => t.stop());
    camera.srcObject = null;
    const previous = recognizer;
    recognizer = null;
    try {
      previous?.close();
    } catch (e) {
      console.error(e);
    }
    canvas.width = 1;
    canvas.height = 1;
    $("palmProgress").hidden = true;
    engine.reset();
    prevTime = -1;
    prevWall = 0;
    $("preview").classList.remove("active");
    $("cameraToggle").setAttribute("aria-pressed", "false");
    $("cameraToggle").lastElementChild.textContent = "开启摄像头";
    cameraUi("未开启", false, info);
  }
  $("cameraToggle").onclick = async () => {
    if (stream || loading) {
      stop();
      return;
    }
    if (!navigator.mediaDevices?.getUserMedia) {
      stop("摄像头不可用。请检查 Windows 的摄像头隐私设置。");
      return;
    }
    const token = ++sequence;
    loading = true;
    let phase = "permission";
    $("cameraToggle").lastElementChild.textContent = "取消开启";
    cameraUi("连接中", false, "正在连接摄像头…");
    try {
      const acquired = await navigator.mediaDevices.getUserMedia({
        video: {
          width: { ideal: 480 },
          height: { ideal: 360 },
          frameRate: { ideal: 20, max: 24 },
          facingMode: "user",
        },
        audio: false,
      });
      if (token !== sequence) {
        acquired.getTracks().forEach((t) => t.stop());
        return;
      }
      stream = acquired;
      camera.srcObject = stream;
      stream.getVideoTracks().forEach((track) =>
        track.addEventListener("ended", () => {
          if (token === sequence) stop("摄像头已断开。");
        }),
      );
      phase = "model";
      cameraUi("加载中", false, "正在载入手势模型…");
      await camera.play();
      if (token !== sequence) return;
      if (!recognizer) {
        const instance = await createRecognizer();
        if (token !== sequence) {
          instance.close();
          return;
        }
        recognizer = instance;
      }
      loading = false;
      $("preview").classList.add("active");
      $("cameraToggle").lastElementChild.textContent = "关闭摄像头";
      $("cameraToggle").setAttribute("aria-pressed", "true");
      cameraUi("等待手势", true, "把一只手放在画面中央。");
      frame = requestAnimationFrame(process);
    } catch (e) {
      if (token !== sequence) return;
      const messages = {
        NotAllowedError:
          "未获得摄像头权限。请在 Windows 设置中允许桌面应用访问摄像头。",
        NotFoundError: "未找到摄像头，请连接后重试。",
        NotReadableError: "摄像头可能正被其他应用占用。",
      };
      stop(
        phase === "permission"
          ? messages[e.name] || "无法开启摄像头，请检查系统权限。"
          : "载入本地模型失败，请重新安装 PalmPlay。",
      );
      console.error(e);
    }
  };
  $("holdSelect").value = String(prefs.hold);
  $("holdSelect").onchange = (e) => {
    prefs.hold = Number(e.target.value);
    engine.setHold(prefs.hold);
    savePrefs();
  };
  const syncMirror = () =>
    $("preview").classList.toggle("unmirrored", !prefs.mirror);
  $("mirrorSwitch").checked = prefs.mirror;
  syncMirror();
  $("mirrorSwitch").onchange = (e) => {
    prefs.mirror = e.target.checked;
    engine.reset();
    syncMirror();
    savePrefs();
  };
  $("autostopSwitch").checked = prefs.autoStop;
  $("autostopSwitch").onchange = (e) => {
    prefs.autoStop = e.target.checked;
    savePrefs();
  };
  document.addEventListener("visibilitychange", () => {
    if (document.hidden && prefs.autoStop && (stream || loading))
      stop("窗口已最小化，摄像头已关闭。");
  });
  window.addEventListener("pagehide", () => stop());
})();
