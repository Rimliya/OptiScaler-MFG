# D3D12 XeMFG motion input experiment

This is a local experiment for the OptiScaler 20261227 + MFG-Unlocker 1.8.2 host. The MFG plugin stays byte-identical.
For D3D12 NGX frame generation calls to the MFGUnlocker provider, the setting `XeMFGResampleMotion=true` in
`[NvngxFG]` enables an extra compute pass. The default is off. Vulkan, native DLSS-G and other providers keep their original paths.

The pass requires explicit valid input rectangles, display-sized RG16F or RG32F motion (including their typeless
counterparts), and a significantly smaller depth rectangle with matching aspect ratio to pixel rounding.
The shader takes the nearest motion sample at each depth pixel centre. The NGX scale changes by the per-axis ratio
of the two **active** extents. The original inputs stay unchanged. Any omitted motion scale defaults to 1 on
that axis. A zero pair follows the provider's convention. Invalid or unsupported inputs pass through.
An alignment difference of 31 pixels or less on either axis is left to the plugin. This is intentionally narrower
than the set of inputs a general remapper could handle.

One feature owns an immutable descriptor pair, a source copy, a destination texture, a root signature and a PSO.
The input copy avoids depending on whether the game permits an SRV on its texture. The shader uses the provider's
command list, restores COPY_DEST and passes the converted texture in a temporary NGX parameter view. As in the
underlying provider, batches for a feature must execute in order. Resized resources go to the existing deferred
release queue. The first conversion, size changes and the first skipped conversion are logged when logging is on.

## Reproduction

Use a new Windows PowerShell or PowerShell 7 session in the repository root with the nine Git submodules initialized.
Use the signed [1227 reference package](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.1)
unpacked into a separate directory, an NVIDIA RTX GPU and the v145 build tools. Run the following with your own paths.
The supplied script only uses synthetic textures and the copy of the reference runtime inside the output folder.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\build-mfg-release.ps1 -BuildToolsCache ..\sdk
pwsh -NoProfile -File .\tools\xemfg-motion\validate.ps1 -Package 'D:\Reference\OptiScaler-1227' -Output '..\motion-results'
```

The validation script verifies the shader against the repository's bundled FXC, builds the probe with MSVC and uses
the D3D12 NGX exports of the freshly built host. Use `-SdkRoot` if the Windows SDK headers and libraries are outside
the build script's cache. `off`, `off-ultra` and `off-dlss` deliberately require the original mismatch and real-frame
copies. The positive tests compare real D3D12 readbacks, check motion offsets, change sizes, pause and resume, cycle
features, and verify that the final 600-frame case has both NVIDIA DLSS SR and Intel XeFG running. Multiplier inputs
in this test are explicitly requested by the probe. No game, anti-cheat, swap chain pacing or visual acceptance
test is implied. MFG-Unlocker does not support games with anti-cheat.

See [NOTICE.md](NOTICE.md) for the sources and licence.
