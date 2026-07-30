[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$RomPath,

    [ValidateRange(1, 64)]
    [int]$Jobs = 8
)

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$checkout = Join-Path $projectRoot "upstream\marioparty2"
$resolvedRom = (Resolve-Path -LiteralPath $RomPath).Path
$generatedDir = Join-Path $projectRoot "generated\marioparty2"
$generatedElf = Join-Path $generatedDir "marioparty2.elf"
$revision = "020a95ae0021a5d6d4e39cf98628cb86faba129a"

& (Join-Path $PSScriptRoot "Bootstrap-MarioParty2.ps1") -RomPath $resolvedRom | Out-Host

$distributions = @(& wsl.exe -l -q) -replace "`0", "" | Where-Object { $_.Trim() }
if (-not $distributions) {
    throw "WSL is required to build the matching MIPS ELF."
}

$linuxRom = (& wsl.exe wslpath -a $resolvedRom).Trim()
$linuxGeneratedElf = (& wsl.exe wslpath -a $generatedElf).Trim()
if ($LASTEXITCODE -ne 0 -or -not $linuxRom -or -not $linuxGeneratedElf) {
    throw "Could not translate the Windows paths for WSL."
}

function ConvertTo-ShellLiteral([string]$Value) {
    return "'" + $Value.Replace("'", "'""'""'") + "'"
}

$romArg = ConvertTo-ShellLiteral $linuxRom
$generatedElfArg = ConvertTo-ShellLiteral $linuxGeneratedElf
$stage = "/home/og10ktech/.cache/partypad/marioparty2-$revision"
$stageArg = ConvertTo-ShellLiteral $stage
$repositoryArg = ConvertTo-ShellLiteral "https://github.com/mariopartyrd/marioparty2.git"

New-Item -ItemType Directory -Path $generatedDir -Force | Out-Null

$command = @"
set -eu
if [ ! -d $stageArg/.git ]; then
    mkdir -p /home/og10ktech/.cache/partypad
    git clone $repositoryArg $stageArg
fi
cd $stageArg
if ! git diff --quiet || ! git diff --cached --quiet; then
    echo "WSL Mario Party 2 staging checkout has tracked changes." >&2
    exit 2
fi
git checkout --detach $revision
cp $romArg baserom.us.z64
if [ ! -x venv/bin/python3 ] || [ ! -x venv/bin/pip ]; then
    python3 -m venv --clear venv
fi
venv/bin/pip install -r requirements.txt
# The upstream requirements install a pinned splat branch without its MIPS
# extras even though N64 segment modules import those packages at startup.
venv/bin/pip install 'splat64[mips]==0.39.2'
venv/bin/splat split marioparty2.yaml
chmod +x tools/gcc_2.7.2/*
make -j$Jobs
cp build/marioparty2.elf $generatedElfArg
"@

& wsl.exe sh -lc $command
if ($LASTEXITCODE -ne 0) {
    throw "Mario Party 2 matching ELF build failed with code $LASTEXITCODE."
}

if (-not (Test-Path -LiteralPath $generatedElf -PathType Leaf)) {
    throw "The build completed without producing $generatedElf."
}

[pscustomobject]@{
    Built = $true
    ELF   = $generatedElf
    Bytes = (Get-Item -LiteralPath $generatedElf).Length
}
