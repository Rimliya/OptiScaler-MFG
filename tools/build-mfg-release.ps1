# Run in a new PowerShell process. The original solution and pinned git submodules provide all project sources.
[CmdletBinding()]
param(
    [string]$SourceDir,
    [string]$BuildToolsCache = (Join-Path ([IO.Path]::GetTempPath()) 'OptiScaler-MFG-SDK')
)
$ErrorActionPreference = 'Stop'
if (!$SourceDir) { $SourceDir = Split-Path -Parent $PSScriptRoot }
$src = (Resolve-Path -LiteralPath $SourceDir).Path
$solution = Join-Path $src 'OptiScaler.sln'
if (!(Test-Path -LiteralPath $solution)) { throw "Missing $solution" }
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -version '[18.0,19.0)' -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio 2026 C++ x64 Build Tools (v145).' }
$msbuild = Join-Path $vs 'MSBuild\Current\Bin\amd64\MSBuild.exe'
$vcver = (Get-Content -LiteralPath "$vs\VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt" -Raw).Trim()
$vcbin = "$vs\VC\Tools\MSVC\$vcver\bin\Hostx64\x64"
$version = '10.0.26100.9457'
$kit = '10.0.26100.0'
$cache = [IO.Directory]::CreateDirectory((Join-Path $BuildToolsCache $version)).FullName
$packages = @{
    'microsoft.windows.sdk.cpp' = '1C8B332ABBA402808880DDBA4D70E663F834DED44CF4771A2C191E9485E7CDCD'
    'microsoft.windows.sdk.cpp.x64' = '52BD17C63D3B6D268F385C358F34D0EB595B9C1DEB3273855ABD2EC5C095D132'
}
$sdk = "$cache\microsoft.windows.sdk.cpp\c\"
if (!(Test-Path -LiteralPath "$cache\sdk-ready.txt")) {
    foreach ($id in $packages.Keys) {
        $archive = "$cache\$id.nupkg"
        if (!(Test-Path -LiteralPath $archive) -or (Get-FileHash -LiteralPath $archive).Hash -ne $packages[$id]) {
            & curl.exe -fLsS --retry 3 -o $archive "https://api.nuget.org/v3-flatcontainer/$id/$version/$id.$version.nupkg"
            if ($LASTEXITCODE -ne 0) { throw "Could not fetch $id" }
        }
        if ((Get-FileHash -LiteralPath $archive).Hash -ne $packages[$id]) { throw "SDK digest mismatch for $id" }
        [void][IO.Directory]::CreateDirectory("$cache\$id")
        & tar.exe -xf $archive -C "$cache\$id"
        if ($LASTEXITCODE -ne 0) { throw "Could not extract $id" }
    }
    foreach ($kind in 'um','ucrt') {
        $dest = [IO.Directory]::CreateDirectory("$($sdk)Lib\$kit\$kind").FullName
        Copy-Item -Path "$cache\microsoft.windows.sdk.cpp.x64\c\$kind\*" -Destination $dest -Recurse -Force
    }
    Set-Content -LiteralPath "$cache\sdk-ready.txt" -Value $version
}
$tmp = [IO.Directory]::CreateDirectory("$cache\tmp").FullName
$env:TMP = $tmp
$env:TEMP = $tmp
$env:Path = "$($sdk)bin\$kit\x64;$vcbin;$env:Path"
$env:CL = "/utf-8 /MP8 /I`"$($sdk)Include\$kit\ucrt`""
$env:LINK = "/LIBPATH:`"$($sdk)Lib\$kit\ucrt\x64`""
Push-Location -LiteralPath $src
try {
    # The original post-build event moves the DLL and copies a partial distribution. Here the output is the unsigned DLL.
    & $msbuild $solution /m:2 /nr:false /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v145 /p:PreferredToolArchitecture=x64 "/p:WindowsTargetPlatformVersion=$kit" "/p:WindowsSdkDir_10=$sdk" "/p:UniversalCRTSdkDir_10=$sdk" /p:PostBuildEventUseInBuild=false /v:minimal
    if ($LASTEXITCODE -ne 0) { throw "MSBuild exited with $LASTEXITCODE" }
    Get-Item -LiteralPath "$src\x64\Release\OptiScaler.dll"
} finally { Pop-Location }
