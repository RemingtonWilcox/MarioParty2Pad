[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$RomPath
)

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$resolvedRom = (Resolve-Path -LiteralPath $RomPath).Path
$runtimeData = Join-Path $projectRoot "runtime-data"
$privateRom = Join-Path $runtimeData "marioparty2.us.z64"
$n64Recomp = Join-Path $projectRoot "upstream\N64Recomp\build\Release\N64Recomp.exe"
$rspRecomp = Join-Path $projectRoot "upstream\N64Recomp\build\Release\RSPRecomp.exe"
$gameConfig = Join-Path $projectRoot "recomp\marioparty2.us.toml"
$audioConfig = Join-Path $projectRoot "recomp\aspMain.marioparty2.us.toml"
$elf = Join-Path $projectRoot "generated\marioparty2\marioparty2.elf"
$overlayList = Join-Path $projectRoot "generated\marioparty2\overlays.us.txt"
$decompYaml = Join-Path $projectRoot "upstream\marioparty2\marioparty2.yaml"

& (Join-Path $PSScriptRoot "Test-MarioParty2Rom.ps1") -RomPath $resolvedRom | Out-Host

foreach ($tool in @($n64Recomp, $rspRecomp)) {
    if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) {
        throw "Missing host tool: $tool. Run scripts\Build-HostTools.ps1 first."
    }
}
if (-not (Test-Path -LiteralPath $elf -PathType Leaf)) {
    throw "Missing matching game ELF: $elf. Run scripts\Build-MarioParty2Elf.ps1 first."
}

$overlayNames = Select-String -LiteralPath $decompYaml -Pattern '^    name: (.+)$' |
    ForEach-Object { $_.Matches[0].Groups[1].Value.Trim('"') }
if ($overlayNames.Count -ne 115) {
    throw "Expected 115 Mario Party 2 overlay names, found $($overlayNames.Count)."
}
[System.IO.File]::WriteAllLines(
    $overlayList,
    [string[]]($overlayNames | ForEach-Object { ".$_" }),
    [System.Text.UTF8Encoding]::new($false)
)

New-Item -ItemType Directory -Path $runtimeData -Force | Out-Null
if ($resolvedRom -ne $privateRom) {
    Copy-Item -LiteralPath $resolvedRom -Destination $privateRom -Force
}

Push-Location $projectRoot
try {
    & $n64Recomp $gameConfig
    if ($LASTEXITCODE -ne 0) { throw "N64Recomp failed with code $LASTEXITCODE." }

    & $rspRecomp $audioConfig
    if ($LASTEXITCODE -ne 0) { throw "RSPRecomp failed with code $LASTEXITCODE." }
}
finally {
    Pop-Location
}

Write-Host "Generated Mario Party 2 CPU code, overlays, and audio RSP code."
