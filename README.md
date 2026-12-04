# PalmPlay

**一款用手势操控的 Windows 视频播放器。** 打开本地视频，然后张开手掌暂停或播放。不使用手势时，也可以用鼠标和键盘操作。

## Windows 下载

| 版本 | 下载 | 如何运行 |
| --- | --- | --- |
| **Qt 原生预览（Windows x64）** | [下载已验证的 Qt ZIP](https://github.com/mintoneko/PalmPlay/releases/download/v2.0.0-preview.16/PalmPlay-Qt-Windows-x64.zip) · [Qt 使用指南与源码](https://github.com/mintoneko/PalmPlay/tree/qt-native/native) | 完整解压，打开 `PalmPlay.exe`。底部「手势」开关默认关闭。 |
| **Electron 稳定版（Windows x64）** | [下载稳定版安装器](https://github.com/mintoneko/PalmPlay/releases/latest) · [稳定版更新记录](CHANGELOG.md) | 运行发布页里的 `Windows-x64-Setup.exe`。 |

[查看所有发布](https://github.com/mintoneko/PalmPlay/releases) · [反馈问题](https://github.com/mintoneko/PalmPlay/issues)

以下截图、快速开始与构建说明适用于 **Electron 稳定版**。

![PalmPlay 的深色播放器界面，右侧是摄像头预览和手势指南](docs/palmplay.png)

## 快速开始

1. 在 Windows 10 或 11（x64）上下载发布页中的 `Windows-x64-Setup.exe` 并运行。无需额外安装 Python、Node.js 或浏览器。安装器未签名，下载页提供 SHA-256 校验文件。
2. 点击「试播示例」体验，或拖入本地视频。推荐 MP4（H.264/AAC）或 WebM（VP8/VP9）；MKV、MOV 等取决于文件所用的容器和编解码器。
3. 需要手势时再点击「开启摄像头」。如果系统拒绝，在 Windows 的「隐私和安全性 → 摄像头」允许桌面应用访问；也可继续用键鼠播放。

| 手势                     | 操作           |
| ------------------------ | -------------- |
| 张开手掌，停留约半秒     | 播放或暂停     |
| 拇指和食指捏住，左右移动 | 后退或前进     |
| 捏住后上下移动           | 提高或降低音量 |

捏合后，首次明显移动会锁定调节方向；松手可以重新选择方向。手掌停留时间可在设置里调整。

## 播放和隐私

- **看片：** 全屏、影院模式、播放列表重排和循环、0.5–2 倍速、可选断点续播。
- **定位：** `Ctrl+G` 跳到指定时间、会话内时间书签、A/B 区间循环。
- **字幕：** 导入 SRT 或 VTT，可调整同步偏移。支持 UTF-8、带 BOM 的 UTF-16 和 GB18030。
- **开关：** 启动静音、自动下一项、定时暂停、摄像头镜像、最小化关闭摄像头。
- **本地处理：** 摄像头默认关闭，不录制视频、不请求麦克风。关闭识别时释放摄像头轨道和识别实例。播放历史只保存在本机，可以清除或关闭。

## 从源码运行

需要 Node.js 22+。Windows 用户可在 Git Bash 中运行：

```bash
git clone https://github.com/mintoneko/PalmPlay.git
cd PalmPlay
bash build/release-models.sh
npm install
npm start
```

| 目录                             | 职责                                  |
| -------------------------------- | ------------------------------------- |
| `main.cjs`、`protocol-utils.cjs` | Electron 窗口、本地资源协议和权限     |
| `ui/`                            | 播放器界面、播放状态、手势与字幕      |
| `tests/`                         | 单元测试和 Chromium 集成测试          |
| `build/`                         | 下载固定版本依赖、生成 Windows 安装器 |

```bash
npm test
npx playwright install chromium
node --test tests/browser.integration.cjs
```

可用 `PALM_HAND_FIXTURE` 指定一张获准使用的单手张掌 JPEG，验证离线识别链路。测试素材不应提交到仓库。构建 Windows 安装器还需 NSIS、Electron Windows x64 ZIP 及官方校验清单：

```bash
bash build/build-windows.sh <electron-win.zip> <SHASUMS256.txt> <输出.exe>
```

## 技术与反馈

使用 **Electron + JavaScript**，界面为 HTML/CSS，视频由 Chromium 的媒体引擎解码，手势由 [MediaPipe Hand Landmarker](https://ai.google.dev/edge/mediapipe/solutions/vision/hand_landmarker/web_js) 在本机处理，不依赖服务端。界面和操作参考 [IINA](https://github.com/iina/iina)、[mpv](https://mpv.io/manual/stable/) 和 [VLC](https://docs.videolan.me/vlc-user/desktop/3.0/en/)。

提交问题时，请附上 PalmPlay 和 Windows 版本、复现步骤、预期和实际行为。如果是播放问题，说明容器和编码即可，不必上传私人视频。开发和发布约定见 [CONTRIBUTING](CONTRIBUTING.md)。
