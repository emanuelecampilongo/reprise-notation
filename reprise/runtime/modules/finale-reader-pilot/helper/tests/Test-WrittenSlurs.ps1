param(
    [Parameter(Mandatory=$true)][string]$MusxdomSource,
    [string]$ApprovedHelper,
    [string]$SchemaDirectory,
    [string]$PriorLayersMusicXml,
    [string]$PriorChordsMusicXml
)
$ErrorActionPreference = 'Stop'
function Check($condition, [string]$name) {
    if (!$condition) { throw "FAIL $name" }
    "PASS $name"
}
$pin = 'dcc858ddc61a4600a762798d18344d057c872868'
Check ((& git -C $MusxdomSource rev-parse HEAD).Trim() -eq $pin) 'exact musxdom fixture revision'
$fixtureDir = Join-Path $MusxdomSource 'tests/data'
$hashes = [ordered]@{
    slur = 'C65472E4691337387AD910CF7D86047EF22F3145CB83CD69A87A6AD652E34F99'
    slur_ties = '6473FC74FDBCFF1BE63422EB427A294553F9BB3B57A34515766B4D68332324CD'
    lvslurs = '63D58EC74A150FACCADB351EBE61BBF1329F8BC609C941CAA42CA4B1AD4D6C81'
    tied_chords = '163A7958E63AB7DE2A228792E1CC6A16E02EA4C0E922E4D36DCD45D832A395DC'
    layers = 'AA6AD78DA64BC38F143E0B656F5C3E4A6F9A7DE4C666BB6D405ADA8B14888EDB'
}
foreach ($name in $hashes.Keys) {
    Check ((Get-FileHash -LiteralPath (Join-Path $fixtureDir "$name.musx")).Hash -eq $hashes[$name]) "$name fixture hash"
}
function Get-Source($name) { [xml](Get-Content -LiteralPath (Join-Path $fixtureDir "$name.enigmaxml") -Raw) }
function Entry-Note($xml, $entry) {
    $xml.SelectSingleNode("//*[local-name()='entry' and @entnum='$entry']/*[local-name()='note']")
}
$normal = Get-Source slur
$shape = $normal.SelectSingleNode("//*[local-name()='smartShape' and @cmper='1']")
Check ($shape.shapeType -eq 'slurAuto' -and $shape.startTermSeg.endPt.entryNum -eq '5' -and $shape.endTermSeg.endPt.entryNum -eq '7') 'exact written slur endpoints 5 to 7'
Check (((Entry-Note $normal 5).harmLev -eq '8') -and ((Entry-Note $normal 7).harmLev -eq '7')) 'ordinary slur has different endpoint pitches'
Check ($normal.SelectNodes("//*[local-name()='smartShapeEntryMark' and (@entnum='5' or @entnum='7')]/*[local-name()='shapeNum' and text()='1']").Count -eq 2) 'ordinary slur has both exact entry assignments'
Check ($normal.SelectNodes("//*[local-name()='note']/*[local-name()='tieStart' or local-name()='tieEnd']").Count -eq 0) 'ordinary slur has no true ties'
$ambiguous = Get-Source slur_ties
Check ($ambiguous.SelectNodes("//*[local-name()='smartShape' and @cmper='6']/*[local-name()='entryBased']").Count -eq 1) 'same-pitch graphical curve is entry-based'
Check (((Entry-Note $ambiguous 15).harmLev -eq (Entry-Note $ambiguous 16).harmLev) -and ((Entry-Note $ambiguous 15).harmAlt -eq (Entry-Note $ambiguous 16).harmAlt)) 'graphical candidate shares endpoint pitch'
foreach ($name in 'slur_ties','tied_chords') {
    $source = Get-Source $name
    $expected = if ($name -eq 'slur_ties') { 1 } else { 8 }
    foreach ($side in 'tieStart','tieEnd') {
        Check ($source.SelectNodes("//*[local-name()='note']/*[local-name()='$side']").Count -eq $expected) "$name has exact $side count $expected"
    }
}
if (!$ApprovedHelper) {
    'SOURCE ONLY: converter and MusicXML round-trip not executed.'
    return
}
if (!$SchemaDirectory) { throw 'Supply the bundled MusicXML schema directory to verify emitted XML.' }
$helper = (Resolve-Path -LiteralPath $ApprovedHelper).Path
$xmlSettings = [Xml.XmlReaderSettings]::new()
$xmlSettings.XmlResolver = $null
$xmlSettings.DtdProcessing = [Xml.DtdProcessing]::Prohibit
$xmlSettings.ValidationType = [Xml.ValidationType]::Schema
$xmlSettings.Schemas.XmlResolver = $null
[void]$xmlSettings.Schemas.Add('http://www.w3.org/XML/1998/namespace', (Join-Path $SchemaDirectory 'xml.xsd'))
[void]$xmlSettings.Schemas.Add('http://www.w3.org/1999/xlink', (Join-Path $SchemaDirectory 'xlink.xsd'))
[void]$xmlSettings.Schemas.Add($null, (Join-Path $SchemaDirectory 'musicxml.xsd'))
$xmlSettings.Schemas.Compile()
function Convert-Fixture($name) {
    $file = Join-Path $fixtureDir "$name.musx"
    $inputBytes = [IO.File]::ReadAllBytes($file)
    $info = [Diagnostics.ProcessStartInfo]::new($helper)
    $info.UseShellExecute = $false
    $info.RedirectStandardInput = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $p = [Diagnostics.Process]::Start($info)
    try {
        $out = $p.StandardOutput.ReadToEndAsync()
        $err = $p.StandardError.ReadToEndAsync()
        $p.StandardInput.BaseStream.Write($inputBytes, 0, $inputBytes.Length)
        $p.StandardInput.BaseStream.Close()
        if (!$p.WaitForExit(20000)) { $p.Kill(); $p.WaitForExit(); throw "$name timeout" }
        $r = [pscustomobject]@{ Code=$p.ExitCode; MusicXml=$out.Result; ErrorText=$err.Result.Trim() }
        Check ((Get-FileHash -LiteralPath $file).Hash -eq $hashes[$name]) "$name original unchanged" | Write-Host
        Check ($r.Code -eq 0 -and $r.MusicXml) "$name conversion succeeded: $($r.ErrorText)" | Write-Host
        $reader = [Xml.XmlReader]::Create([IO.StringReader]::new($r.MusicXml), $xmlSettings)
        try { while ($reader.Read()) {} } finally { $reader.Dispose() }
        [xml]$r.MusicXml
    } finally { $p.Dispose() }
}
$written = Convert-Fixture slur
$notes = $written.SelectNodes('/score-partwise/part[1]/measure[@number="1"]/note[pitch and not(chord)]')
Check ($notes.Count -ge 3) 'ordinary slur has three pitched entry anchors'
$start = $notes[0].SelectSingleNode('notations/slur[@type="start"]')
$end = $notes[2].SelectSingleNode('notations/slur[@type="stop"]')
Check ($start -and $end -and $start.number -eq $end.number) 'slur stays attached to first and third entries'
Check ($written.SelectNodes('//notations/slur').Count -eq 2 -and $written.SelectNodes('//tie|//tied').Count -eq 0) 'ordinary slur is one playing-neutral span, never a tie'
foreach ($name in 'slur_ties','tied_chords','lvslurs','layers') {
    $result = Convert-Fixture $name
    $source = Get-Source $name
    foreach ($side in 'start','stop') {
        $flag = if ($side -eq 'start') { 'tieStart' } else { 'tieEnd' }
        $expected = $source.SelectNodes("//*[local-name()='note']/*[local-name()='$flag']").Count
        Check ($result.SelectNodes("//tie[@type='$side']").Count -eq $expected -and $result.SelectNodes("//tied[@type='$side']").Count -eq $expected) "$name true tie $side counts unchanged"
    }
    if ($name -in 'slur_ties','lvslurs') {
        $loss = $result.SelectSingleNode('//miscellaneous-field[@name="repriseImportLoss"]').InnerText
        Check ($result.SelectNodes('//notations/slur').Count -eq 0 -and $loss -match 'slur') "$name unsupported graphical surrogates reported and not imported"
    }
    $prior = if ($name -eq 'layers') { $PriorLayersMusicXml } elseif ($name -eq 'tied_chords') { $PriorChordsMusicXml } else { $null }
    if ($prior) {
        [xml]$previous = Get-Content -LiteralPath $prior -Raw
        foreach ($xpath in '//note','//backup','//forward') {
            $actual = ($result.SelectNodes($xpath) | ForEach-Object OuterXml) -join ','
            $original = ($previous.SelectNodes($xpath) | ForEach-Object OuterXml) -join ','
            Check ($actual -ceq $original) "$name unchanged for $xpath"
        }
    }
}
