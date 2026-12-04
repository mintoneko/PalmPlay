# PalmPlay Qt 预览

这是原生 Qt 6 / C++ 的独立开发分支，旧稳定版仍在主分支。初版的播放后端是 Qt Multimedia（FFmpeg 后端），不是 Electron，也还没有启用 libmpv。控制栏与画面在同一个 Qt Quick 场景中，不是单独的浏览器或浮窗。

解压所有文件后运行 PalmPlay.exe。Ctrl+O 打开本地视频，空格播放和暂停，左右方向键跳转，上下键调音量，Home 回到开头，F 全屏。可用 Windows「打开方式」将本地视频交给 PalmPlay。可拖进多个文件、打开列表、调整音量和倍速。在「更多」切换音轨或内嵌字幕，也可载入本地 SRT / VTT 字幕（UTF-8 或带 BOM 的 UTF-16）。点击「手势」开启本地摄像头识别：张掌停约半秒播放 / 暂停；捏合左右调进度、上下调音量。关闭或最小化会停止摄像头。视频和画面不会上传。实体摄像头尚未在 Windows 真机验证，本预览不等于旧版的全部功能。

开发需 Qt 6.8+（Quick / Quick Controls / Multimedia）、CMake 和 C++17。使用 `cmake -S native -B build-native` 配置。Windows workflow 在部署目录启动程序并对真实视频帧、暂停和 seek 做端到端检查。

运行包的 gestures 目录含固定版本的 MediaPipe C DLL 与本地模型。源码开发可运行 python native/tools/fetch_gestures.py <程序目录>/gestures。


### 连续观看

「更多」里可以定时暂停、设置 A/B 循环，以及给外挂字幕加减时间偏移。歇一会儿回来，可从本机保存的位置续播；关掉「断点续播」会清除已有记录。手势误触时，把「张掌响应」设为「稳」。
