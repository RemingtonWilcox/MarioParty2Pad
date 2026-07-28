[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$RomPath
)

$ErrorActionPreference = "Stop"
$expectedSha1 = "1159bd56730094bfc71be30113e1cfc8bacf34f3"
$resolvedRom = (Resolve-Path -LiteralPath $RomPath).Path
$item = Get-Item -LiteralPath $resolvedRom

if ($item.PSIsContainer) {
    throw "ROM path points to a directory: $resolvedRom"
}

$stream = [System.IO.File]::OpenRead($resolvedRom)
try {
    $header = [byte[]]::new(4)
    if ($stream.Read($header, 0, 4) -ne 4) {
        throw "The file is too short to be an N64 ROM."
    }
}
finally {
    $stream.Dispose()
}

$headerText = ($header | ForEach-Object { $_.ToString("X2") }) -join " "
if ($headerText -ne "80 37 12 40") {
    throw "Expected a big-endian .z64 header (80 37 12 40), found $headerText."
}

$actualSha1 = (Get-FileHash -LiteralPath $resolvedRom -Algorithm SHA1).Hash.ToLowerInvariant()
if ($actualSha1 -ne $expectedSha1) {
    throw "Wrong Mario Party revision or modified ROM. SHA-1 is $actualSha1; expected $expectedSha1."
}

[pscustomobject]@{
    Valid   = $true
    Path    = $resolvedRom
    Bytes   = $item.Length
    SHA1    = $actualSha1
    Format  = "Big-endian .z64"
    Version = "Mario Party (USA)"
}

