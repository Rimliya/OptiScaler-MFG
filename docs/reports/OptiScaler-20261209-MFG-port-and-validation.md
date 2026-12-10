# OptiScaler 20261209 MFG 移植与验证记录

2026-12-10 在本机完成 MSVC Release x64 编译。交付 ZIP 和独立 DLL 含同一份 SHA-256 Authenticode 自签名宿主。独立进程验证覆盖 D3D12 DLSS 超分、插件注册和交换链生命周期。XeMFG 的 CUDA 对照测试使用插件项目的测试宿主。游戏内画质、帧数与 Vulkan 实机表现尚未验证。

## 源码定位

| 用途 | 仓库及版本 | 已确认的提交 |
|---|---|---|
| 1209 基线 | [官方 nightly-20261209 发布记录](https://github.com/optiscaler/OptiScaler-nightly/releases/tag/nightly-20261209)，发布说明的 last-sha 和资产名一致 | a00b72297c5c1df75d89912bc8c6ce144288dc6d |
| 定制宿主 | [dashdogy 最新宿主发布 mfgunlocker-v1.7.2](https://github.com/dashdogy/OptiScaler/releases/tag/mfgunlocker-v1.7.2)，版本分支、发布标签解引用和 SOURCE.txt 一致 | 7f382da9c5f59b85539f1556afc1b88c3fe07330 |
| 1122 共同祖先 | git merge-base 计算结果与作者发布记录一致 | ab1f3d49213c6da5f0911d0fe633263c86e14770 |
| ASI 插件 | [MFG-Unlocker v1.7.3](https://github.com/dashdogy/MFG-Unlocker/releases/tag/v1.7.3)，插件发布了 1.7.3，作者沿用 1.7.2 定制宿主 | 753953773d4925bece82f92f191d0747b9973105 |
| 本地交付 | source 目录，分支 local/1209-mfg，唯一父提交为官方 1209 | 76c7595e82c092f2dd2c31d56f01c68b6cc7b9b6 |

源站分支与标签分别核验。定制仓库默认 master 当时为 ee0dc449，最新已发布宿主的版本分支为 mfgunlocker-v1.7.2。官方 1122 至 1209 有 61 个提交。定制分支在 1122 上有 25 个提交，净变更涉及 63 个文件；相对于 1209，交付补丁涉及 58 个文件。9 个子模块的实际 HEAD 已与 1209 的 gitlink 逐一核对。提交列表、文件列表及子模块锁定值见 validation/fork-commits.txt、upstream-commits.txt、ported-files.txt 和 submodules.txt。1209-mfg.patch 是相对 1209 的完整二进制格式 Git diff，已在交付源码上通过反向应用检查。

## 定制移植清单

| 定制提交（短 SHA） | 处理和适用范围 |
|---|---|
| 610314c、8db2c9c、75dce68 | 保留 Vulkan → D3D12 的 XeFG 交换链、上采样输入、HUD 修正、设备/交换链重建。这是作者已标为弃用的兼容路径；包的默认输出是 DLSSG。 |
| 6280399、a3f493b | 非 Intel 固定刷新 V-Sync 的 XeLL pacing；DX11 包装器等待复制队列、先释放 FG 交换链引用，再销毁 XeFG 上下文。 |
| 039f056 | 自定义 NVNGX provider 加载/回退和 Vulkan FPS 限制计数，沿用 1209 的 provider 注册 ABI。 |
| d6c4270、314a8dd、6a8bde5、77325aa、492e39c | DLSSG 动态倍率、失败降档退避、Streamline 的最终标签、等待时间处理、目标 FPS 限制、菜单与配置。保留上游 Streamline 原生动态模式。 |
| 78f3feb、2b4a143、022a191、22bc6b4 | 同帧 XeFG 深度/速度首标签、XeLL 与 DLSSG 队列、游戏自己生成的帧和 AntiLag 2 帧类型。 |
| 34e5851、772bfbd | 对旧 interposer 的 GetDesc 能力、拒绝新插件的游戏做选择，保留游戏可用的 Streamline 插件和超分入口。 |
| cf4cbb1、07df8f6、f32a557 | Silver Palace 内核 hook、FSR2 Vulkan 设备、RDR2 延迟选择 Streamline API 已有官方实现。沿用 1209 的精细化选择和早期 provider 加载。 |
| d2e68f3、2d81435 | 保留 DX11 互操作的队列所有权、DLSSG 窗口零尺寸 resize 与 Vulkan overlay 设备丢失处理。最终 COM Release 和 Metro 设备 feature level 采用已进入上游的实现。 |
| 6b2a88a、bf8a4d2、7f382da | 保留 World War Z 的同族 Vulkan 队列、Crimson Desert 的 AMD/RTSS 处理、Miles Morales 设备丢失、Metro 的计时上下文及 Vulkan overlay 所有权修复。Dead Space 释放缓存、DRED 采用上游通用实现。 |

## 11 个冲突文件

| 文件 | 决定 |
|---|---|
| Util.cpp | DRED 已上游化，使用 1209 的实现。 |
| D3D12_Hooks.cpp | 保留 RunAgilityUpgradeOnce、上游串行化逻辑，以及 RDR2 延迟选择 API 时预加载自定义 provider 的逻辑。 |
| DLSSG_Common.cpp、DLSSG_Common.h | 保留 SetOptions 的成功返回值，加入窗口和动态计数计算；Streamline 接受后才更新已应用计数。 |
| DLSSG_Vk.cpp | 保留上游对手动倍率被拒绝时的重试、回退。自动调倍率期间保留用户配置的上限，避免把某一帧的动态决定写回。 |
| FG_Hooks.cpp | 保留显式释放模式、保留交换链的引用数和上游最终 Release 路径，叠加 resize 尺寸、DX11 类型化计时及 XeLL 标记。 |
| input_common.cpp、ll_xell.cpp | 合并 XeLL 对生成帧的计数和游戏呈现标记，保留 LatencyFlex 2、Reflex 和 FSR-FG 的新分支。 |
| menu_common.cpp | 动态和手动模式复用一个倍率控件，保留 Vulkan 自定义 provider 的实时手动更新。 |
| GameConfigs.cpp、Quirks.h | 保留 1209 的诛仙、Silver Palace、Metro、RDR2 配置；加入仍有独立作用的游戏特例，去掉被全局 DLSS 释放逻辑覆盖的 Dead Space 特例。 |

## 构建

本机 Visual Studio Build Tools 2026，MSBuild 18.12.2，MSVC 14.52.37025，使用原 OptiScaler.sln 的 Release|x64。原工程写的是 v143；本机安装的是 v145，通过 MSBuild 命令行选择。Windows SDK 的本机安装缺少头文件，改用工作区内微软 Microsoft.Windows.SDK.CPP 和 Microsoft.Windows.SDK.CPP.x64 10.0.26100.9457，SDK 目录版本 10.0.26100.0。源工程的工具集设置、优化和功能开关保留。

修复本机 UCRT 查找、PDB 服务通信和资源编译器临时目录后，MSBuild 返回 0。编译期间两个上游头文件的非 UTF-8 注释产生 C4828，链接保留 LNK4098 默认运行库警告。最终链接记录为 1 个警告、0 个错误。项目 post-build 复制 FidelityFX v1 许可证时目标子目录不存在，最终包从官方完整 1209 归档组装，已逐字节核对该许可证。构建命令见 validation/build.ps1，最终日志见 validation/build.log；首次全量编译记录见 validation/build-initial-link.log。

## 安装包来源

- 官方 1209 归档 SHA-256 为 717750ef1c23dba7ce973deb406a1722ac6a4c2a4391a08af010ae038c6145cb。官方包的 22 个文件全部存在，逐文件对照仅宿主 DLL、OptiScaler.ini 和 libxess_fg.dll 三项内容有变化。
- MFGUnlocker.asi 是作者 1.7.3 的原 DLL 改名，SHA-256 为 ae31d1d40ad47c017e7a61c94b40ee828475ebc544bf4a84711c70b7fa46db7c。
- XeFG 1.3.4.95 来自本机 ZenlessZoneZero Game 中 Intel 签名有效的 DLL，只读复制，SHA-256 为 752b1491350a29fb2850fa4d0d14f62d79980e0b3cd067d147bb2469c1ec3182。官方 1209 所附 XeFG 是 1.3.1.78。XeLL 1.3.2.10 来自官方 1209，其 SHA-256 为 d2030dcd694fda8f2ec7e044b13e6db8f0b56d4ba9113a5efad334e3f3ded8c7。
- 随附 NVIDIA Streamline 2.14.16 x64 的发布运行时与许可证，包含 DLSSG、DLSS 超分、光线重建和 Reflex 相关文件。SDK ZIP 的发布 SHA-256 为 32041e51db0cab709a271b72a352281b690c2abbd669a827809401a5dd23956b。未额外打包 DLSS 5 provider；上游原版插件内置的菜单项仍可出现。
- 预设 Upscaler → DLSSG → MFGUnlocker、启用 ASI 和动态倍率，InterpolationCount=3 对应最高 4X。Use as FPS limit 保留为可选项。DLSS 超分选择与 Tensor Core 使用插件/宿主的自动设置。原项目 GPL-3.0、插件 MIT/NOTICE 及运行时许可证随包保留。

## 验证结果

| 层级 | 实际结果 |
|---|---|
| 静态 PE 与依赖 | 包内所有 DLL/ASI 均为 AMD64、PE32+。宿主 968 个命名导出的名字、序号与官方 1209 全部相同，包括 NVSDK_NGX_VULKAN_RequiredExtensions。无新增直接 DLL 依赖；少一个 api-ms-win-core-debug-l1-1-0.dll 导入。延迟加载的 DXGI、D3D12、D3DCompiler_47、vulkan-1 与上游一致。使用 MSVCP140、MSVCP140_ATOMIC_WAIT、VCRUNTIME140、VCRUNTIME140_1 和系统 UCRT。见 validation/pe-verification.json、host-exports.txt、host-deps.txt。 |
| 插件接口 | 宿主及插件头文件分别通过 x64 编译，ABI 3、结构大小 264、RegisterProvider 偏移 256、DLSSG 类型值 5 相同。1.7.3 导出 InitializeASI 和 OptiPluginInit。XeFG 和 XeLL 的 24 和 17 个按名查找符号均存在。插件项目的 image 测试将实际 1.3.4.95 识别为 fg95。 |
| 真实宿主加载 | 独立 DXGI 程序从工作目录加载代理、创建工厂、枚举显卡并加载原 ASI。宿主注册 MFGUnlocker (dlssg)，插件日志报告 ngx_provider_registered 的 selected=true。Streamline 日志确认 sl.dlss_g 2.14.16 在 D3D12 上启动。 |
| 动态倍率与限帧 | 将插件仓库现有动态控制器测试的 include 指向本次编译的宿主头文件。动态倍率 61 项、动态上限 9 项通过。另以 30 FPS / 120 FPS 目标合成输入，两个控制器均走过 2X、3X、4X 并最终到达 4X。该检查覆盖算法；真实游戏帧时间和限帧精度未测。 |
| DX12 超分 | RTX 4060 Laptop 上使用最终签名的真实宿主，按交付预设选择到 DLSS。合成 1280×720 → 1920×1080 的初始化、创建 SuperSampling、Evaluate、GPU fence、释放及 Shutdown 均成功。日志确认创建了实际 DLSS 后端；未评价画质。见 validation/signed-sr.txt 和 signed-sr.log。 |
| 交换链 | 用实际宿主、插件和 Streamline 创建隐藏窗口。每轮创建 DX12 交换链、Present、从 640×480 改为 800×600、再次 Present、释放，共两轮。默认保留/复用路径通过，签名后再次通过。另以 PreserveSwapChain=false 通过两轮；日志确认 FreeOnLastRelease 及清除当前 FG 交换链。设备状态 S_OK。 |
| XeMFG Tensor Core | 用插件项目的 xess_cuda/provider_fixture.cpp 和其测试宿主运行实际 1.7.3 插件。只把 runner 所要求的旧版 XeFG 哈希换为交付版 1.3.4.95 的精确哈希。D3D12 开/关 Tensor 两次均通过，开启组在最后一个采样累计 864 次 CUDA 调度，关闭组 0 次；采样回退数 0，64 项输出哈希全相同。此测试独立于真实宿主加载测试。原始输出见 validation/provider-test/provider-result.txt。 |
| 最终包 | ZIP 共 46 个文件，完成 ZIP CRC 和全部文件 SHA-256 回读。独立 DLL、包内 DLL、签名后测试加载的代理为同一文件内容。逐文件清单见 validation/package-files.sha256。 |
| 游戏实测 | 未启动游戏或修改游戏目录。Vulkan 游戏、游戏特例、长时间稳定性、实际画质和整机帧率均未实测。 |

## 签名与交付识别

本地构建单独使用 RSA 3072 / SHA-256 Authenticode，自签身份为 OptiScaler 1209 MFG Local Build。证书指纹 DDCAAD4F8FC64046C8422A61335F7A6D0C977848，公钥证书 OptiScaler-Local.cer。使用随附证书在内存中建立独立信任链，验证 CMS 签名和 PE 映像摘要通过。系统默认策略报告根证书不受信任。系统信任库未修改，未加外部时间戳，未随包交付私钥。验证脚本及输出见 validation/verify-signature.ps1 和 signature.txt。

签名前 MSBuild 产物 SHA-256 为 680a8b0bd9e1063448bd815ef88d7a77d8f123bb9d5ea39dd324a6d91438e93f。签名后的独立 DLL 与安装包校验值以根目录 SHA256SUMS.txt 为准。源码在 source，工作树干净。此次构建仅保存在本机。
