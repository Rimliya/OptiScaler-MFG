# OptiScaler Nightly 20261227 + MFG-Unlocker 1.8.2 R2 移植与验证

R2 为 D3D12 的 XeMFG 增加可选运动矢量重采样和实时状态。适用情形是游戏提供显示尺寸的运动矢量，同时提供较小的渲染尺寸深度。新安装默认关闭。已有 `[NvngxFG] XeMFGResampleMotion=true` 的配置继续生效。

[下载 R2](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.2) · [构建步骤](../../BUILD-MFG.md) · [复测脚本和适用条件](../../tools/xemfg-motion/README.md) · [1227 首版移植记录](OptiScaler-20261227-MFG-port-and-validation.md)

## 使用与状态判读

在 D3D12 下选择 MFGUnlocker 作为 NVNGX 帧生成替换，打开 **Frame Gen → XeMFG Motion Resampling**。开关在下一组基础帧的首个插帧请求生效。需要跨次启动保留时点 **Save Settings**。关闭开关后不显示附加状态。

| 菜单显示 | 含义 |
| --- | --- |
| `Active  2560x1440 -> 1707x960` | 最近一次 XeMFG 调用成功接收了转换后的运动矢量。数字依次为运动矢量输入和深度目标的有效尺寸。 |
| `Not needed` | 两个有效区域尺寸一致，直接使用原输入。 |
| `Skipped` | 其后显示跳过原因，如缺少尺寸、纹理格式不支持或宽高比不匹配。仍将原输入交给插件。 |
| `XeMFG evaluation failed` | 插件拒绝了这次转换后的输入。 |
| `Frame generation paused` | 收到暂停插帧的请求。 |
| `Waiting for XeMFG frames` | 尚未观察到有效调用，或最近一次状态已超过 500 毫秒。 |

`Active` 反映输入处理。实际倍率、呈现节奏和画面质量需要分别核对。开关不改变 DLSS 超分比例，也不修正错误的运动方向、遮挡或 UI 数据。

## 变更与合并

