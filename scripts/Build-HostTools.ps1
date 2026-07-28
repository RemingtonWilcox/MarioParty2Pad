[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$upstream = Join-Path $projectRoot "upstream"
$recomp = Join-Path $upstream "N64Recomp"
$runtime = Join-Path $upstream "N64ModernRuntime"
$runtimePatch = Join-Path $projectRoot "patches\n64modernruntime-msvc.patch"

foreach ($path in @($recomp, $runtime)) {
    if (-not (Test-Path -LiteralPath (Join-Path $path ".git"))) {
        throw "Missing upstream checkout: $path"
    }
}

$null = & git -C $runtime apply --reverse --check $runtimePatch 2>$null
if ($LASTEXITCODE -ne 0) {
    & git -C $runtime diff --quiet
    if ($LASTEXITCODE -ne 0) {
        throw "N64ModernRuntime has unrecognized local changes; refusing to apply a patch over them."
    }
    & git -C $runtime apply --check $runtimePatch
    if ($LASTEXITCODE -ne 0) {
        throw "The tracked runtime patch no longer applies cleanly."
    }
    & git -C $runtime apply $runtimePatch
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to apply the runtime compatibility patch."
    }
}

& cmake -S $recomp -B (Join-Path $recomp "build") -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "N64Recomp configuration failed." }
& cmake --build (Join-Path $recomp "build") --config Release -j 8
if ($LASTEXITCODE -ne 0) { throw "N64Recomp build failed." }

& cmake -S $runtime -B (Join-Path $runtime "build") -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "N64ModernRuntime configuration failed." }
& cmake --build (Join-Path $runtime "build") --config Release -j 8
if ($LASTEXITCODE -ne 0) { throw "N64ModernRuntime build failed." }

Write-Host "Host toolchain and runtime libraries built successfully."
