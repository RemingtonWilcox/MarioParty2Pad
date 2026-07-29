[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$upstream = Join-Path $projectRoot "upstream"
$recomp = Join-Path $upstream "N64Recomp"
$runtime = Join-Path $upstream "N64ModernRuntime"
$runtimeRecomp = Join-Path $runtime "N64Recomp"
$recompPatch = Join-Path $projectRoot "patches\n64recomp-static-overlay-jal.patch"
$runtimePatch = Join-Path $projectRoot "patches\n64modernruntime-msvc.patch"
$runtimeRecompPatch = Join-Path $projectRoot "patches\n64modernruntime-n64recomp-longjmp.patch"

foreach ($path in @($recomp, $runtime, $runtimeRecomp)) {
    if (-not (Test-Path -LiteralPath (Join-Path $path ".git"))) {
        throw "Missing upstream checkout: $path"
    }
}

function Confirm-PatchApplied {
    param(
        [Parameter(Mandatory = $true)][string]$Repository,
        [Parameter(Mandatory = $true)][string]$Patch,
        [Parameter(Mandatory = $true)][string]$Name
    )

    $null = & git -C $Repository apply --reverse --check $Patch 2>$null
    if ($LASTEXITCODE -eq 0) {
        return
    }

    & git -C $Repository diff --quiet
    if ($LASTEXITCODE -ne 0) {
        throw "$Name has unrecognized local changes; refusing to apply a patch over them."
    }
    & git -C $Repository apply --check $Patch
    if ($LASTEXITCODE -ne 0) {
        throw "The tracked patch for $Name no longer applies cleanly."
    }
    & git -C $Repository apply $Patch
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to apply the tracked patch for $Name."
    }
}

Confirm-PatchApplied -Repository $recomp -Patch $recompPatch -Name "N64Recomp"
Confirm-PatchApplied -Repository $runtime -Patch $runtimePatch -Name "N64ModernRuntime"
Confirm-PatchApplied -Repository $runtimeRecomp -Patch $runtimeRecompPatch -Name "N64ModernRuntime/N64Recomp"

& cmake -S $recomp -B (Join-Path $recomp "build") -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "N64Recomp configuration failed." }
& cmake --build (Join-Path $recomp "build") --config Release -j 8
if ($LASTEXITCODE -ne 0) { throw "N64Recomp build failed." }

& cmake -S $runtime -B (Join-Path $runtime "build") -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { throw "N64ModernRuntime configuration failed." }
& cmake --build (Join-Path $runtime "build") --config Release -j 8
if ($LASTEXITCODE -ne 0) { throw "N64ModernRuntime build failed." }

Write-Host "Host toolchain and runtime libraries built successfully."
