[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    $forbiddenPattern = '(?i)(^|/)(generated|runtime-data|roms|dist|build[^/]*)/|\.(z64|n64|v64|rom|elf|p12|cer|mobileprovision)$'
    $tracked = @(git ls-files)
    $untracked = @(git ls-files --others --exclude-standard)
    $candidates = @($tracked + $untracked | Sort-Object -Unique)
    $badWorkingTree = @($candidates | Where-Object { $_ -match $forbiddenPattern })
    if ($badWorkingTree.Count -gt 0) {
        throw "Forbidden files are present in the release tree:`n$($badWorkingTree -join "`n")"
    }

    $history = @(git rev-list --objects --all)
    $badHistory = @($history | ForEach-Object {
        $space = $_.IndexOf(' ')
        if ($space -ge 0) { $_.Substring($space + 1) }
    } | Where-Object { $_ -match $forbiddenPattern })
    if ($badHistory.Count -gt 0) {
        throw "Forbidden paths exist in Git history:`n$($badHistory -join "`n")"
    }

    foreach ($relative in $candidates) {
        $path = Join-Path $root $relative
        if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { continue }
        $item = Get-Item -LiteralPath $path
        if ($item.Length -eq 33554432) {
            $hash = (Get-FileHash -LiteralPath $path -Algorithm SHA1).Hash.ToLowerInvariant()
            if ($hash -in @(
                '166eda1c05670d337e2c3f15a5db528ae1e5d6e3',
                '1159bd56730094bfc71be30113e1cfc8bacf34f3')) {
                throw "A supported game ROM is tracked: $relative"
            }
        }
    }

    Write-Host 'Repository safety audit passed.'
    Write-Host "  Release-tree files checked: $($candidates.Count)"
    Write-Host '  ROMs, private build products, credentials, and release artifacts: absent'
}
finally {
    Pop-Location
}
