# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][string]$MusxdomSource, [string]$ApprovedHelper, [string]$SchemaDirectory, [string]$AuthorizedLaDanzaCopy)
$ErrorActionPreference = 'Stop'
$root = Join-Path $MusxdomSource 'tests/data'
$fixture = Join-Path $root 'wordext.musx'
$source = Join-Path $root 'wordext.enigmaxml'
$expectedHash = 'B75F90264C4F6611E55E28DC46298B55D5E81FCB626610F99CB827B7E8AC52C0'
$count = 0
function Check($condition, [string]$description) {
    if (!$condition) { throw $description }
    $script:count++
}
Check ((Get-FileHash -LiteralPath $fixture).Hash -eq $expectedHash) 'Pinned word-extension score changed'
Check ((Get-FileHash -LiteralPath $source).Hash -eq 'CEA78EB4E267BB0967C8C753401FB1EE8D9425295E52AD259C74D556EC0D6238') 'Pinned decoded fixture changed'
$sourceDocument = [xml][IO.File]::ReadAllText($source)
$x = "//*[local-name()='lyrDataVerse' and @entnum='17']"
Check (@($sourceDocument.SelectNodes($x)).Count -eq 2) 'Expected two verse lines anchored to one entry'
Check ($sourceDocument.SelectSingleNode("//*[local-name()='verse' and @number='2']").InnerText.EndsWith('Yel-low cat')) 'Expected hyphenated second verse'
Check (@($sourceDocument.SelectNodes("//*[local-name()='smartShape'][*[local-name()='shapeType']='wordExt']")).Count -ge 5) 'Expected explicit word extensions'
if (!$ApprovedHelper) { Write-Output "Passed $count lyric source checks; helper not executed."; return }
if (!$SchemaDirectory) { throw 'Supply the bundled MusicXML schema directory.' }
$helper = (Resolve-Path -LiteralPath $ApprovedHelper).Path
$settings = [Xml.XmlReaderSettings]::new()
$settings.DtdProcessing = [Xml.DtdProcessing]::Prohibit
$settings.ValidationType = [Xml.ValidationType]::Schema
[void]$settings.Schemas.Add('http://www.w3.org/XML/1998/namespace', (Join-Path $SchemaDirectory 'xml.xsd'))
[void]$settings.Schemas.Add('http://www.w3.org/1999/xlink', (Join-Path $SchemaDirectory 'xlink.xsd'))
[void]$settings.Schemas.Add($null, (Join-Path $SchemaDirectory 'musicxml.xsd'))
function Convert-LyricFixture([string]$path) {
    $psi = [Diagnostics.ProcessStartInfo]::new($helper)
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = [Text.UTF8Encoding]::new($false,$true)
    $process = [Diagnostics.Process]::Start($psi)
    try {
        $out = $process.StandardOutput.ReadToEndAsync()
        $err = $process.StandardError.ReadToEndAsync()
        $process.StandardInput.BaseStream.Write([IO.File]::ReadAllBytes($path))
        $process.StandardInput.Close()
        if (!$process.WaitForExit(15000)) { $process.Kill(); throw 'Lyric fixture conversion timed out' }
        if ($process.ExitCode) { throw "Lyric fixture conversion rejected: $($err.Result)" }
        $reader = [Xml.XmlReader]::Create([IO.StringReader]::new($out.Result), $settings)
        try { $xml=[Xml.XmlDocument]::new(); $xml.Load($reader); return ,$xml } finally { $reader.Dispose() }
    } finally { $process.Dispose() }
}
$xml=Convert-LyricFixture $fixture
Check ($null -ne $xml.SelectSingleNode('//note[lyric[@number="1"]/text="The" and lyric[@number="2"]/text="Yel"]')) 'Verse text must remain anchored on the same entry in stable order'
Check ($null -ne $xml.SelectSingleNode('//lyric[@number="2" and syllabic="begin" and text="Yel"]')) 'Missing beginning of hyphenated word'
Check ($null -ne $xml.SelectSingleNode('//lyric[@number="2" and syllabic="end" and text="low"]')) 'Missing end of hyphenated word'
Check ($null -ne $xml.SelectSingleNode('//lyric[@number="1" and text="The"]/extend[@type="start"]')) 'Missing explicit first word extension'
Check (@($xml.SelectNodes('//lyric/extend[@type="start"]')).Count -eq @($xml.SelectNodes('//lyric/extend[@type="stop"]')).Count) 'Word extensions must be balanced'
Check (@($xml.SelectNodes('//note[chord or rest or grace]/lyric')).Count -eq 0) 'Lyric duplicated on chord pitches or put on an unsupported entry'
Check ((Get-FileHash -LiteralPath $fixture).Hash -eq $expectedHash) 'Input was modified'
if ($AuthorizedLaDanzaCopy) {
    $expected='1F5FDE14B51EFCC8ABB32CAF4E5EAFE7D233DF1BF2A6789F7D0A0A328554FAE3'
    Check ((Get-FileHash -LiteralPath $AuthorizedLaDanzaCopy).Hash -eq $expected) 'Unexpected real-score copy; refusing to run'
    $real = Convert-LyricFixture $AuthorizedLaDanzaCopy
    Check (@($real.SelectNodes('//part[measure/note/lyric/text]/@id')).Count -eq 1) 'Expected one vocal part with lyrics'
    Check (@($real.SelectNodes('//note/lyric/text')).Count -gt 10) 'Expected the sung syllables, not a few isolated marks'
    Check ((Get-FileHash -LiteralPath $AuthorizedLaDanzaCopy).Hash -eq $expected) 'Real-score copy was modified'
}
Write-Output "Passed $count lyric checks."