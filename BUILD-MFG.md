# 1209 MFG 构建与后续合并

[最终签名安装包、独立 DLL 和 SHA-256](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261209-mfg.1) 可从本仓库的公开 Release 下载。标签指向实际编译宿主的源码 76c7595e82c092f2dd2c31d56f01c68b6cc7b9b6。main 在此基础上维护构建工具和本文。上游 1209 为 a00b72297c5c1df75d89912bc8c6ce144288dc6d，定制来源为 dashdogy/OptiScaler 的 7f382da9c5f59b85539f1556afc1b88c3fe07330。

## 从空目录恢复

本仓库可匿名克隆。构建需要 Git for Windows、PowerShell、curl.exe、tar.exe 和 Visual Studio 2026 C++ x64 Build Tools（v145）。脚本自动查找本机 MSVC，下载并校验微软 Windows SDK NuGet 包。子模块取父仓库记录的固定提交。构建目录宜采用短路径。

~~~powershell
git clone --recurse-submodules --shallow-submodules https://github.com/Rimliya/OptiScaler-MFG.git
cd OptiScaler-MFG
powershell -NoProfile -ExecutionPolicy Bypass -File ./tools/build-mfg-release.ps1
~~~

产物为 x64/Release/OptiScaler.dll。要编译**当时的精确提交**，先从 main 复制脚本到仓库外，再切换标签并传入源码路径。

~~~powershell
Copy-Item ./tools/build-mfg-release.ps1 ../build-1209.ps1
git switch --detach nightly-20261209-mfg.1
git submodule update --init --recursive --depth 1
powershell -NoProfile -ExecutionPolicy Bypass -File ../build-1209.ps1 -SourceDir .
~~~

编译会嵌入本机生成时间；自行构建的 DLL 需要独立签名。需要原始签名、XeFG 1.3.4.95、XeLL 1.3.2.10、MFG-Unlocker 1.7.3 和 Streamline 2.14.16 时可直接下载 Release 完整包。包内 DLL 与独立附件相同。签名身份为 For_ZZZ_signature，带 DigiCert 时间戳；Windows 默认根证书信任取决于本机策略。

## 合入后续改动

按上述命令克隆后，`origin` 指向 `Rimliya/OptiScaler-MFG`。第一次更新前添加官方和定制仓库，后续可分别跟踪其变化。

~~~powershell
git switch main
git remote add upstream https://github.com/optiscaler/OptiScaler.git
git remote add dashdogy https://github.com/dashdogy/OptiScaler.git
git fetch upstream master
git fetch dashdogy mfgunlocker-v1.7.2
git merge-base HEAD upstream/master
git log --oneline HEAD..upstream/master
~~~

在新分支上合入已核实的目标上游提交；更新子模块后重新编译。比较定制分支时，以其已发布的版本标签为准。1209 已吸收部分旧修复，注意 Streamline API 选择、手动与动态倍率的回退、交换链最终 Release、XeLL 帧标记与插件 ABI。发布资产的校验文件同时列出安装 ZIP 和签名 DLL 的 SHA-256。
