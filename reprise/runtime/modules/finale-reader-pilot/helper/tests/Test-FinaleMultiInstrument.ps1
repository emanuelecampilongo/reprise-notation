# SPDX-License-Identifier: MIT
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Helper,
    [Parameter(Mandatory)][string]$Score,
    [Parameter(Mandatory)][string]$FinaleMusicXml,
    [string]$NativeScore
)
$ErrorActionPreference = 'Stop'
# Score: seven-part MultiStrumento.musx saved by Finale 27.4.
# Reference: Finale's native MusicXML export, not the MusicXML used to seed it.
function Read-ScoreXml([string]$path) {
    $doc = [Xml.XmlDocument]::new()
    $doc.XmlResolver = $null
    $doc.Load((Resolve-Path -LiteralPath $path).ProviderPath)
    return $doc
}
$reference = Read-ScoreXml $FinaleMusicXml
$start = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $Helper).ProviderPath)
$start.UseShellExecute = $false
$start.CreateNoWindow = $true
$start.RedirectStandardInput = $true
$start.RedirectStandardOutput = $true
$start.RedirectStandardError = $true
$p = [Diagnostics.Process]::Start($start)
$watch = [Diagnostics.Stopwatch]::StartNew()
try {
    $output = $p.StandardOutput.ReadToEndAsync()
    $errorText = $p.StandardError.ReadToEndAsync()
    $inputFile = [IO.File]::OpenRead((Resolve-Path -LiteralPath $Score).ProviderPath)
    try { $inputFile.CopyTo($p.StandardInput.BaseStream) }
    finally { $inputFile.Dispose(); $p.StandardInput.Close() }
    if (!$p.WaitForExit(30000)) { $p.Kill(); throw 'Finale reader timed out' }
    if ($p.ExitCode -ne 0) { throw $errorText.Result }
    $watch.Stop()
    $generated = [Xml.XmlDocument]::new()
    $generated.XmlResolver = $null
    $generated.LoadXml($output.Result)
} finally { $p.Dispose() }
function Get-Pitches([xml]$xml, [int]$bar) {
    $id = $xml.SelectSingleNode('/score-partwise/part-list/score-part[part-name="Violin"]').id
    @($xml.SelectNodes("//part[@id='$id']/measure[@number='$bar']/note/pitch") |
        ForEach-Object { "$($_.step):$([int]$_.alter):$($_.octave)" }) -join '|'
}
foreach ($bar in 14..19) {
    if ((Get-Pitches $generated $bar) -cne (Get-Pitches $reference $bar)) {
        throw "Violin pitch mismatch at bar $bar"
    }
}
foreach ($item in @(
    @{path='//octave-shift';count=2},
    @{path='//wedge';count=16},
    @{path='//dynamics/*';count=38},
    @{path='//trill-mark';count=16},
    @{path='//metronome';count=2},
    @{path='//rehearsal';count=2}
)) {
    if ($reference.SelectNodes($item.path).Count -ne $item.count -or $generated.SelectNodes($item.path).Count -ne $item.count) {
        throw "Notation count differs from Finale: $($item.path)"
    }
}
foreach ($bar in 1,25) {
    $path = "/score-partwise/part[1]/measure[@number='$bar']/direction/direction-type/metronome/per-minute"
    if ($generated.SelectSingleNode($path).InnerText -cne $reference.SelectSingleNode($path).InnerText) {
        throw "Metronome BPM differs from Finale at bar $bar"
    }
}
function Get-RepeatEvents([xml]$doc, [string]$element) {
    @($doc.SelectNodes("/score-partwise/part[1]/measure/barline/$element") | ForEach-Object {
        "$($_.ParentNode.ParentNode.number):$($_.ParentNode.location):$($_.direction)$($_.number)$($_.type)"
    }) -join '|'
}
foreach ($tag in 'repeat','ending') {
    if ((Get-RepeatEvents $generated $tag) -cne (Get-RepeatEvents $reference $tag)) {
        throw "Repeat or ending boundaries differ from Finale: $tag"
    }
}
if ($generated.SelectNodes('/score-partwise/part[position()>1]/measure/barline/ending').Count) {
    throw 'System endings must not be repeated on lower parts'
}
function Get-PartPath([xml]$doc, [string]$name) {
    $id = $doc.SelectSingleNode("/score-partwise/part-list/score-part[part-name='$name']").id
    "/score-partwise/part[@id='$id']"
}
function Get-WrittenPitches([xml]$doc, [string]$path, [int]$bar) {
    @($doc.SelectNodes("$path/measure[@number='$bar']/note/pitch") | ForEach-Object {
        "$($_.step):$([int]$_.alter):$($_.octave)"
    }) -join '|'
}
function Get-KeyChanges([xml]$doc, [string]$path) {
    @($doc.SelectNodes("$path/measure/attributes/key/fifths") | ForEach-Object {
        "$($_.ParentNode.ParentNode.ParentNode.number):$($_.InnerText)"
    }) -join '|'
}
if ($NativeScore) {
    $zip = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $NativeScore).ProviderPath)
    try {
        $entry = $zip.Entries | Where-Object Name -Like '*.mscx' | Select-Object -First 1
        if (!$entry) { throw 'Saved Reprise score contains no .mscx' }
        $reader = [IO.StreamReader]::new($entry.Open())
        try { $native = [xml]$reader.ReadToEnd() }
        finally { $reader.Dispose() }
    } finally { $zip.Dispose() }
    $semitones = @{C=0; D=2; E=4; F=5; G=7; A=9; B=11}
    $tpcs = @{C=14; D=16; E=18; F=13; G=15; A=17; B=19}
}
foreach ($instrument in @(
    @{name='Clarinet in B-flat'; diatonic=-1; chromatic=-2; keys='1:2|13:1'; program=72; sound='wind.reed.clarinet.bflat'; staff=3},
    @{name='Horn in F'; diatonic=-4; chromatic=-7; keys='1:1'; program=61; sound='brass.french-horn'; staff=4}
)) {
    $name = $instrument.name
    $part = Get-PartPath $generated $name
    $refPart = Get-PartPath $reference $name
    foreach ($case in @(@{doc=$generated; part=$part}, @{doc=$reference; part=$refPart})) {
        $transposes = $case.doc.SelectNodes("$($case.part)/measure/attributes/transpose")
        if ($transposes.Count -ne 1 -or $transposes[0].ParentNode.ParentNode.number -ne '1' -or
            [int]$transposes[0].diatonic -ne $instrument.diatonic -or
            [int]$transposes[0].chromatic -ne $instrument.chromatic -or
            $transposes[0].SelectSingleNode('octave-change')) {
            throw "$name has an incorrect written-to-sounding interval"
        }
        if ((Get-KeyChanges $case.doc $case.part) -cne $instrument.keys) {
            throw "$name has incorrect written key changes"
        }
    }
    $partInfo = $generated.SelectSingleNode("/score-partwise/part-list/score-part[part-name='$name']")
    $refInfo = $reference.SelectSingleNode("/score-partwise/part-list/score-part[part-name='$name']")
    if ($partInfo.SelectNodes('score-instrument').Count -ne 1 -or
        $partInfo.SelectNodes('midi-instrument').Count -ne 1 -or
        $partInfo.'score-instrument'.id -cne $partInfo.'midi-instrument'.id -or
        $partInfo.'score-instrument'.'instrument-sound' -cne $instrument.sound -or
        [int]$partInfo.'midi-instrument'.'midi-program' -ne $instrument.program -or
        [int]$refInfo.'midi-instrument'.'midi-program' -ne $instrument.program) {
        throw "$name has an incorrect instrument sound or MIDI program"
    }
    if ($NativeScore) {
        $staffId = $instrument.staff
        $partInstrument = $native.SelectSingleNode("/museScore/Score/Part[$staffId]/Instrument")
        if (!$partInstrument -or $partInstrument.instrumentId -cne $instrument.sound -or
            [int]$partInstrument.transposeDiatonic -ne $instrument.diatonic -or
            [int]$partInstrument.transposeChromatic -ne $instrument.chromatic -or
            [int]$partInstrument.SelectSingleNode('Channel/program').GetAttribute('value') -ne ($instrument.program - 1)) {
            throw "$name playback instrument is incorrect after saving in Reprise"
        }
        $notes = $native.SelectNodes("/museScore/Score/Staff[@id='$staffId']/Measure/voice/Chord/Note")
        $referenceNotes = $reference.SelectNodes("$refPart/measure/note/pitch")
        if ($notes.Count -ne $referenceNotes.Count) { throw "$name note count differs after saving" }
        for ($i=0; $i -lt $notes.Count; ++$i) {
            $r = $referenceNotes[$i]
            $note = $notes[$i]
            $step = [string]$r.step
            $expectedPitch = 12 * (1 + [int]$r.octave) + $semitones[$step] + [int]$r.alter + $instrument.chromatic
            $actualTpc = if ($null -ne $note.tpc2) { [int]$note.tpc2 } else { [int]$note.tpc }
            if ([int]$note.pitch -ne $expectedPitch -or $actualTpc -ne ($tpcs[$step] + 7 * [int]$r.alter)) {
                throw "$name has incorrect saved sounding pitch or written spelling at note $i"
            }
        }
    }
    foreach ($bar in 1..32) {
        if ((Get-WrittenPitches $generated $part $bar) -cne (Get-WrittenPitches $reference $refPart $bar)) {
            throw "$name written pitch differs from Finale at bar $bar"
        }
    }
}
if ($generated.SelectNodes('//transpose').Count -ne 2) {
    throw 'Only the clarinet and horn should have transpose metadata'
}
"PASS Finale 7-part import notation, written pitches, playback transposition and instrument sound ($($watch.ElapsedMilliseconds) ms helper wall time)"
