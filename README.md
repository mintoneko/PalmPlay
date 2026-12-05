<div align="center">

# PalmPlay

**手不用碰键盘，视频也能随手暂停。**

Windows 本地播放器 · Qt / C++ · 离线手势识别

[![Windows CI](https://github.com/mintoneko/PalmPlay/actions/workflows/qt-windows.yml/badge.svg?branch=main)](https://github.com/mintoneko/PalmPlay/actions/workflows/qt-windows.yml)

[**下载 v2.0.0 · Windows x64**](https://github.com/mintoneko/PalmPlay/releases/download/v2.0.0/PalmPlay-Qt-Windows-x64.zip)
&nbsp;·&nbsp; [发布说明](https://github.com/mintoneko/PalmPlay/releases/tag/v2.0.0)
&nbsp;·&nbsp; [反馈问题](https://github.com/mintoneko/PalmPlay/issues)

![Windows 上的 PalmPlay Qt 界面截图，正在播放离线示例 Dusk Orbit](docs/palmplay-qt-hero.png)

</div>

## 三个手势，上手就能用

![张掌切换播放，捏合水平拖动跳转、垂直拖动调音量](docs/palmplay-gestures.svg)

| 手势 | 动作 |
| --- | --- |
| 张开手掌，停约半秒 | 播放或暂停 |
| 捏合后左右移动 | 跳转进度 |
| 捏合后上下移动 | 调整音量 |

## 快速开始

1. 完整解压，运行 `PalmPlay.exe`。点击「试播示例」，或把本地视频拖进窗口。
2. 需要手势时，点击底部「手势」。识别和播放都在本机完成。
3. 想先练习，在「更多 → 手势」打开「练习模式」。它会显示识别结果，但不会控制播放。摄像头默认关闭，画面在本机处理。

Qt 版支持外挂与内嵌字幕、多音轨、播放列表、倍速、断点续播、A/B 循环及定时暂停。播放异常时，可从错误提示或「更多 → 画面」切换到软件解码，重启后生效。

## 源码与兼容性

- [Qt 源码](https://github.com/mintoneko/PalmPlay/tree/v2.0.0/native) · [使用与构建方法](https://github.com/mintoneko/PalmPlay/blob/v2.0.0/native/README.md) · [Windows 真机验收清单](https://github.com/mintoneko/PalmPlay/blob/v2.0.0/native/docs/windows-acceptance.md)
- Windows 自动测试覆盖正常解压启动、字幕、音轨、4K 短片软解和 150% 缩放。实体摄像头、显卡硬解和长时间真机播放仍待验证。
- 当前源码只包含 Qt 版。已发布的旧版本保留在 [历史发布](https://github.com/mintoneko/PalmPlay/releases)。

项目首页组织参考了 [IINA](https://github.com/iina/iina)、[mpv](https://github.com/mpv-player/mpv) 和 [MPC-HC](https://github.com/clsid2/mpc-hc) 的 README。
