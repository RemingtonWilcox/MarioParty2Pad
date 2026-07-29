param(
    [Parameter(Mandatory = $true)]
    [string]$RomPath,

    [ValidateRange(1, 300)]
    [int]$Seconds = 10,

    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Configuration = "Release"
)

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$executable = Join-Path $projectRoot "build\$Configuration\MarioPartyPad.exe"
$resolvedRom = (Resolve-Path -LiteralPath $RomPath).Path

if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
    throw "MarioPartyPad.exe was not found. Build target MarioPartyPad first."
}

Push-Location $projectRoot
try {
    & $executable --rom $resolvedRom --probe-seconds $Seconds
    if ($LASTEXITCODE -ne 0) {
        throw "MarioPartyPad runtime probe exited with code $LASTEXITCODE."
    }
}
finally {
    Pop-Location
}
