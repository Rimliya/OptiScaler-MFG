# OptiScaler 20261227 + MFG-Unlocker 1.8.2 移植与验证报告

[Release](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.1) · [Windows x64 完整签名包](https://github.com/Rimliya/OptiScaler-MFG/releases/download/nightly-20261227-mfg.1/OptiScaler-20261227-MFG-1.8.2-win-x64-user-signed.zip) · [SHA-256](https://github.com/Rimliya/OptiScaler-MFG/releases/download/nightly-20261227-mfg.1/OptiScaler-20261227-MFG-1.8.2-win-x64-user-signed.sha256.txt) · [构建与后续更新](../../BUILD-MFG.md)

2026-12-27。此报告只覆盖 Rimliya 维护版。签名包在 RTX 4060 Laptop GPU 的 D3D12 隔离测试中完成 2,340 次应用呈现。启用动态倍率时记录到 4× → 3× → 4×。设定 120 FPS 上限时，末段呈现频率为 119.934 次/秒。测试没有覆盖真实游戏。

## 版本与来源

| 项目 | 对应源码 | 采用方式 |
| --- | --- | --- |
| [官方 Nightly 20261227](https://github.com/optiscaler/OptiScaler-nightly/releases/tag/nightly-20261227) | [7e008081](https://github.com/optiscaler/OptiScaler/commit/7e008081f3d4d6f35cb3060774251469ffc88472) | 通过下列定制宿主的完整上游历史纳入 |
| [dashdogy 的 1.8.2 宿主](https://github.com/dashdogy/OptiScaler/releases/tag/mfgunlocker-v1.8.2) | [68c3df81](https://github.com/dashdogy/OptiScaler/commit/68c3df81ffedb8540bbc702591ffe7f487fa8af0) | 基于上述官方提交的 17 个提交，源树与发布清单一致 |
| [MFG-Unlocker 1.8.2](https://github.com/dashdogy/MFG-Unlocker/releases/tag/v1.8.2) | [1f02ce2b](https://github.com/dashdogy/MFG-Unlocker/commit/1f02ce2b23b32855deae0174b1b5995e3531b483) | 使用该版本发行插件，签名后按 MFGUnlocker.asi 加载 |
| 维护版 1222 主线 | [4ac8c5b7](https://github.com/Rimliya/OptiScaler-MFG/commit/4ac8c5b759240fc18d918a7ca84cffbab2d3a1a0) | 保留维护版动态控制和兼容性改动 |
| [维护版发行标签](https://github.com/Rimliya/OptiScaler-MFG/tree/nightly-20261227-mfg.1) | [a9d2904a7c808c409fbde622fea83477834569ee](https://github.com/Rimliya/OptiScaler-MFG/commit/a9d2904a7c808c409fbde622fea83477834569ee) | 实际构建提交，父提交依次为 4ac8c5b7 和 68c3df81 |

宿主版本为 `10.0.1-dev (a9d2904a) (20261227_191354)`。标签指向实际构建提交，README、构建说明和本报告由后续文档提交维护。安装目录下的 `Licenses/OptiScaler-SOURCE.txt` 记录签名前的提交和哈希。要取得对应源码，请使用该标签并初始化九个子模块。

## 移植清单与冲突处理

共处理 19 个冲突文件。解析后的代码通过 Git 差异及冲突标记检查。

| 文件或子系统 | 处理结果 |
| --- | --- |
| Config.cpp、Config.h、menu_common.cpp、dllmain.cpp | 保留 DLSSG 动态倍率、取整和限帧设置，合入官方全屏菜单检测及 1.8.2 的实时切换初始化、状态显示和重启判断。维护版预设 LiveSwitching=false，保留启用入口。 |
| IFGFeature.h、DLSSG_Common.cpp、XeFG_Dx12.cpp、XeFG_DynamicCount.h | 同时处理游戏相机常量、显存记录、V-Sync 下探和 DLSSG 睡眠时间估计。保留 2×–4× 动态控制及目标限帧。与 Streamline 的 Force Dynamic MFG 分开处理。 |
| D3D11_Hooks.cpp、DxgiFactory_Hooks.cpp、DxgiFactory_WrappedCalls.cpp、FG_Hooks.cpp | 采用新工厂包装检测和互操作判断。DX11/DX12 计时放在游戏线程，常规 D3D12 沿用多实例计时。保留零尺寸 ResizeBuffers 兼容及 XeLL 呈现前后标记。 |
| Streamline_Hooks.cpp、Streamline_Inputs.cpp | 保留旧 interposer 的 GetDesc 能力检查、XeFG 资源标签及切换时对输出为空的处理。未增加 DLSS 5 宿主接入。 |
| ll_xell.cpp、ll_xell.h | 保留队列生命周期、帧生成报告和延迟提交标记。两条休眠路径都在唤醒后处理延迟的 RENDERSUBMIT_START。 |
| Vulkan_Hooks.cpp、NVNGX_DLSS_Vk.cpp、rc_offset_Shader_Vk.h | 保留 Vulkan/DX12 互操作和两条 UpscaleEnd 路径。DXGI 与互操作交换链已限帧时避免二次等待。复制着色器头只有空行差异，使用新版。同步恢复官方 Source.def 的 Vulkan NGX 导出顺序。 |

## 编译和接口

- 使用原解决方案和 `tools/build-mfg-release.ps1`，Visual Studio 2026 Build Tools、MSBuild 18.12.2、MSVC 14.52.37025、v145、Windows SDK 10.0.26100.0。SDK NuGet 版本 10.0.26100.9457，SHA-256 核验通过。
- Release x64 构建退出码 0，未签名宿主 30,128,128 字节。C4828 一次，位于 Advapi32_Hooks.h 的字符编码。LNK4098 一次，涉及 LIBCMT 默认库冲突。未屏蔽警告。
- 完整包共 47 个文件，25 个 DLL/ASI 均为 x64 PE32+。宿主 968 个命名导出及序号与官方 Nightly 一致，含序号 1015 的 NVSDK_NGX_VULKAN_RequiredExtensions。
- 宿主有 68 项直接依赖和 4 项延迟加载依赖，使用 MSVCP140、MSVCP140_ATOMIC_WAIT、VCRUNTIME140 和 VCRUNTIME140_1。未发现 Debug 运行库。签名后导出和依赖不变。
- 插件 SDK v3 头文件与插件侧声明逐行核对一致，忽略四行来源注释。ASI 导出 OptiPluginInit 和 MfgXeMFGProviderGetApi。运行日志记录 MFGUnlocker 注册 dlssg 与 fg_input 两种提供程序。
- 包内版本为 Streamline 2.14.16、DLSS 310.9.16、XeSS 与 XeSS DX11 2.0.2.68、XeFG 1.3.4.95、XeLL 1.3.2.10。独立 XESS 包的四个 DLL 与完整包逐一匹配。保留 GPL-3.0 和插件及第三方许可。

## 签名与完整性

宿主和插件由维护者使用 SignPath 的 `For_ZZZ_signature` 自签名证书签署，证书指纹为 `5627249EDC5AC80C3137E4E55E1D6C494DC22B43`。SHA-256 与签名服务的输入、输出记录一致。CMS 签名、PE 映像摘要、RFC 3161 绑定和 DigiCert 时间戳链在线吊销检查通过。排除签名涉及的校验和、安全目录和证书表后，两个文件分别与原件逐字节一致。

**Windows 默认不信任此自签根。** SignTool `verify /pa /all /v` 对两份文件均返回 1，原因是代码签名证书链止于未受信任的根。DigiCert 为时间戳签发方。安装包不更改系统信任设置。

| 文件 | SHA-256 |
| --- | --- |
| 签名前宿主 | `75d6c872e0b408e3cf1ae0be5fc85414a6b90ba0b492ae373bf92812bce3ac37` |
| 签名后宿主 | `ec1f0d6d646a6b5c30b1191d12e179b6770ce1678acfb24686a2444ebb182b3b` |
| 签名前插件 | `b61d7f8441a369b2b2c795b73ed4a17d2ca379ed26ab48f45bd31c50a442089a` |
| 签名后插件 | `0bcb33e6fd2a6f415b38f31a6e98498fcd452a8bfe2ef407fbb4066c099641f1` |
| 完整签名 ZIP | `1587ff395691df6ddef54a7e43474451d84f4220f1d751dce8b75f7b078a5eab` |

## 验证结果

用 1.8.2 的测试程序和本次编译所用控制器头文件执行 73 项动态倍率、9 项限帧检查，全部通过。Scene Feed 的 live policy、Opti 控件、游戏输入、camera only、Vulkan observer、D3D12 bindings、Unity URP、mip bias、Live Opti WARP 共 9 组通过。单独编译 Unity 测试时补链 User32.lib。

以下各轮使用最终签名 ZIP 的独立解压副本。核验 47 项哈希后，宿主在隐藏窗口以 dxgi.dll 加载，使用上游测试框架的进程内焦点模拟。诊断副本单独开启日志并禁用更新检查。默认输入为 OptiFG (Upscaler)，输出为 DLSSG，替换提供程序为 MFGUnlocker。

| 签名包测试 | 成功的应用 Present | 结果 |
| --- | ---: | --- |
| 双 DLSS 实例 | 220/220 | 主输出 1440×900、副输出 960×540。中途释放副实例后主实例继续工作，GPU 读回前后哈希不同。XeFG fg95 记录到每批 3 张插入帧，Tensor Core 调用 9,464 次。 |
| 120 FPS 限帧 | 740/740 | 开启 Use as FPS limit，4× → 3× → 2×。末段 600 个 LocalPresent 间隔折算为 119.934 次/秒。 |
| 动态变负载 | 1,140/1,140 | 关闭限帧，目标 160 FPS。控制器记录 4× → 3× → 4×，对应的插入帧数为 3 → 2 → 3。 |
| 交换链 | 240/240 | 无超分输入时完成两轮创建、ResizeBuffers、释放与重建。 |

四轮均返回 S_OK，设备移除原因为 0。帧生成测试均有 XeFG 1.3.4.95 就绪、批次和 Tensor Core 记录，采样未见 CUDA 回退或批次失败。启动阶段有对 EXE 同级库和可选组件的探测警告，实际 NGX 由驱动加载。另在未签名维护版中验证了 LiveSwitching=true 启动和双实例运行。

上述频率取自呈现日志，无法据此确定显示器物理扫描率或每一帧的实际倍率。未验证真实游戏、游戏菜单、运行时跨输出切换、完整 Vulkan 游戏路径、原生 NVIDIA 高倍率解锁、其他 GPU 或干净系统。
