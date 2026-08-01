param(
    [Parameter(Mandatory = $true)]
    [string]$RomPath,

    [ValidateRange(1, 300)]
    [int]$Seconds = 10,

    [ValidateSet("Debug", "Release", "RelWithDebInfo")]
    [string]$Configuration = "Release",

    [ValidateSet("marioparty1", "marioparty2")]
    [string]$Game = "marioparty1"
)

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$executableName = if ($Game -eq "marioparty2") {
    "MarioParty2Pad.exe"
}
else {
    "MarioPartyPad.exe"
}
$executable = Join-Path $projectRoot "build\$Configuration\$executableName"
$resolvedRom = (Resolve-Path -LiteralPath $RomPath).Path

if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
    throw "$executableName was not found. Build the matching target first."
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
