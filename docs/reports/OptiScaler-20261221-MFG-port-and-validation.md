# OptiScaler 20261221 + MFG-Unlocker 1.8.0 移植与验证记录

2026-12-22 · Windows x64 Release · [发行包](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261221-mfg.1) · [构建与后续合并](../../BUILD-MFG.md)

本次将维护版升级到官方 1221，合入 MFG-Unlocker 1.8.0 的 Scene Feed 插件输入。原有 DLSSG 动态 2×–4×、目标限帧和兼容性改动继续保留。**Scene Feed 默认关闭。** 已完成 MSVC 编译、接口检查、签名版 D3D12 合成测试和一次《绝区零》DX12 会话观察。高负载下曾出现呈现超时，不能保证所有场景持续输出 4×。

## 源码与组件

| 用途 | 已核对的版本 | 提交 |
|---|---|---|
| 发行宿主 | [nightly-20261221-mfg.1](https://github.com/Rimliya/OptiScaler-MFG/tree/nightly-20261221-mfg.1) | [0cf4b794fac6d521fe1c08935bc3498408576b08](https://github.com/Rimliya/OptiScaler-MFG/commit/0cf4b794fac6d521fe1c08935bc3498408576b08) |
| 官方基线 | [OptiScaler nightly-20261221](https://github.com/optiscaler/OptiScaler-nightly/releases/tag/nightly-20261221) | [08d1e649d61a0445cf79b5b8ccb8b01b51961ea9](https://github.com/optiscaler/OptiScaler/commit/08d1e649d61a0445cf79b5b8ccb8b01b51961ea9) |
| 插件输入与宿主修复 | [dashdogy/OptiScaler mfgunlocker-v1.8.0](https://github.com/dashdogy/OptiScaler/releases/tag/mfgunlocker-v1.8.0) | [9267fa83af40f495892377677ed19f7dd9419c8e](https://github.com/dashdogy/OptiScaler/commit/9267fa83af40f495892377677ed19f7dd9419c8e) |
| ASI 插件 | [dashdogy/MFG-Unlocker v1.8.0](https://github.com/dashdogy/MFG-Unlocker/releases/tag/v1.8.0) | [cf1e9ab21b899e8365152fd182b8cf57a5447249](https://github.com/dashdogy/MFG-Unlocker/commit/cf1e9ab21b899e8365152fd182b8cf57a5447249) |
| 维护版起点 | [1209 移植记录](OptiScaler-20261209-MFG-port-and-validation.md) | [8c14fb1f](https://github.com/Rimliya/OptiScaler-MFG/commit/8c14fb1ff6c64bb2d4c384b79da8e83233bfee96) |

官方 1209 到 1221 的提交差集为 55 个。先以 [0d964f59](https://github.com/Rimliya/OptiScaler-MFG/commit/0d964f599d77945dc23c1ed9a6af292511d1ed91) 整合官方基线与定制宿主，再以 [376508ca](https://github.com/Rimliya/OptiScaler-MFG/commit/376508caeb7147880ce944e1195110827460b205) 合入维护分支，保留三方历史。随后修复 [Windows PowerShell 构建脚本目录解析](https://github.com/Rimliya/OptiScaler-MFG/commit/6483dcfc513ec83b25c0b97239bf8a25d79cf196) 和 Vulkan 导出序号。

- 合入 `dd29c0cf` 的插件帧生成输入、Streamline 模块角色处理及 `9267fa83` 的 ImGui DX12 纹理上传修复。
- 保留维护版的 XeMFG 替换路径、动态倍率、取整、目标限帧及游戏兼容性修复。`XeFG_DynamicCount`、`XeFG_DynamicCap`、`XeFG_DynamicMFG` 和 `FrameLimit.cpp` 与原维护版一致。
- 使用作者发布的 1.8.0 DLL 作为 ASI，再加入发行签名。沿用 Streamline 2.14.16、NVIDIA 310.9.16，配套 XeFG 1.3.4.95、XeLL 1.3.2.10、XeSS 与 XeSS DX11 2.0.2.68。未添加独立 DLSS 5 组件。
- 完整包保留原项目 GPL-3.0、MFG-Unlocker 的 MIT 许可和 NOTICE，以及随附运行库的许可文件。单独的 XESS 压缩包与完整包中的四个同名 DLL 内容一致。

## 14 个冲突文件的处理

| 文件 | 处理 |
|---|---|
| `Config.cpp`、`Config.h`、`State.h` | 同时保留 1221 的低延迟接口、插件输入配置，以及定制的 XeLL 节奏和帧率上限状态。 |
| `dllmain.cpp`、`Quirks.h` | 合并游戏兼容选项，沿用新版插件加载和配置顺序。 |
| `DLSSG_Common.h`、`DLSSG_Vk.cpp` | 合并动态倍率、队列并行与插帧后端切换状态。区分 Vulkan 自动调档与手动改档，保留失败恢复。 |
| `FG_Hooks.cpp`、`Vulkan_Hooks.cpp` | 保留 DX11 类型判定、资源引用周期、DX12 插件队列回调、Present 后通知和 Vulkan 重建标记。 |
| `Streamline_Hooks.cpp`、`Streamline_Inputs.cpp` | 保留 DLSS-G 模块角色判定、旧版 GetDesc 兼容、Vulkan 转 DX12 输出和原生 Vulkan 路径。 |
| `input_common.cpp`、`input_common.h` | 合并 XeLL 和 DLSSG 帧标记、等待时间记录以及新版队列创建通知。 |
| `CustomProviders.h` | 沿用 1.8.0 的 D3D12 和 Vulkan NGX 导出识别，接入 FG Input 类型。 |

## 构建与静态验证

使用仓库[构建脚本](../../tools/build-mfg-release.ps1)、Visual Studio 2026 Build Tools、MSVC 14.52.37025、v145、Windows SDK 10.0.26100.0，九个子模块固定到父仓库记录的提交。全量编译和最终增量编译均成功。上游注释有 C4828 编码告警，链接有来自静态运行库混用的 LNK4098 告警，未屏蔽。

- 宿主、ASI、XeFG 和 XeLL 均为 AMD64。宿主 968 项导出名称和序号与官方 1221 一致。最初有 53 项序号不同，去掉 Vulkan 查询的额外固定序号后恢复一致，保留新查询实现。按名称和序号 1015 均可查询扩展。
- 宿主有 69 项依赖，未发现新增依赖或 Debug CRT。插件有 871 项导出及 12 项依赖。签名前后导出和依赖一致。
- 双方 SDK 头文件分别编译，插件 ABI v3、接口表 264 字节、RegisterProvider 偏移 256 字节、DLSSG 类型 5、插件输入类型 7 均一致。

## 合成测试

RTX 4060 Laptop GPU，驱动 635.05。独立 D3D12 测试使用发布文件和隐藏窗口。正向插帧测试借助插件项目的进程内模拟焦点夹具。呈现次数来自宿主成功返回的 LocalPresent，仅能说明调用结果。

| 测试 | 结果 |
|---|---|
| 插件输入和动态算法 | Scene Feed 的 live_policy、opti_controls、game_inputs、camera_only、live_opti_warp 五组通过。动态算法覆盖 2×、3×、4×、倍率上限、取整、长帧保持与目标限帧。 |
| 签名版默认路径 | 默认 Scene Feed 关闭。DLSS 完成 1280×720 → 1920×1080 超分并通过 GPU 回读。动态 4× → 3× → 4×，140 个源帧、381 次插帧评估、521 次成功呈现。Tensor 调用 6,628 次，回退 0 次。 |
| 签名版 Scene Feed 与目标限帧 | 640×360 下识别反向深度，运动矢量通过 12 对图像检查。4× → 3× → 2×，160 个源帧、222 次插帧评估、382 次成功呈现。仅测试副本设置 30 FPS。3× 稳定段约 30.00 FPS，含调档的最后 209 次呈现约 27.79 FPS。 |
| 交换链 | Upscaler 和 Plugin 输入分别测试保留、释放交换链，四组共 8 轮创建及缩放、352 次 Present，设备状态正常。 |
| 插件 D3D12 对照 | 采用作者测试宿主，测试脚本固定 XeFG 1.3.4.95。Tensor 开关两轮的 64 份输出哈希一致，亦与签名前一致。 |

**高负载限制**　签名前的 1080p 压力测试中，140 个源帧和 390 次插帧评估只对应 468 次成功呈现，记录到 37 次 GPU fence 等待超时和 37 次跳帧。签名版复测时 GPU 起始负载较低，该轮没有超时或跳帧。两轮负载不同，不能归因于签名，也不能由倍率状态推断稳定输出。

## 游戏观察与范围

在《绝区零》一次 DX12 会话中，日志确认加载本次签名宿主、插件和 XeFG 1.3.4.95。DLSS 超分运行，Scene Feed 关闭。通过 DLSS-G 替换接口观察到 XeMFG 的 2×、3×、4× 批次。3× 稳定段的 1,200 个批次对应 2,400 次插帧评估。Tensor 调用持续增长，采样时回退为 0。

进入部分菜单时，宿主发出关闭帧生成的请求。一次暂停中的状态快照显示 DLSS 超分对象仍存在，但最近一秒未执行超分。重新开启后，两次首个 XeFG 批次就绪分别耗时约 106 和 129 毫秒。该时间从宿主重新开启算起，不代表从按键到画面恢复的总延迟。本版保留原有暂停和恢复逻辑。

未独立测量显示器实际显示帧数、画质或输入延迟。未验证 Vulkan 游戏、原生 NVIDIA 插帧的解锁倍率或长时间稳定性。单次会话不代表其他游戏的兼容性，也不构成反作弊兼容承诺。

## 签名与校验

宿主与 ASI 均由 `For_ZZZ_signature` 自签。CMS 签名、Authenticode 摘要及 DigiCert RFC 3161 时间戳核验通过。测试系统的 Windows 默认信任链检查未通过，原因是自签根不受信任。比较签名前后文件，差异限于 PE 校验和、证书目录与附加签名数据。

| 发行文件 | SHA-256 |
|---|---|
| 完整安装 ZIP | `cc9314a2bf17b5d19da26a20d7df82a4cacbe3efe168718ef5ec455a37f81884` |
| `OptiScaler.dll` | `20e6a14f075c273bc2038f13d156c597e89a21e1df429100d6552fb442077e6d` |
| `MFGUnlocker.asi` | `3f164e278574458c5da75d3a9758a01f79eaccf6eee225cd00fb207e004af988` |
| `XESS-runtime-win-x64.zip` | `7811a28eb256291acb1b08d2bbcc92cc4fec46bab587fde967c52d40cc78f6c6` |

完整安装包内的 47 个文件均通过 CRC 与 SHA-256 回读。独立宿主、插件与包内对应文件逐字节一致。签名前宿主的 SHA-256 为 `fb575d91aeeb854f61640ae74819216a9d2b88914af5b13cb0b260d763feb6a8`，插件原件为 `a47812c928da82cb759a4bb1da013d8a6cb3ccbbe75115b362f7b681f072f795`。
