param(
    [Parameter(Mandatory=$true)][string]$MusxdomSource,
    [string]$ApprovedHelper,
    [string]$SchemaDirectory,
    [string]$PriorLayersMusicXml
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
    beam_stubs = 'F2622F4F445485A02C203F466A9ED12FB36C710BA09C66071CCAE79468B5BBC7'
    independent_timesig = '347AD81A47B18539030C0807B536BBA30BBF4014346D4603BE28AEAEEA353A1D'
    'timesig-inddisp' = '6DB719CECD91872DE3FCD42A3F708A5A34ED918753E48B354A59CBC0A39FE239'
    layers = 'AA6AD78DA64BC38F143E0B656F5C3E4A6F9A7DE4C666BB6D405ADA8B14888EDB'
    tied_chords = '163A7958E63AB7DE2A228792E1CC6A16E02EA4C0E922E4D36DCD45D832A395DC'
}
foreach ($name in $hashes.Keys) {
    Check ((Get-FileHash -LiteralPath (Join-Path $fixtureDir "$name.musx")).Hash -eq $hashes[$name]) "$name fixture hash"
}
[xml]$source = Get-Content -LiteralPath (Join-Path $fixtureDir 'beam_stubs.enigmaxml') -Raw
$expect = [ordered]@{'2'='3/8'; '3'='3/8'; '4'='2+2+3/8'; '5'='3+2+2/8'; '6'='2+2+3/8'; '7'='3+2+2/8'; '10'='6/8'}
foreach ($id in $expect.Keys) {
    $spec = $source.SelectSingleNode("//*[local-name()='measSpec' and @cmper='$id']")
    Check ($null -ne $spec) "beam_stubs source measure $id"
    $beats = [int]$spec.beats
    $beatEdu = [int]$spec.divbeat
    if ($spec.SelectSingleNode("*[local-name()='altNumTsig']")) {
        $upper = $source.SelectSingleNode("//*[local-name()='timeUpper' and @cmper='$beats']")
        $actual = (($upper.tudata | ForEach-Object { [string]$_.integer }) -join '+') + '/8'
        Check ($beatEdu -eq 512 -and $actual -eq $expect[$id]) "beam_stubs source grouping $id = $actual"
    } else {
        $eighths = ($beats * $beatEdu) / 512
        Check ("$eighths/8" -eq $expect[$id]) "beam_stubs source duration $id = $eighths/8"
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
        return $r
    } finally { $p.Dispose() }
}
function Read-MusicXml($result, $name) {
    Check ($result.Code -eq 0 -and $result.MusicXml) "$name converts to MusicXML: $($result.ErrorText)" | Write-Host
    $reader = [Xml.XmlReader]::Create([IO.StringReader]::new($result.MusicXml), $xmlSettings)
    try { while ($reader.Read()) {} } finally { $reader.Dispose() }
    [xml]$result.MusicXml
}
$xml = Read-MusicXml (Convert-Fixture beam_stubs) beam_stubs
foreach ($id in $expect.Keys) {
    $measure = $xml.SelectSingleNode("/score-partwise/part[1]/measure[@number='$id']")
    $ts = $measure.SelectSingleNode('attributes/time')
    Check (($ts.beats + '/' + $ts.'beat-type') -eq $expect[$id]) "measure $id emitted $($expect[$id])"
    Check ($measure.SelectNodes('attributes/time/beat-type').Count -eq 1) "measure $id emits one compatible denominator"
}
foreach ($name in 'independent_timesig','timesig-inddisp') {
    $result = Convert-Fixture $name
    Check ($result.Code -eq 2 -and !$result.MusicXml -and $result.ErrorText -match 'independent staff meter') "$name rejects independent bar lengths with no partial output"
}
$layers = Read-MusicXml (Convert-Fixture layers) layers
Check ($layers.SelectNodes('//part').Count -eq 2) 'ordinary two-staff fixture still converts'
if ($PriorLayersMusicXml) {
    [xml]$prior = Get-Content -LiteralPath $PriorLayersMusicXml -Raw
    foreach ($xpath in '//note','//backup','//forward') {
        $current = ($layers.SelectNodes($xpath) | ForEach-Object OuterXml) -join ','
        $original = ($prior.SelectNodes($xpath) | ForEach-Object OuterXml) -join ','
        Check ($current -ceq $original) "layers unchanged for $xpath"
    }
}
$ties = Read-MusicXml (Convert-Fixture tied_chords) tied_chords
$bars = $ties.SelectNodes('/score-partwise/part[1]/measure')
Check ($bars.Count -eq 2) 'tied_chords has two measure results'
foreach ($name in 'divisions','key','time','clef') {
    Check ($null -ne $bars[0].SelectSingleNode("attributes/$name")) "tied_chords initial $name emitted"
    Check ($null -eq $bars[1].SelectSingleNode("attributes/$name")) "tied_chords redundant $name omitted"
}
Check ($ties.SelectNodes('//tie[@type="start"]').Count -gt 0 -and $ties.SelectNodes('//tie[@type="stop"]').Count -gt 0) 'tied chord endpoints still export'
