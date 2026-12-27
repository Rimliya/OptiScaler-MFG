[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Package,
    [Parameter(Mandatory=$true)][string]$Output,
    [string]$SdkRoot,
    [string]$HostDll
)
$ErrorActionPreference = 'Stop'
$src = (Resolve-Path -LiteralPath "$PSScriptRoot\..\..").Path
if (!$HostDll) { $HostDll = "$src\x64\Release\OptiScaler.dll" }
$HostDll = (Resolve-Path -LiteralPath $HostDll).Path
$Package = (Resolve-Path -LiteralPath $Package).Path
$plugin = "$Package\OptiScaler\plugins\MFGUnlocker.asi"
if ((Get-FileHash -LiteralPath $plugin).Hash -ne '0bcb33e6fd2a6f415b38f31a6e98498fcd452a8bfe2ef407fbb4066c099641f1') {
    throw 'Use the extracted Rimliya 20261227 signed release as the reference package.'
}
if (Test-Path -LiteralPath $Output) { throw 'Choose a fresh output folder.' }
$root = (New-Item -Path $Output -ItemType Directory).FullName
$run = (New-Item -Path "$root\run" -ItemType Directory).FullName
& "$PSScriptRoot\build.ps1" -SdkRoot $SdkRoot -Output "$root\bin"
$exe = "$root\bin\XeMotionProbe.exe"
$hlsl = "$src\OptiScaler\shaders\xemfg_motion\XeMfgMotion.hlsl"
$header = "$src\OptiScaler\shaders\xemfg_motion\XeMfgMotion_Shader.h"
& "$src\OptiScaler\shaders\shader_tools\fxc.exe" /nologo /T cs_5_0 /E CSMain /O3 /Qstrip_reflect /Qstrip_debug /Fo "$root\shader.cso" $hlsl
if ($LASTEXITCODE) { throw 'Shader compile failed' }
$embedded = [byte[]]([regex]::Matches([IO.File]::ReadAllText($header),'0x[0-9a-fA-F]{2}') | ForEach-Object { [Convert]::ToByte($_.Value.Substring(2),16) })
if ([Convert]::ToBase64String($embedded) -ne [Convert]::ToBase64String([IO.File]::ReadAllBytes("$root\shader.cso"))) {
    throw 'Recompiled shader and embedded bytes differ'
}
foreach ($test in 'pixel','compute','warp','timing') {
    & $exe $test *> "$root\$test.log"
    if ($LASTEXITCODE) { throw "Probe $test failed. See $root\$test.log" }
    Get-Content -LiteralPath "$root\$test.log" | Select-Object -Last 1
}
Copy-Item -LiteralPath "$Package\OptiScaler" -Destination $run -Recurse
Copy-Item -LiteralPath "$run\OptiScaler\streamline\nvngx_dlss.dll" -Destination $run
Copy-Item -LiteralPath $HostDll -Destination "$run\OptiScaler.dll"
Copy-Item -LiteralPath $exe -Destination $run
$ini = [IO.File]::ReadAllText("$Package\OptiScaler.ini")
if ($ini -notmatch '(?m)^XeMFGResampleMotion=') {
    $ini = $ini -replace '(?m)^MakeDepthCopy=',("XeMFGResampleMotion=auto"+[Environment]::NewLine+'MakeDepthCopy=')
}
foreach ($key in @('Dx12Upscaler=dlss','FGInput=NvngxFG','FGOutput=auto','FGNvngxReplacement=MFGUnlocker',
                   'CheckForUpdate=false','LogToFile=true','LogLevel=1','OverlayMenu=false','MakeDepthCopy=false')) {
    $name = ($key -split '=')[0]
    $ini = $ini -replace "(?m)^$name=[^\r\n]*", $key
}
$state = $env:LOCALAPPDATA
Push-Location -LiteralPath $run
try {
    $env:LOCALAPPDATA = (New-Item -ItemType Directory -Path "$root\test-profile").FullName
    foreach ($mode in 'off','off-ultra','quality','ultra','normalized','matched','switch','off-dlss','dlss') {
        $enable = !$mode.StartsWith('off')
        $frames = if (!$enable) {3} elseif ($mode -eq 'dlss') {600} else {9}
        $text = $ini -replace '(?m)^XeMFGResampleMotion=[^\r\n]*',('XeMFGResampleMotion='+$enable.ToString().ToLowerInvariant())
        [IO.File]::WriteAllText("$run\OptiScaler.ini",$text,[Text.UTF8Encoding]::new($false))
        $logs = (New-Item -ItemType Directory -Path "$root\$mode").FullName
        & "$run\XeMotionProbe.exe" $mode $frames *> "$logs\probe.log"
        $code = $LASTEXITCODE
        Copy-Item -LiteralPath "$run\OptiScaler.log" -Destination $logs
        $file = Get-ChildItem -LiteralPath "$run\MFG-Unlocker" -Filter '*.log' -File | Where-Object { $_.Name -notmatch 'previous' } | Sort-Object LastWriteTime -Descending | Select-Object -First 1
        Copy-Item -LiteralPath $file.FullName -Destination "$logs\plugin.log"
        $probe = Get-Content -LiteralPath "$logs\probe.log" -Raw
        $opti = Get-Content -LiteralPath "$logs\OptiScaler.log" -Raw
        $mfg = Get-Content -LiteralPath "$logs\plugin.log" -Raw
        if ($code -ne 0 -or !$probe.Contains("HOST_TEST_OK mode=$mode")) { throw "Failed $mode, see $logs" }
        if ($opti -notmatch 'Nvngx FG provider MFGUnlocker loaded' -or $mfg -notmatch '"xefg":"fg95"') { throw "Missing XeMFG $mode" }
        if ($mode -match 'dlss' -and ($opti -notmatch 'DLSSFeatureDx12::InitDLSS _CreateFeature result: NVSDK_NGX_Result_Success' -or $opti -match 'falling back to|_EvaluateFeature result: [A-F]')) {
            throw "DLSS was not verified for $mode"
        }
        if (!$enable) {
            $depth = if ($mode -eq 'off-ultra') {'1920x1080'} else {'1708x960'}
            if (!$mfg.Contains("depth_motion_size_"+$depth+"_2560x1440") -or !$probe.Contains('accepted=0 rejected=3')) { throw "Control mismatch $mode" }
        } else {
            if ($mfg -match 'd3d12_provider_(batch_failed|output_failed|output_refused)|"cuda_fallbacks":[1-9]|"failures":[1-9]' -or $mfg -notmatch '"cuda_launches":[1-9]') { throw "Provider fault $mode" }
            if ($mode -eq 'matched') {
                if ($opti -match 'XeMFG motion ' -or $mfg -notmatch '"extent":\[1512,840\]') { throw 'Matched path was not preserved' }
            } elseif ($opti -notmatch 'XeMFG motion 2560x1440 ->') { throw "No conversion $mode" }
            if ($mode -eq 'dlss' -and ($mfg -notmatch '"batches":600,"count"' -or $probe -notmatch 'accepted=1197 rejected=0')) { throw 'Long run incomplete' }
        }
        Write-Output "PASS $mode"
    }
} finally {
    $env:LOCALAPPDATA = $state
    Pop-Location
}
Get-FileHash -LiteralPath $HostDll,$plugin,$exe,"$root\shader.cso" | Select-Object Hash,Path
