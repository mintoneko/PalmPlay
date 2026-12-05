# PalmPlay Qt 发布约定

- 标题：`PalmPlay Qt v<版本> · Windows x64`，与 Git 标签一致。
- 预览使用 `v2.0.0-preview.N`，标为 GitHub Pre-release，不替换现有正式版。
- 实体摄像头、硬件解码、长时间播放通过真机验收后才发 `v2.0.0`；第一个正式修复是 `v2.0.1`。
- 固定上传 `PalmPlay-Qt-Windows-x64.zip` 与 `PalmPlay-Qt-Windows-x64.sha256`，用相同提交的 Windows CI 产物，验证 ZIP 和校验值。
- 用户从 Releases 下载；Tags 的 zip/tar.gz 是 GitHub 自动打包的源码。不要为了统一显示重打历史 Git 标签。

## 发布说明模板

### 下载

[Windows x64 免安装 ZIP](替换为此版本的ZIP直链) · [SHA-256](替换为此版本的校验文件直链)

完整解压后打开 `PalmPlay.exe`。

### 本版变化

- 用一到三条说明用户能感受到的改进，不复制提交流水账。

### 验证与限制

[Windows 自动测试](替换为对应提交的成功运行链接)。写明本版实际验证的内容和仍未验证的项。
