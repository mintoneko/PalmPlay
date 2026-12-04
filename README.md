# PalmPlay 1.0.0 · Windows 桌面版

## 安装与使用
1. 在 Windows 10/11 的 Intel 或 AMD 64 位电脑上解压发行包，打开 `PalmPlay-1.0.0-Windows-x64-Setup.exe`。这是独立桌面软件，不用安装 Python、Node.js 或浏览器，不用管理员权限。
2. 从开始菜单打开 **PalmPlay**。可用「试播示例」快速测试，也可打开或拖入本地视频。卸载入口在 Windows「已安装的应用」。
3. 要用手势时点「开启摄像头」。若系统拒绝，到「设置 → 隐私和安全性 → 摄像头」允许桌面应用访问摄像头。
4. 该安装包没有数字签名，系统可能显示未知发布者。请核对发行包里的 SHA-256；不要为此关闭系统防护。

## 手势与播放
- **张开手掌**并停留约半秒：播放或暂停。收手后可再次触发，保持时间可调。
- **拇指和食指捏住后横移**：调进度。**竖移**：调音量。第一次明显移动锁定方向，松手后可改方向。
- **播放器功能**：播放列表与循环、A/B 段落循环、0.5–2 倍速、断点续播、SRT/VTT 外挂字幕及同步偏移、全屏和快捷键。
- 摄像头默认关闭，不采集麦克风。画面和文件在本机处理，模型已随安装包提供，应用不向公网发起请求。
- 建议使用 MP4（H.264/AAC）或 WebM（VP8/VP9）。不保证兼容全部 MKV、HEVC、DVD、DRM、ASS 或内嵌字幕。

## 实现
- 前端：HTML/CSS/JavaScript，实现播放器、播放状态和手势交互。
- 桌面层：Electron + Node.js（JavaScript），管理窗口、离线资源和摄像头权限；没有远程后端。
- 播放：Electron 内置 Chromium 的媒体引擎。识别：MediaPipe Hand Landmarker + WASM。

## 开源参考
- [IINA](https://github.com/iina/iina)：播放器布局、播放列表、字幕与快捷键的交互参考。
- [mpv](https://mpv.io/manual/stable/)：watch-later、A/B 循环与字幕时序。
- [VLC](https://docs.videolan.me/vlc-user/desktop/3.0/en/basic/settings/adjustmentsandeffects.html)：字幕偏移等播放器习惯。
- [MediaPipe](https://ai.google.dev/edge/mediapipe/solutions/vision/hand_landmarker/web_js) 和 [Electron](https://www.electronjs.org/docs/latest/api/protocol/)：实际依赖及 API。运行库、模型和相关许可随程序分发。未移植 IINA、mpv 或 VLC 的实现代码。

开发包中的 `CHANGELOG.md` 记录各轮迭代。运行 `npm test` 可跑单元测试；可选的 `tests/browser.integration.cjs` 使用 Chromium 跑界面与手势链路。安装包可用 NSIS 复现，见 `build/build-windows.sh`。Windows 真机安装及实体摄像头仍需要在目标设备验证。
