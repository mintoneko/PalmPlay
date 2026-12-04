# PalmPlay Qt 预览

这是原生 Qt 6 / C++ 的独立开发分支，旧稳定版仍在主分支。初版的播放后端是 Qt Multimedia（FFmpeg 后端），不是 Electron，也还没有启用 libmpv。控制栏与画面在同一个 Qt Quick 场景中，不是单独的浏览器或浮窗。

解压所有文件后运行 PalmPlay.exe。Ctrl+O 打开本地视频，空格播放和暂停，方向键跳转，F 全屏。可拖进多个文件、打开列表、调整音量和倍速。实体摄像头手势还在迁移，不把当前预览冒充完整版本。

开发需 Qt 6.8+（Quick / Quick Controls / Multimedia）、CMake 和 C++17。使用 `cmake -S native -B build-native` 配置。Windows workflow 在部署目录启动程序并对真实视频帧、暂停和 seek 做端到端检查。
