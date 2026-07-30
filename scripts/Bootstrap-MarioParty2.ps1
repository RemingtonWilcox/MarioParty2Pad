[CmdletBinding()]
param(
    [string]$RomPath
)

$ErrorActionPreference = "Stop"
$projectRoot = Split-Path -Parent $PSScriptRoot
$checkout = Join-Path $projectRoot "upstream\marioparty2"
$repository = "https://github.com/mariopartyrd/marioparty2.git"
$revision = "020a95ae0021a5d6d4e39cf98628cb86faba129a"

if (-not (Test-Path -LiteralPath (Join-Path $checkout ".git"))) {
    New-Item -ItemType Directory -Path (Split-Path -Parent $checkout) -Force | Out-Null
    & git clone $repository $checkout
    if ($LASTEXITCODE -ne 0) {
        throw "Could not clone the Mario Party 2 decomp."
    }
}

$origin = (& git -C $checkout remote get-url origin).Trim()
if ($LASTEXITCODE -ne 0 -or $origin -ne $repository) {
    throw "Unexpected repository at $checkout. Expected origin $repository; found $origin."
}

$dirty = & git -C $checkout status --porcelain
if ($LASTEXITCODE -ne 0) {
    throw "Could not inspect the Mario Party 2 checkout."
}

$currentRevision = (& git -C $checkout rev-parse HEAD).Trim()
if ($currentRevision -ne $revision) {
    if ($dirty) {
        throw "The Mario Party 2 checkout has local changes and is not at the pinned revision. Preserve or remove those changes before bootstrapping."
    }

    & git -C $checkout fetch origin $revision
    if ($LASTEXITCODE -ne 0) {
        throw "Could not fetch pinned Mario Party 2 revision $revision."
    }
    & git -C $checkout checkout --detach $revision
    if ($LASTEXITCODE -ne 0) {
        throw "Could not check out pinned Mario Party 2 revision $revision."
    }
}

if ($RomPath) {
    & (Join-Path $PSScriptRoot "Test-MarioParty2Rom.ps1") -RomPath $RomPath | Out-Host
}

[pscustomobject]@{
    Ready    = $true
    Checkout = $checkout
    Revision = (& git -C $checkout rev-parse HEAD).Trim()
    Rom      = if ($RomPath) { (Resolve-Path -LiteralPath $RomPath).Path } else { "Not supplied" }
    Next     = if ($RomPath) { "Build the matching ELF." } else { "Supply a clean Mario Party 2 (USA) .z64 to build the matching ELF." }
}
