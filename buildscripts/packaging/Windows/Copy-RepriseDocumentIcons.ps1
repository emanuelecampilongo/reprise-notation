# SPDX-License-Identifier: GPL-3.0-only
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$SourceDirectory,
    [Parameter(Mandatory)][string]$AssetsDirectory
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $SourceDirectory).ProviderPath
$output = (Resolve-Path -LiteralPath $AssetsDirectory).ProviderPath
$icon = Get-Item -LiteralPath (Join-Path $root 'share\icons\ScoreIcon\RepriseScoreIcon_512x512.png')
if ($icon.PSIsContainer -or $icon.Length -lt 24) { throw 'Reprise score icon is missing or invalid.' }
foreach ($extension in @('mscz', 'mscx')) {
    $target = Join-Path $output "$extension.png"
    Copy-Item -LiteralPath $icon.FullName -Destination $target
    if ((Get-FileHash -LiteralPath $target).Hash -ne (Get-FileHash -LiteralPath $icon.FullName).Hash) {
        throw "Reprise document icon failed staging: $extension."
    }
}
