# D3D12 XeMFG motion resampling

This option is part of the OptiScaler 20261227 R2 host. The MFG-Unlocker 1.8.2 plugin stays byte-identical.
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

## In the overlay

With MFGUnlocker active as a D3D12 DLSS-G provider, open **Frame Gen** and choose **XeMFG Motion Resampling**.
Each feature takes the setting at the start of the next frame set, so a toggle never splits a set of generated frames.
Use **Save Settings** to keep your choice. The option does not change DLSS quality, the multiplier or the FPS cap.

- **Active** shows the motion input and depth target sizes after a successful call with the adapted texture.
- **Not needed** indicates equal input dimensions. **Skipped** gives the reason for passing the original inputs.
- **XeMFG evaluation failed** indicates that the provider rejected an adapted evaluation.
- **Frame generation paused** reflects disabled interpolation. **Waiting for XeMFG frames** appears before the first
  observation or after 500 ms without a new one. Releasing a feature drops its status.

This is the resampler's state. Use separate frame-generation and presentation counters to check the actual multiplier.

## Reproduction

Use a new Windows PowerShell or PowerShell 7 session in the repository root with the nine Git submodules initialized.
Use the signed [1227 R2 package](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.2)
or the [original 1227 package](https://github.com/Rimliya/OptiScaler-MFG/releases/tag/nightly-20261227-mfg.1)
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
features, check the menu status and expiration, toggle mid-batch in both directions, and verify that the final
600-frame case has both NVIDIA DLSS SR and Intel XeFG running. Multiplier inputs
in this test are explicitly requested by the probe. No game, anti-cheat, swap chain pacing or visual acceptance
test is implied. MFG-Unlocker does not support games with anti-cheat.

See [NOTICE.md](NOTICE.md) for the sources and licence.
