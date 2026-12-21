# SPDX-License-Identifier: GPL-3.0-only
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Package)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$icon = Join-Path $PSScriptRoot '..\..\..\share\icons\ScoreIcon\RepriseScoreIcon_512x512.png'
$expected = (Get-FileHash -LiteralPath $icon).Hash
$zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Package).ProviderPath)
try {
    $manifestEntry = $zip.GetEntry('AppxManifest.xml')
    if (!$manifestEntry) { throw 'AppxManifest.xml is missing.' }
    $stream = $manifestEntry.Open()
    try {
        $manifest = [Xml.XmlDocument]::new()
        $manifest.XmlResolver = $null
        $manifest.Load($stream)
    } finally { $stream.Dispose() }
    foreach ($extension in '.mscz', '.mscx') {
        $types = @($manifest.SelectNodes("//*[local-name()='FileType'][normalize-space(.)='$extension']"))
        if ($types.Count -ne 1) { throw "Expected one manifest association for $extension." }
        $entryPath = $types[0].ParentNode.ParentNode.SelectSingleNode("*[local-name()='Logo']").InnerText.Replace('\','/')
        $asset = $zip.GetEntry($entryPath)
        if (!$asset) { throw "Missing $extension logo: $entryPath." }
        $stream = $asset.Open()
        try { $actual = (Get-FileHash -InputStream $stream).Hash } finally { $stream.Dispose() }
        if ($actual -cne $expected) { throw "$extension logo does not match the Reprise document icon: $entryPath." }
        Write-Output "$extension : $entryPath : $actual"
    }
} finally { $zip.Dispose() }
