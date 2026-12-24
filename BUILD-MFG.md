# Windows x64 MFG 构建与维护

[20261222 + MFG-Unlocker 1.8.1 发行包](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261222-mfg.1) · [恢复与验证报告](docs/reports/OptiScaler-20261222-MFG-port-and-validation.md) · [1221 记录](docs/reports/OptiScaler-20261221-MFG-port-and-validation.md) · [1209 记录](docs/reports/OptiScaler-20261209-MFG-port-and-validation.md)

发行标签 `nightly-20261222-mfg.1` 固定在经复编核对的恢复提交 [f38845cb](https://github.com/Rimliya/OptiScaler-MFG/commit/f38845cb997f3247a66bda9869d3f75c98bf9bc0)。原签名宿主显示的 `82537309` 是此前未推送的本地构建，无法从 GitHub 检出。用原工具链和原工作路径复编后，代码段逐字节相同，差异仅在提交号与时间字段。更换路径也可能改变编译器生成的符号和常量布局。发布文档在 `main` 维护，标签内的说明早于本次发布。

## 从空目录构建

需要 Git for Windows、Windows PowerShell、curl.exe、tar.exe 和 Visual Studio 2026 C++ x64 Build Tools（v145）。推荐使用较短的工作路径。脚本查找本机 MSVC 并下载、校验 Microsoft Windows SDK 的 NuGet 包。首次拉取子模块和准备 SDK 时需要联网。

~~~powershell
git clone --recurse-submodules --shallow-submodules https://github.com/Rimliya/OptiScaler-MFG.git
cd OptiScaler-MFG
git switch --detach nightly-20261222-mfg.1
git submodule update --init --recursive --depth 1
git submodule status --recursive
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build-mfg-release.ps1
~~~

核对 `git rev-parse HEAD` 为 `f38845cb997f3247a66bda9869d3f75c98bf9bc0`，九个子模块的状态前缀都应为空格。若只需要编译维护分支，保留 `main` 即可。GitHub 的自动源码压缩包没有展开子模块，请使用 Git 克隆。

脚本通过原解决方案构建 `x64\Release\OptiScaler.dll`，跳过项目的分发复制步骤。编译时间和提交会写入版本资源，自行编译的宿主不带发行签名，文件哈希会不同。脚本不编译外部 MFG 插件。若需构建更早的 1209 标签，先在 `main` 将脚本复制到仓库外，切换旧标签并更新子模块，再给脚本传入 `-SourceDir .`。

## 与发行包配套

- 宿主基于 [OptiScaler Nightly 20261222](https://github.com/optiscaler/OptiScaler-nightly/releases/tag/nightly-20261222)，合入 [dashdogy 的 1.8.1 宿主](https://github.com/dashdogy/OptiScaler/releases/tag/mfgunlocker-v1.8.1)，保留本仓库的动态倍率、目标限帧和兼容性修复。
- [MFG-Unlocker v1.8.1](https://github.com/dashdogy/MFG-Unlocker/releases/tag/v1.8.1) 的插件放在 `OptiScaler\plugins\MFGUnlocker.asi`。使用本仓库的完整包可直接取得匹配的插件、预设、Streamline、XeSS 运行库与许可文件。已有安装替换宿主时保留原代理名，并同步更新插件。
- 发行包的 INI 在仓库预设上调整了三项菜单设置，即 `UseHQFont=true`、`FontSize=15.0` 和 `Theme=dark`。`TTFFontPath=auto` 使用项目内置字体，如需外置字体，可自行指定本机 TTF 文件。发行包不包含苹方文件。
- 预设使用 `Upscaler → DLSSG → MFGUnlocker`。Scene Feed 默认关闭。需要时在 **Frame Gen → FG Input** 选 **Plugin (MFGUnlocker)**，保存并重启。DLSSG 的 **Dynamic MFG** 默认开启，**Use as FPS limit** 默认关闭。
- Release 的 `.sha256.txt` 列出安装包、独立 DLL、独立 ASI 和 XESS 运行库包。可用 `Get-FileHash -Algorithm SHA256` 核对。宿主和插件使用同一张自签证书，带 DigiCert 时间戳。公开证书只供比对，安装过程不会导入证书。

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

先从官方 Nightly 的发布记录和资产文件名核对目标提交，再核对定制宿主标签及插件版本。两者的发布时间和版本号可能不同。分别检查目标提交与当前分支的共同祖先、净差异和已被官方吸收的改动。1222 恢复提交保留两条上游历史，可直接使用 `git merge-base` 和 `git diff` 比对。

合并后同步固定子模块并重新编译。复核插件 ABI、Streamline 模块归属、NVNGX 导出序号、交换链释放、动态倍率及目标限帧。分别验证默认 Upscaler 输入与可选 Plugin 输入，检查高负载时的成功呈现次数和 GPU 等待超时。发布标签应固定到实际编译的源码，文档可在后续提交中补齐。
