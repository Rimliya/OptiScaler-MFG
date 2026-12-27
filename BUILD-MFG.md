# Windows x64 MFG 构建与维护

[20261227 + MFG-Unlocker 1.8.2 R2 发行包](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.2) · [移植与验证报告](docs/reports/OptiScaler-20261227-MFG-R2-port-and-validation.md) · [历史版本](https://github.com/Rimliya/OptiScaler-MFG/releases)

发行标签 `nightly-20261227-mfg.2` 指向实际编译签名版宿主的源码提交 [6cc17131](https://github.com/Rimliya/OptiScaler-MFG/commit/6cc171311d253df57124fbe8ef39c8f7daa7aa04)。仓库 `main` 上的 README、构建说明及验证报告在构建后更新。若需核对 1222 的历史构建和恢复提交，请参阅 [1222 验证报告](docs/reports/OptiScaler-20261222-MFG-port-and-validation.md)。

## 从空目录构建

需要 Git for Windows、Windows PowerShell、curl.exe、tar.exe 和 Visual Studio 2026 C++ x64 Build Tools（v145）。推荐使用较短的工作路径。脚本查找本机 MSVC 并下载、校验 Microsoft Windows SDK 的 NuGet 包。首次拉取子模块和准备 SDK 时需要联网。

~~~powershell
git clone --recurse-submodules --shallow-submodules https://github.com/Rimliya/OptiScaler-MFG.git
Set-Location OptiScaler-MFG
git switch --detach nightly-20261227-mfg.2
git submodule update --init --recursive --depth 1
git submodule status --recursive
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build-mfg-release.ps1
~~~

核对 `git rev-parse HEAD` 为 `6cc171311d253df57124fbe8ef39c8f7daa7aa04`，九个子模块的状态前缀都应为空格。若只需要编译维护分支，保留 `main` 即可。GitHub 的自动源码压缩包没有展开子模块，请使用 Git 克隆。

脚本通过原解决方案构建 `x64\Release\OptiScaler.dll`，跳过项目的分发复制步骤。编译时间和提交会写入版本资源，自行编译的宿主不带发行签名，文件哈希会不同。脚本不编译外部 MFG 插件。若需构建更早的 1209 标签，先在 `main` 将脚本复制到仓库外，切换旧标签并更新子模块，再给脚本传入 `-SourceDir .`。

## 与发行包配套

- 宿主基于 [OptiScaler Nightly 20261227](https://github.com/optiscaler/OptiScaler-nightly/releases/tag/nightly-20261227)，合入 [dashdogy 的 1.8.2 宿主](https://github.com/dashdogy/OptiScaler/releases/tag/mfgunlocker-v1.8.2)，保留本仓库的动态倍率、目标限帧和兼容性修复。
- [MFG-Unlocker v1.8.2](https://github.com/dashdogy/MFG-Unlocker/releases/tag/v1.8.2) 的插件放在 `OptiScaler\plugins\MFGUnlocker.asi`。使用本仓库的完整包可直接取得匹配的插件、预设、Streamline、XeSS 运行库与许可文件。已有安装替换宿主时保留原代理名，并同步更新插件。
- 发行包的 INI 在仓库预设上调整了三项菜单设置，即 `UseHQFont=true`、`FontSize=15.0` 和 `Theme=dark`。`TTFFontPath=auto` 使用项目内置字体，如需外置字体，可自行指定本机 TTF 文件。发行包不包含苹方文件。
- 预设使用 `Upscaler → DLSSG → MFGUnlocker`。Scene Feed 默认关闭。需要时在 **Frame Gen → FG Input** 选 **Plugin (MFGUnlocker)**，保存并重启。DLSSG 的 **Dynamic MFG** 默认开启，**Use as FPS limit** 默认关闭。维护版在 `[FrameGen]` 中设置 `LiveSwitching=false`。需要实时切换时可设为 true 并重启，实际可选组合受图形 API 和输入路径限制。
- Release 的 `.sha256.txt` 列出安装包、独立 DLL、独立 ASI 和 XESS 运行库包。可用 `Get-FileHash -Algorithm SHA256` 核对。宿主和插件使用同一张自签证书，带 DigiCert 时间戳。Windows 默认不信任该自签根，安装过程不会导入证书。

## 重采样与复测

R2 在 D3D12 的 MFGUnlocker 调用前按深度尺寸重采样运动矢量。`[NvngxFG] XeMFGResampleMotion=auto` 默认关闭。也可在 **Frame Gen → XeMFG Motion Resampling** 切换，再点 **Save Settings**。插件、倍率控制器、FPS 限制、DLSS 超分和原生 DLSS-G 路径沿用 [1227 首版](docs/reports/OptiScaler-20261227-MFG-port-and-validation.md)。

使用 NVIDIA RTX 显卡和独立解压的参考包。标签内的验证脚本以 [1227 首版](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.1) 为参考，维护分支的脚本同时兼容 R2 已带开关的 INI。`-HostDll` 可指向签名版 DLL，省略时测试本地编译结果。每次指定新的输出目录，脚本只在其中创建测试副本。详见[测试内容和限制](tools/xemfg-motion/README.md)。

~~~powershell
pwsh -NoProfile -File .\tools\xemfg-motion\validate.ps1 -Package ..\OptiScaler-1227 -Output ..\motion-results
~~~

## 合入后续更新

从维护分支新建工作分支。首次在克隆中配置两个上游，后续可跳过添加远程的两条命令。

~~~powershell
git switch main
git pull --ff-only origin main
git switch -c update/next-nightly
git remote add upstream https://github.com/optiscaler/OptiScaler.git
git remote add dashdogy https://github.com/dashdogy/OptiScaler.git
git fetch --no-tags upstream master
git ls-remote --tags dashdogy "refs/tags/mfgunlocker-*"
git log --oneline HEAD..upstream/master
~~~

先从官方 Nightly 的发布记录和资产文件名核对目标提交，再核对定制宿主标签及插件版本。两者的发布时间和版本号可能不同。分别检查目标提交与当前分支的共同祖先、净差异和已被官方吸收的改动。1227 合并提交保留两条上游历史，可直接使用 `git merge-base` 和 `git diff` 比对。

合并后同步固定子模块并重新编译。复核插件 ABI、Streamline 模块归属、NVNGX 导出序号、交换链释放、动态倍率及目标限帧。分别验证默认 Upscaler 输入与可选 Plugin 输入，检查高负载时的成功呈现次数和 GPU 等待超时。发布标签应固定到实际编译的源码，文档可在后续提交中补齐。
