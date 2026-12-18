<#
.SYNOPSIS
Exercises the reader with an MIT-licensed musxdom fixture plus explicit synthetic marks.
No samples from users or commercial notation fonts are written or distributed.
#>
param(
    [Parameter(Mandatory=$true)][string]$MusxdomSource,
    [string]$ApprovedHelper,
    [string]$SchemaDirectory,
    [string]$AuthorizedPrivateSample
)
$ErrorActionPreference = 'Stop'
function Check($condition, [string]$label) {
    if (!$condition) { throw "FAIL $label" }
    "PASS $label" | Write-Host
}
$source = Join-Path $MusxdomSource 'tests/data/slur.musx'
Check ((Get-FileHash -LiteralPath $source).Hash -eq 'C65472E4691337387AD910CF7D86047EF22F3145CB83CD69A87A6AD652E34F99') 'known public fixture'
[xml]$base = Get-Content -LiteralPath (Join-Path $MusxdomSource 'tests/data/slur.enigmaxml') -Raw
$ns = $base.DocumentElement.NamespaceURI
function Append-Node($parent, [string]$name, [string]$value = '') {
    $child = $base.CreateElement($name, $ns)
    if ($value) { $child.InnerText = $value }
    [void]$parent.AppendChild($child)
    return $child
}
$others = $base.SelectSingleNode("//*[local-name()='others']")
$details = $base.SelectSingleNode("//*[local-name()='details']")
$font = Append-Node $others 'fontName'
$font.SetAttribute('cmper','24000')
[void](Append-Node $font 'name' 'Bravura')
$legacyFont = Append-Node $others 'fontName'
$legacyFont.SetAttribute('cmper','24001')
[void](Append-Node $legacyFont 'name' 'Maestro')
foreach ($a in @(
    @{Entry=5; Id=24000; Main=0xE4A0; Alt=0xE4A1; Font=24000},
    @{Entry=6; Id=24001; Main=0xE4A2; Alt=0xE4A3; Font=24000},
    @{Entry=7; Id=24002; Main=0xE4C0; Alt=0xE4C1; Font=24000},
    @{Entry=8; Id=24003; Main=0xE4A0; Alt=0xE4A1; Font=24001}
)) {
    $node = Append-Node $others 'articDef'
    $node.SetAttribute('cmper',[string]$a.Id)
    foreach ($pair in @{charMain=$a.Main;charAlt=$a.Alt;fontMain=$a.Font;fontAlt=$a.Font}.GetEnumerator()) {
        [void](Append-Node $node $pair.Key ([string]$pair.Value))
    }
    [void](Append-Node $node 'belowSymbolAlt')
    $assignment = Append-Node $details 'articAssign'
    $assignment.SetAttribute('entnum',[string]$a.Entry)
    $assignment.SetAttribute('inci','0')
    [void](Append-Node $assignment 'articDef' ([string]$a.Id))
    $entry = $base.SelectSingleNode("//*[local-name()='entry' and @entnum='$($a.Entry)']")
    Check $entry "existing source entry $($a.Entry)"
    [void](Append-Node $entry 'articDetail')
}
foreach ($n in 5,6,7) {
    $note = $base.SelectSingleNode("//*[local-name()='entry' and @entnum='$n']/*[local-name()='note']")
    Check $note "source note $n"
    if ($n -ne 7) { [void](Append-Node $note 'showAcci') }
    if ($n -ne 5) { [void](Append-Node $note 'freezeAcci') }
    if ($n -eq 5) { [void](Append-Node $note 'parenAcci') }
}
$graceSource = Join-Path $MusxdomSource 'tests/data/grace_notes.musx'
$graceData = Join-Path $MusxdomSource 'tests/data/grace_notes.enigmaxml'
Check ((Get-FileHash -LiteralPath $graceSource).Hash -eq '007A20756D7EE280F05B9FF7288BDCFB85DB21D40EA180D6D80E284D44F550E6') 'pinned grace fixture'
Check ((Get-FileHash -LiteralPath $graceData).Hash -eq '8005B2B808B652893B446822E31B14ED1733F4F68DEB1DB83216EF17A648B1B6') 'pinned grace fixture XML'
[xml]$graceVariant = Get-Content -LiteralPath $graceData -Raw
$globalSlash = $graceVariant.SelectSingleNode("//*[local-name()='graceNoteOptions']/*[local-name()='slashFlaggedGraceNotes']")
Check ($globalSlash -and $graceVariant.SelectNodes("//*[local-name()='entry']/*[local-name()='graceNote']").Count -eq 8) 'fixture has eight graces and global slash option'
foreach ($id in 6,7) {
    $entry = $graceVariant.SelectSingleNode("//*[local-name()='entry' and @entnum='$id'][*[local-name()='graceNote']]")
    Check ($entry -and $entry.dura -eq '256' -and !$entry.SelectSingleNode("*[local-name()='beam']")) "known initially beamed sixteenth grace entry $id"
    [void]$entry.AppendChild($graceVariant.CreateElement('beam', $graceVariant.DocumentElement.NamespaceURI))
}
if (!$ApprovedHelper) { 'SOURCE ONLY: converter and MusicXML round-trip not executed.'; return }
if (!$SchemaDirectory) { throw 'Supply the bundled MusicXML schema directory to verify emitted XML.' }
$helper = (Resolve-Path -LiteralPath $ApprovedHelper).Path
$settings = [Xml.XmlReaderSettings]::new()
$settings.XmlResolver = $null
$settings.DtdProcessing = [Xml.DtdProcessing]::Prohibit
$settings.ValidationType = [Xml.ValidationType]::Schema
$settings.Schemas.XmlResolver = $null
[void]$settings.Schemas.Add('http://www.w3.org/XML/1998/namespace', (Join-Path $SchemaDirectory 'xml.xsd'))
[void]$settings.Schemas.Add('http://www.w3.org/1999/xlink', (Join-Path $SchemaDirectory 'xlink.xsd'))
[void]$settings.Schemas.Add($null, (Join-Path $SchemaDirectory 'musicxml.xsd'))
$settings.Schemas.Compile()
function Convert-Bytes([byte[]]$bytes) {
    $psi = [Diagnostics.ProcessStartInfo]::new($helper)
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($psi)
    try {
        $out = $process.StandardOutput.ReadToEndAsync()
        $err = $process.StandardError.ReadToEndAsync()
        $process.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
        $process.StandardInput.BaseStream.Close()
        if (!$process.WaitForExit(20000)) { $process.Kill(); $process.WaitForExit(); throw 'conversion timeout' }
        Check ($process.ExitCode -eq 0 -and $out.Result) "conversion succeeds ($($err.Result.Trim()))"
        $reader = [Xml.XmlReader]::Create([IO.StringReader]::new($out.Result), $settings)
        try { while ($reader.Read()) {} } finally { $reader.Dispose() }
        [xml]$out.Result
    } finally { $process.Dispose() }
}
function Pack-Fixture([xml]$document = $base, [string]$container = $source) {
    $sourceZip = [IO.Compression.ZipFile]::OpenRead($container)
    $gzipBytes = [IO.MemoryStream]::new()
    $gzip = [IO.Compression.GZipStream]::new($gzipBytes, [IO.Compression.CompressionMode]::Compress, $true)
    $document.Save($gzip)
    $gzip.Dispose()
    # Symmetric licensed score.dat format documented in score_encoder.h.
    $payload = $gzipBytes.ToArray()
    for ($i=0; $i -lt $payload.Length; ++$i) {
        if (($i % 131072) -eq 0) { $state = 0x28006D45L }
        $state = ($state * 0x41c64e6dL + 0x3039L) -band 0xffffffffL
        $u = $state -shr 16
        $payload[$i] = $payload[$i] -bxor (($u + [Math]::Floor($u / 255)) % 256)
    }
    $memory = [IO.MemoryStream]::new()
    $zip = [IO.Compression.ZipArchive]::new($memory, [IO.Compression.ZipArchiveMode]::Create, $true)
    foreach ($original in $sourceZip.Entries) {
        $output = $zip.CreateEntry($original.FullName).Open()
        if ($original.FullName -eq 'score.dat') { $output.Write($payload, 0, $payload.Length) }
        else { $inputStream = $original.Open(); $inputStream.CopyTo($output); $inputStream.Dispose() }
        $output.Dispose()
    }
    $zip.Dispose()
    $sourceZip.Dispose()
    $memory.ToArray()
}
$baseline = Convert-Bytes ([IO.File]::ReadAllBytes($source))
$marked = Convert-Bytes (Pack-Fixture)
Check ($marked.SelectNodes('//notations/articulations/accent').Count -eq 1) 'SMuFL accent, not Legacy Maestro lookalike'
Check ($marked.SelectNodes('//notations/articulations/staccato').Count -eq 1) 'SMuFL staccato'
Check ($marked.SelectNodes('//notations/fermata[text()="normal"]').Count -eq 1) 'fermata is outside articulations'
Check ($marked.SelectNodes('//note/accidental[@parentheses="yes" and @cautionary="yes"]').Count -eq 1) 'parenthesized visible accidental'
Check ($marked.SelectNodes('//note/accidental[@parentheses="no" and @cautionary="yes"]').Count -eq 1) 'forced visible accidental without parentheses'
$loss = $marked.SelectSingleNode('//miscellaneous-field[@name="repriseImportLoss"]').InnerText
Check ($loss.Contains('explicitly-hidden-accidental-not-preserved')) 'unsupported forced-hidden appearance reported'
Check ($loss.Contains('unsupported-articulation-not-preserved')) 'unsupported symbol reported'
foreach ($xpath in '//note/pitch', '//duration', '//tie', '//tied', '//notations/slur', '//note/rest') {
    $old = ($baseline.SelectNodes($xpath) | ForEach-Object OuterXml) -join "`n"
    $new = ($marked.SelectNodes($xpath) | ForEach-Object OuterXml) -join "`n"
    Check ($old -eq $new) "existing $xpath semantics unchanged"
}
$graceBaseline = Convert-Bytes ([IO.File]::ReadAllBytes($graceSource))
$graceSplit = Convert-Bytes (Pack-Fixture $graceVariant $graceSource)
$countBase = $graceBaseline.SelectNodes('//grace[@slash="yes"]').Count
$countSplit = $graceSplit.SelectNodes('//grace[@slash="yes"]').Count
Check ($countSplit -gt $countBase) 'splitting the source beam makes a flagged grace eligible for a slash'
[void]$globalSlash.ParentNode.RemoveChild($globalSlash)
$graceWithoutFlag = Convert-Bytes (Pack-Fixture $graceVariant $graceSource)
Check ($graceWithoutFlag.SelectNodes('//grace[@slash]').Count -eq 0) 'no slash attr without a source flag'
foreach ($version in $graceBaseline,$graceSplit,$graceWithoutFlag) {
    Check ($version.SelectNodes('//note[grace]/type[text()="16th"]').Count -eq 8) 'all written grace lengths retained'
    Check ($version.SelectNodes('//note[grace]/duration | //note/grace[@make-time or @steal-time-following or @steal-time-previous]').Count -eq 0) 'no timed duration or arbitrary playback written'
}
if ($AuthorizedPrivateSample) {
    $r = Convert-Bytes ([IO.File]::ReadAllBytes($AuthorizedPrivateSample))
    Check ($r.SelectNodes('//notations/articulations/accent').Count -eq 12) 'authorized sample: 12 accents'
    Check ($r.SelectNodes('//notations/articulations/staccato').Count -eq 9) 'authorized sample: 9 staccatos'
    Check ($r.SelectNodes('//notations/fermata').Count -eq 3) 'authorized sample: 3 fermatas'
    Check ($r.SelectNodes('//note/accidental[@parentheses="yes"]').Count -eq 2) 'authorized sample: 2 parenthesized accidentals'
}