| 来源 | 对应提交或记录 |
| --- | --- |
| 官方 Nightly 20261227 | [7e008081](https://github.com/optiscaler/OptiScaler/commit/7e008081f3d4d6f35cb3060774251469ffc88472) |
| dashdogy 1.8.2 宿主 | [68c3df81](https://github.com/dashdogy/OptiScaler/commit/68c3df81ffedb8540bbc702591ffe7f487fa8af0) |
| MFG-Unlocker 1.8.2 插件 | [1f02ce2b](https://github.com/dashdogy/MFG-Unlocker/commit/1f02ce2b23b32855deae0174b1b5995e3531b483)，保持与维护版 1227 首版签名 ASI 逐字节一致 |
| 维护版 1227 首版 | [a9d2904a](https://github.com/Rimliya/OptiScaler-MFG/commit/a9d2904a7c808c409fbde622fea83477834569ee) |
| 重采样与联测 | [aa4b88f8](https://github.com/Rimliya/OptiScaler-MFG/commit/aa4b88f8db04e798ca53cbb0ac321e7e00e28674) |
| 维护分支合并 | [5585f913](https://github.com/Rimliya/OptiScaler-MFG/commit/5585f913452a606e25005d2e94c04244926676a7)，合并时未出现文件冲突 |
| R2 编译源码与标签 | [6cc17131](https://github.com/Rimliya/OptiScaler-MFG/commit/6cc171311d253df57124fbe8ef39c8f7daa7aa04)，`nightly-20261227-mfg.2` |

1. **输入转换**。参考插件的 [Vulkan 采样与缩放约定](../../tools/xemfg-motion/NOTICE.md)，在宿主 D3D12 NVNGX 调用中仅对 MFGUnlocker 处理。要求显式有效区域、显示尺寸的 RG16F 或 RG32F 运动矢量（含对应 typeless 格式）及宽高比相符的较低分辨率深度。任一轴相差不足 32 像素时保留原输入。
2. **纹理和参数**。按深度像素中心取最近的运动样本，分别按有效宽高比例换算 NGX 缩放量。临时参数视图只覆盖本次必要字段。使用原命令列表，按特性保存私有纹理和描述符。同组多个插帧请求共享结果，尺寸变化时沿用延迟释放队列。
3. **菜单与生命周期**。渲染端在调用后发布状态快照。菜单只读当前提供方的存活特性，不持有 GPU 资源。暂停、超时和释放后不沿用绿色成功状态。切换开关不拆分正在执行的插帧组。
4. **保留项**。延续动态 2×–4×、Use as FPS limit、Tensor Core 路径和独立 DLSS 超分。Scene Feed 和 LiveSwitching 默认关闭。未更改 Streamline、插件 ABI、交换链代码、原生 DLSS-G 或 Vulkan 处理逻辑。重采样及预编译着色器已编入宿主，无需另装文件。

## 构建与检查

- Windows x64 Release，Visual Studio 2026、MSVC v145（14.52.37025）、Windows SDK 10.0.26100.0。运行仓库 `tools/build-mfg-release.ps1`，产物版本 `10.0.1-dev (6cc17131) (20261227_232113)`。全量构建见既有 C4828 编码警告和 LNK4098 运行库警告。最终链接仍有 LNK4098，未强制忽略默认库。
- 宿主为 AMD64 PE32+，与维护版首版的 968 个命名导出及序号、68 项直接依赖和 4 项延迟依赖一致。运行库包括 MSVCP140、MSVCP140_ATOMIC_WAIT、VCRUNTIME140、VCRUNTIME140_1。延迟加载 D3D12、DXGI、D3DCOMPILER_47 和 Vulkan。
- 发行包基于经校验的首版 ZIP。替换宿主、更新 INI 和两份说明，增加重采样的 MIT 来源声明。保留原许可证、插件、运行库和字体预设。解压校验共 48 个文件，25 个 DLL/ASI 都是 x64。没有测试程序、个人路径配置、外置字体或游戏日志。独立附件与包内对应文件逐字节一致。
- 宿主和插件通过 SignPath 使用维护者自签名证书。校验了 CMS、Authenticode 映像摘要、签名前原文件和 DigiCert RFC 3161 时间戳。Windows 默认不信任该自签根，不更改系统信任设置。
- 维护分支既有 [clang-format 检查失败](https://github.com/Rimliya/OptiScaler-MFG/actions/runs/52104768231)。用 clang-format 22 逐行对比本次涉及的 C++ 文件，原有 11 处提示均位于未改动代码，未发现新增格式提示。

## 验证结果与范围

| 测试 | 结果 |
| --- | --- |
| 重采样着色器 | 仓库 FXC 重编字节与嵌入版本一致。RTX 4060 Laptop GPU 的 Direct、Compute 队列及 WARP 分别对比 7,399,200 个采样点，每轮合计 22,197,600 个，错误为 0。 |
| 菜单 | 用独立 ImGui 测试调用实际绘制函数，模拟点击开关。宽度 540 和 260 下六种状态、换行和勾选均通过。测试替代了配置和状态源，未操作游戏窗口。 |
| 运行状态与切换 | 探针覆盖状态超时、同组开关的两个方向、尺寸变化、直通和重新创建。两次生命周期合计 100 次调用，其中 10 次暂停，真实帧复制错误 0。 |
| 关闭对照 | `off`、`off-ultra`、`off-dlss` 三组分别按预期拒绝 3 次尺寸不匹配的请求。相同尺寸测试保持直通。 |
| 开启对照 | `quality`、`ultra`、`normalized` 和 `switch` 均通过。DLSS 输入 1707×960、输出 2560×1440，运动矢量按深度的有效区域重采样到 1707×960，未误用对齐后的 1708 像素宽。 |
| DLSS + XeMFG | 签名前与发行 ZIP 解压后的签名版各完成 600 帧。每次 1,197 个调用全部成功，插件均记录 600 个批次、0 次失败和 0 次 CUDA 回退。 测试程序主动请求 2×、3×、4×，剔除初始化帧后抽查 17 个输出。合成场景测得的位移与预期相差最多 1 像素。 |
| 动态倍率与限帧 | 用 MFG-Unlocker 1.8.2 测试源和本次宿主控制器头文件进行仿真。动态倍率 73 项、限帧 9 项全部通过。测试 EXE 单独生成，未参与宿主链接或打包。 |
| Scene Feed | live policy、Opti controls、game inputs、camera only、Vulkan observer、D3D12 bindings、Unity URP、mip bias 和 Live Opti WARP 共 9 组通过。 |

联合测试以独立 D3D12 程序、合成输入和 NVNGX 入口运行，使用实际 NVIDIA DLSS SR、MFG-Unlocker 和 Intel XeFG。验证脚本在输出目录内覆写测试用配置。标签中的脚本以首版 ZIP 为参考，维护分支另行兼容带有重采样键的 R2 配置。后续文档和测试脚本调整不参与 DLL 编译。

早期 `aa4b88f8` 实验版曾在实际游戏中记录到 2560×1440 → 1707×960 和 XeMFG 2×、3×。**本次 R2 签名版未在真实游戏中验收。** 以上结果不代表默认输入路径下的游戏帧率、实际屏幕呈现、游戏中的自动倍率、延迟、画质或所有游戏兼容性。

## SHA-256

| 文件 | SHA-256 |
| --- | --- |
| 编译原件 OptiScaler.dll | `d9a354b8b9e6e79ebf40cb34e58bc97a57da9dd802a6d7d8abc384b025c165fd` |
| 发行版 OptiScaler.dll | `dc68909f41435b8955db9a4571fe57aa6f0529d7c1177e14e26e5c376488db21` |
| 发行版 MFGUnlocker.asi | `0bcb33e6fd2a6f415b38f31a6e98498fcd452a8bfe2ef407fbb4066c099641f1` |
| 完整安装包 | `7279e6b033dd0283693b94d08e83089a22172d619f66fabc10e1dd944225c101` |
| XESS-runtime-win-x64.zip | `7811a28eb256291acb1b08d2bbcc92cc4fec46bab587fde967c52d40cc78f6c6` |

[下载 SHA-256 文件](https://github.com/Rimliya/OptiScaler-MFG/releases/download/nightly-20261227-mfg.2/OptiScaler-20261227-MFG-1.8.2-R2-win-x64-user-signed.sha256.txt) · [对应源码差异](https://github.com/Rimliya/OptiScaler-MFG/compare/nightly-20261227-mfg.1...nightly-20261227-mfg.2)
