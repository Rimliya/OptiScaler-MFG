[CmdletBinding()]
param([string]$SdkRoot, [string]$Output = "$PSScriptRoot\out")
$ErrorActionPreference = 'Stop'
$src = (Resolve-Path -LiteralPath "$PSScriptRoot\..\..").Path
if (!$SdkRoot) { $SdkRoot = "$src\..\sdk\10.0.26100.9457\microsoft.windows.sdk.cpp\c" }
$sdk = (Resolve-Path -LiteralPath $SdkRoot).Path
$vs = & 'C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe' -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$version = (Get-Content "$vs\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
$vc = "$vs\VC\Tools\MSVC\$version"
$kit = '10.0.26100.0'
$env:Path = "$vc\bin\Hostx64\x64;$sdk\bin\$kit\x64;$env:Path"
$env:INCLUDE = "$vc\include;$sdk\Include\$kit\ucrt;$sdk\Include\$kit\shared;$sdk\Include\$kit\um;$sdk\Include\$kit\winrt;$src\external\nvngx_dlss_sdk;$src\OptiScaler;$src\external\vulkan\include"
$env:LIB = "$vc\lib\x64;$sdk\Lib\$kit\ucrt\x64;$sdk\Lib\$kit\um\x64"
[void][IO.Directory]::CreateDirectory($Output)
Push-Location -LiteralPath $Output
try {
    & cl.exe /nologo /O2 /std:c++20 /EHsc /W4 /utf-8 /MD /DNOMINMAX /DWIN32_LEAN_AND_MEAN "$PSScriptRoot\probe.cpp" /Fe:XeMotionProbe.exe /link D3D12.lib DXGI.lib User32.lib /INCREMENTAL:NO
    if($LASTEXITCODE){ throw "Probe build failed: $LASTEXITCODE" }
} finally { Pop-Location }
