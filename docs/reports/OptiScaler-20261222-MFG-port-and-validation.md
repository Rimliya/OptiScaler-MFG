# OptiScaler 20261222 + MFG-Unlocker 1.8.1 移植与验证报告

2026-12-24 · Windows x64 Release · [下载发行包](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261222-mfg.1) · [构建与后续更新](../../BUILD-MFG.md)

**本次发布保留 12 月 23 日的原签名宿主和插件。** 原宿主显示 `82537309`，该本地提交未推送。根据两条上游历史和原合并记录恢复的源码为 [`f38845cb`](https://github.com/Rimliya/OptiScaler-MFG/commit/f38845cb997f3247a66bda9869d3f75c98bf9bc0)，发行标签 `nightly-20261222-mfg.1` 指向这个提交。恢复源码在原路径复编后，宿主的整个代码段与原签名前文件逐字节一致。两个未签名文件的全部差异都在提交号和时间字段。原 Git 对象没有找回，无法据此证明每个源文件或提交元数据都相同。

## 源码与移植范围

| 来源 | 版本与提交 | 本次处理 |
| --- | --- | --- |
| 维护分支 | [1221 维护记录 `c93b0d65`](https://github.com/Rimliya/OptiScaler-MFG/commit/c93b0d650c2bae968bd8beaa32602ededb0afaa3) | 沿用动态倍率、目标限帧、NVNGX 导出序号与兼容性改动 |
| [官方 Nightly 20261222](https://github.com/optiscaler/OptiScaler-nightly/releases/tag/nightly-20261222) | [`b1efe62b`](https://github.com/optiscaler/OptiScaler/commit/b1efe62b1736bd00707a8c732ef145335a3da62a) | 合并为 [`4311fa02`](https://github.com/Rimliya/OptiScaler-MFG/commit/4311fa026da0ce8ac5d4fcdd242f75d27d8f1806) |
| [dashdogy 定制宿主 1.8.1](https://github.com/dashdogy/OptiScaler/releases/tag/mfgunlocker-v1.8.1) | [`50dc2b12`](https://github.com/dashdogy/OptiScaler/commit/50dc2b121cf48e13248448743b74c7e490fac43b) | 在官方更新之上合入宿主修复，生成 `f38845cb` |
| [MFG-Unlocker v1.8.1](https://github.com/dashdogy/MFG-Unlocker/releases/tag/v1.8.1) | [`18bd782e`](https://github.com/dashdogy/MFG-Unlocker/commit/18bd782e0155c2b9382e2cd41a5799ed718916d2) | 使用作者的 `MFGUnlocker.dll`，改名为 `MFGUnlocker.asi` 并签名。插件独立于宿主构建 |

相对 1221 维护分支，恢复提交变更 27 个文件，新增 542 行、删除 164 行。合并保留两条上游历史。后续可用 `git merge-base` 和 `git diff` 直接比较。

- **官方 1222** 更新了多超分实例管理、各图形 API 的 GPU 计时、Flip Meter 暂停及恢复、缺少游戏 Sleep 调用时的 LatencyFleX 2 路径，以及 Dead Space 释放 DLSS 缓存的时机。
- **定制宿主 1.8.1** 修复 DX11 与 DX12 互操作交换链重复包装、同一窗口的菜单渲染 API 冲突，以及垂直同步下动态倍率难以回落的问题。
- **维护版预设** 继续使用 `Upscaler → DLSSG → MFGUnlocker`。DLSS 超分独立配置，帧生成交由插件提供的 XeMFG。Dynamic MFG 默认开启，预设 2×–4×，4× 为上限。目标帧率为 Auto，Use as FPS limit 和 Scene Feed 默认关闭。没有新增 DLSS 5 宿主接入。

### 合并冲突与接口检查

| 文件 | 保留的行为 |
| --- | --- |
| `OptiScaler/hooks/FG_Hooks.cpp` | 采用官方多实例 GPU 计时。DX11 与 DX12 互操作时同时传入插件的 D3D12 队列和 D3D11 上下文，常规 D3D12 路径沿用当前队列。插件输入仍在本次帧生成输出之前标记资源。 |
| `OptiScaler/inputs/NVNGX_DLSS_Vk.cpp` | 记录 `UpscalerInstances::Evaluated`，保留 Vulkan 和 Vulkan 转 DX12 两种 `UpscaleEnd` 回调。 |
| `OptiScaler/framegen/xefg/XeFG_DynamicCount.h` | 合并刷新率上限附近的降档探测，保留 DLSS-G 低延迟等待时间的特殊处理，避免把固定的 Reflex 等待当作可利用的余量。 |

宿主和插件的 `OPTI_PLUGIN_API_VERSION` 均为 3。对照两份 `optiscaler_plugin.h`，插件侧只多四行来源注释。`OptiPluginInit`、`InitializeASI` 和 `MfgXeMFGProviderGetApi` 均存在。沿用原有 Streamline、NVNGX 替换和插件加载路径。原生 NVIDIA DLSS-G 需要将 FG Nvngx Replacement 设为 `None (Real DLSSG)`，更高倍率取决于显卡、驱动与游戏。

## 复编与二进制核对

使用 Visual Studio 2026 Build Tools、MSBuild 18.12.2、MSVC 14.52.37025（v145）和 Windows SDK 10.0.26100.0（NuGet 10.0.26100.9457）。两次均从固定的九个子模块和原解决方案执行 `tools/build-mfg-release.ps1`。Release x64 编译和链接成功。每次均有 22 条 C4828 字符集警告和 1 条 LNK4098 默认库冲突警告，保留原编译参数。

| 对比项 | 结果 |
| --- | --- |
| 恢复源码的 Git 树 | `d0a16f8a6e3cd236cb2f8b3a9f8c9ffae982f67a` |
| 原 DLL 签名前 SHA-256 | `c92bf336eb2c4bd4077a3320069b3760f1c7164950de48c54a8e7f8347cb1adc` |
| 新目录复编 SHA-256 | `95daac68cb5fcf96fb5011bed6d14e82f7f825218b01021582061340e4bfef23` |
| 原路径独立复编 SHA-256 | `55534905d20a3cbe401a6a40f17edd1033930aa9dd16fc82d26a90d1224c5fae` |
| 原路径复编和原签名前文件的 `.text` | 完整原始节长 6,107,648 字节，SHA-256 均为 `5bff1e39a4fd4a5113c0ef4c381421bc1ee6b15f58a55dc3abb0c78598ced4a6` |
| 作者的插件 DLL 签名前 SHA-256 | `9e2173a119684b0352f3390cd762905239ffcc23ad52b1011949700c5d1e8fa7` |

1. 验证原签名与 PE 映像摘要后，在内存中去除证书表并还原签名前的校验和、安全目录。宿主的结果与原签名前哈希一致。插件与作者发布的 DLL 逐字节相同。
2. 新工作路径下，`.text` 的 14 个常量表引用有 28 个字节不同，同时观察到匿名命名空间标识和常量布局差异。取同一提交，在原工作路径独立检出并重新编译后，这些差异消失。
3. 原路径复编和原签名前文件各 30,287,872 字节。仅 PE 头 3 字节、`.rdata` 20 字节、`.rsrc` 14 字节不同。差异位于 COFF 及两个调试目录时间戳、ASCII 和 UTF-16 两份版本字符串中的提交号与构建时间。仅在内存中统一这些字段后，两个文件完全相同。发布附件未修改，也未重签。

### 导出、依赖与证书

| 文件 | 格式 | 具名导出 | 仅序号导出 | 直接依赖 | 延迟依赖 |
| --- | --- | ---: | ---: | ---: | ---: |
| `OptiScaler.dll` | PE32+ AMD64 | 968 | 0 | 65 | 4 |
| `MFGUnlocker.asi` | PE32+ AMD64 | 870 | 427 | 3 | 9 |

MSVC DUMPBIN 检查表明宿主的具名导出及序号与官方 1222 和维护版 1221 一致。签名宿主与新目录复编版的导出地址、直接依赖、延迟依赖均一致。相对官方 1222 少一个 `api-ms-win-core-debug-l1-1-0.dll` 导入，相对 1221 的依赖集合无变化。宿主仍需 x64 Visual C++ 运行库和 UCRT。签名插件的导出和两类依赖与作者原件一致。

两份文件的 Authenticode CMS 签名、PE 映像摘要和 RFC 3161 时间戳绑定均通过。DigiCert 时间戳分别为 2026-12-23 01:12:40 UTC（宿主）和 01:14:04 UTC（插件）。签名证书为 `For_ZZZ_signature`，指纹 `5627249EDC5AC80C3137E4E55E1D6C494DC22B43`。**Windows 默认不信任此自签根。** 随包的公开证书只供核对，安装过程不会导入证书。

## 运行验证

### 12 月 24 日恢复后复验

使用 RTX 4060 Laptop GPU 和独立的 Windows D3D12 隐藏窗口。每轮从完整发行 ZIP 解压新的测试副本，宿主以 `dxgi.dll` 名称加载，记录应用调用、插件日志和 GPU 读回。复编对照只替换测试副本内的宿主。没有启动游戏或改写游戏目录。

| 项目 | 观察结果 |
| --- | --- |
| 1.8.1 策略测试 | 用恢复版宿主头文件编译插件仓库的测试。动态倍率 73/73、目标限帧 9/9 通过。 |
| Scene Feed | live policy、OptiScaler 控件、游戏输入、camera only、Vulkan observer、D3D12 bindings、Unity URP、mip bias 和 Live Opti WARP 共 9 组通过。WARP 使用上游目标的编译选项。 |
| 原签名包，默认 INI | 两次各 220/220 次应用 Present 成功。均创建两个 DLSS 实例，中途释放次实例，最后释放主实例。XeFG 1.3.4.95 就绪。两轮 Tensor Core 调用分别为 9,464、9,256 次，均为 0 回退。 |
| 原路径复编版 + 原签名插件 | 同场景 220/220 次应用 Present 成功，两个 DLSS 实例创建及释放通过。Tensor Core 调用 9,308 次，0 回退。三轮各 7 份对应 GPU 读回的 SHA-256 完全一致，退出后 382 项 INI 配置值均保持不变。 |
| 原签名包，120 FPS 限帧 | 在单独副本设置目标 120 并打开 Use as FPS limit，普通和详细日志两轮各 740/740 次应用 Present 成功。详细日志中动态倍率由 4× 降至 3× 再降至 2×，记录 1,922 次底层成功呈现，最后 600 个间隔共 5.000188 秒，折算 **119.995 次/秒**。该轮未记录等待超时，Tensor Core 调用 24,924 次、0 回退。 |
| 交换链生命周期 | 两轮创建、调整缓冲区尺寸、释放与重建，合计 240/240 次应用 Present 成功，设备未移除。该轮没有创建 DLSS 超分实例。 |

**长帧与测试边界。** 双实例签名包首轮测试期间，同机正运行另一款游戏，曾采到 GPU 使用率 100%。该轮出现 66 条 Streamline 帧时间超过 100 ms 的提示，复编版为 4 条，签名包重复测试为 2 条。三轮系统负载没有统一控制，仅用于验证功能，不能据此比较版本性能或认定发生性能回退。部分轮次有 NGX 在线更新或菜单版本检查失败的记录。应用 Present 成功不代表画面始终平滑，日志呈现频率也不能代替对显示器实际输出的测量。

### 12 月 23 日的原构建记录

原构建曾测试 DLSS、XeFG、动态倍率、30 与 120 FPS 限帧、Tensor 和可选 Scene Feed。此前部分 DX11 Scene Feed 合成测试出现 500 ms GPU fence 超时，dashdogy 1.8.1 原版宿主对照也出现过。原因未确定，Scene Feed 继续默认关闭。历史明细日志已丢失，以上作为历史记录保留。

本版未做实际游戏验收、Vulkan 游戏测试或 NVIDIA 原生 DLSS-G 高倍率解锁验证。上一版的游戏观察仅适用于对应版本。仅在允许加载第三方插件的环境使用。

## 公开包与校验

保留原宿主、ASI、安装脚本、公开证书、项目 LICENSE 和第三方许可。47 个文件中有 45 个原样保留，另外两项为去除个人字体路径的 `OptiScaler.ini` 和公开版 `安装说明.txt`。`[Menu]` 使用 `TTFFontPath=auto`、`UseHQFont=true`、`FontSize=15.0` 和 `Theme=dark`，没有随包分发苹方。完整包已逐项检查 CRC 和 SHA-256。

| 附件 | SHA-256 |
| --- | --- |
| [完整安装包](https://github.com/Rimliya/OptiScaler-MFG/releases/download/nightly-20261222-mfg.1/OptiScaler-20261222-MFG-1.8.1-win-x64-user-signed.zip) | `c3ea029aa44b35798af42f430bbd402722cc1689ff231e3b1c359ce5ff311902` |
| `OptiScaler.dll` | `6423d19d0327ca0361fe779d8fea25569594a8570bce5ed170af1d3ba648b240` |
| `MFGUnlocker.asi` | `d23bacdfeca302e506bddcba57e649563f60da68c80405f21a5a78c20e02aa75` |
| `XESS-runtime-win-x64.zip` | `7811a28eb256291acb1b08d2bbcc92cc4fec46bab587fde967c52d40cc78f6c6` |

[下载 SHA-256 校验文件](https://github.com/Rimliya/OptiScaler-MFG/releases/download/nightly-20261222-mfg.1/OptiScaler-20261222-MFG-1.8.1-win-x64-user-signed.sha256.txt)。独立 XESS 包的 `libxess.dll` 和 `libxess_dx11.dll` 为 2.0.2.68，`libxess_fg.dll` 为 1.3.4.95，`libxell.dll` 为 1.3.2.10。四个文件均与完整包内对应文件一致。完整包另含 Streamline 2.14.16。
