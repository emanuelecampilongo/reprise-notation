param(
    [Parameter(Mandatory=$true)][string]$ApprovedHelper,
    [Parameter(Mandatory=$true)][string]$OwnerApprovedScratchFixture,
    [Parameter(Mandatory=$true)][string]$SchemaDirectory,
    [string]$BaselineHelper
)
$ErrorActionPreference = 'Stop'
function Check($condition, [string]$label) {
    if (!$condition) { throw "FAIL $label" }
    Write-Host "PASS $label"
}
$pin='1F5FDE14B51EFCC8ABB32CAF4E5EAFE7D233DF1BF2A6789F7D0A0A328554FAE3'
Check ((Get-FileHash -LiteralPath $OwnerApprovedScratchFixture).Hash -eq $pin) 'approved scratch fixture hash'
$bytes=[IO.File]::ReadAllBytes($OwnerApprovedScratchFixture)
$settings=[Xml.XmlReaderSettings]::new()
$settings.XmlResolver=$null; $settings.DtdProcessing=[Xml.DtdProcessing]::Prohibit
$settings.ValidationType=[Xml.ValidationType]::Schema
$settings.Schemas.XmlResolver=$null
[void]$settings.Schemas.Add('http://www.w3.org/XML/1998/namespace',(Join-Path $SchemaDirectory 'xml.xsd'))
[void]$settings.Schemas.Add('http://www.w3.org/1999/xlink',(Join-Path $SchemaDirectory 'xlink.xsd'))
[void]$settings.Schemas.Add($null,(Join-Path $SchemaDirectory 'musicxml.xsd'))
$settings.Schemas.Compile()
function Convert-Score([string]$exe) {
    $proc=[Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $exe).Path)
    $proc.UseShellExecute=$false; $proc.RedirectStandardInput=$true
    $proc.RedirectStandardOutput=$true; $proc.RedirectStandardError=$true
    $p=[Diagnostics.Process]::Start($proc)
    try {
        $out=$p.StandardOutput.ReadToEndAsync(); $err=$p.StandardError.ReadToEndAsync()
        $p.StandardInput.BaseStream.Write($bytes,0,$bytes.Length)
        $p.StandardInput.BaseStream.Close()
        if (!$p.WaitForExit(20000)) { $p.Kill(); $p.WaitForExit(); throw 'helper timeout' }
        Check ($p.ExitCode -eq 0 -and !$err.Result -and $out.Result) 'binary stdin/stdout conversion'
        $reader=[Xml.XmlReader]::Create([IO.StringReader]::new($out.Result),$settings)
        try { while ($reader.Read()) {} } finally { $reader.Dispose() }
        [xml]$out.Result
    } finally { $p.Dispose() }
}
$doc=Convert-Score $ApprovedHelper
$tempo=$doc.SelectNodes('//direction[sound/@tempo]')
Check ($tempo.Count -eq 1 -and $tempo[0].ParentNode.number -eq '1' -and $tempo[0].ParentNode.ParentNode.id -eq 'P1' -and !$tempo[0].offset) 'one global tempo at measure 1 onset'
Check ($tempo[0].'direction-type'.words -ceq 'Allegro con brio' -and [double]$tempo[0].sound.tempo -eq 228) 'tempo text and dotted-quarter 152 -> quarter 228'
$ff=$doc.SelectSingleNode('/score-partwise/part[@id="P2"]/measure[@number="1"]/direction[direction-type/dynamics/ff]')
$p=$doc.SelectSingleNode('/score-partwise/part[@id="P2"]/measure[@number="2"]/direction[direction-type/dynamics/p]')
Check ($ff -and $p -and !$ff.offset -and !$p.offset -and $doc.SelectNodes('//direction-type/dynamics').Count -eq 2) 'semantic ff and p on exactly the original staff and measure onset'
Check ([Math]::Round([double]$ff.sound.dynamics*0.9) -eq 112 -and [Math]::Round([double]$p.sound.dynamics*0.9) -eq 49) 'explicit dynamics playback velocities'
if ($BaselineHelper) {
    $baseline=Convert-Score $BaselineHelper
    foreach($part in '//note','//backup','//forward') {
        $before=($baseline.SelectNodes($part)|ForEach-Object OuterXml)-join '|'
        $after=($doc.SelectNodes($part)|ForEach-Object OuterXml)-join '|'
        Check ($before -ceq $after) "unchanged $part"
    }
}
Check ((Get-FileHash -LiteralPath $OwnerApprovedScratchFixture).Hash -eq $pin) 'scratch fixture remains unchanged'
