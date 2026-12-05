# PalmPlay Qt

PalmPlay 是一款 Windows 本地视频播放器。可选的摄像头手势用于播放、暂停、跳转和调整音量。Qt 版用 C++ 和 Qt Quick 实现，控制栏与视频在同一个窗口中。解码使用 Qt Multimedia 的 FFmpeg 后端，不依赖 Electron 或浏览器。

## 下载运行

从 [GitHub Releases](https://github.com/mintoneko/PalmPlay/releases) 下载 Qt 预览的 `PalmPlay-Qt-Windows-x64.zip`，**完整解压**后运行 `PalmPlay.exe`。程序旁的 DLL 和 `gestures/` 目录应保留。没准备本地视频时，可以在欢迎页点「试播示例」测试离线播放。Qt 版目前为预览，原来的 Electron 版仍在主分支维护其历史发布。

## 使用

| 操作 | 方法 |
| --- | --- |
| 打开视频 | 拖进窗口、Ctrl+O，或用 Windows「打开方式」 |
| 编辑播放列表 | Ctrl+L；「添加」不中断当前视频，× 移除其它单项，「清空其余」保留当前视频 |
| 播放控制 | 空格暂停，左右键跳转，上下键调音量，Home 回到片头，F 全屏 |
| 画面 | 「更多 → 画面」可选填满画面（裁剪边缘）或始终显示控制栏；这两项会在重启后保留；Esc 退出全屏 |
| 上一项 / 下一项 | Ctrl+← / Ctrl+→ |
| 音轨 | 「更多 → 音轨」按名称和语言选择，也可关闭音轨 |
| 字幕 | 播放时拖入一份 SRT/VTT，或 Ctrl+Shift+O；「更多」里可切换内嵌字幕或调整外挂字幕时间 |
| 连续观看 | 「更多」里可调整倍速、设置 A/B 循环、定时暂停，或关闭自动下一项；关闭断点续播会清除历史位置 |

WebVTT 字幕以纯文本显示；不应用文件内的字体、颜色或位置设置。

### 手势与隐私

摄像头默认关闭。点击底部「手势」或按 Ctrl+Shift+G 才开启，张掌停约半秒可切换播放 / 暂停；捏合左右移动跳转，上下移动调音量。想先练习，在「更多 → 手势」勾选「练习模式（只识别，不控制）」再开启手势。右上角会显示识别结果，不会暂停、跳转或调音量。不勾选练习就可正常控制；如果容易误触，可以把张掌停留时间设为「稳」。关闭手势或最小化播放器会停止摄像头。识别在本机完成，视频和摄像头画面不会上传。

Windows 自动测试也会把成品 ZIP 解压到独立目录，再用正常入口打开视频，不依赖开发用的 Qt SDK 搜索路径。测试覆盖 MP4/H.264、MKV/HEVC、WebM/VP9、短片的 4K H.264 软解及跳转、带空格的中文路径、多音轨与内嵌字幕的选择和关闭、部分播放控制和字幕，以及手势状态的输入回放、静态照片上的离线手势识别。Windows CI 还会连续切换文件、解码并跳转 32 次。实体摄像头响应、硬件解码与长时间播放尚未完成真机验收。 可按 [Windows 真机验收清单](docs/windows-acceptance.md) 检查和记录结果。

## 播放遇到问题

如果正常打开文件仍黑屏、花屏或闪退，可尝试「更多 → 画面 → 兼容模式：仅软件解码」，然后重新打开 PalmPlay。也可从命令行运行 `PalmPlay.exe --software-decoding`，只对这次启动生效。软件解码不依赖视频解码硬件，但播放高分辨率视频可能消耗更多 CPU。

## 从源码构建

需要 CMake 3.21+、C++17、Qt 6.8（Quick、Quick Controls、Multimedia）。在仓库根目录执行：

```sh
cmake -S native -B build-native
cmake --build build-native --config Release
```

Windows 可用 `windeployqt --qmldir native/qml` 部署 Qt 依赖。开发时运行 `python native/tools/fetch_gestures.py <程序目录>/gestures` 获取固定版本的 MediaPipe C DLL 和模型。Python 仅用于获取构建依赖，播放器本身不需要 Python。第三方许可见 [native/vendor/licenses](vendor/licenses/)。
