param(
    [Parameter(Mandatory)][string]$ApprovedHelper,
    [Parameter(Mandatory)][string]$Fixture,
    [Parameter(Mandatory)][ValidatePattern('^[a-f0-9]{64}$')][string]$FixtureSha256,
    [string]$UpperName = 'Voice',
    [string]$GroupName = 'Piano',
    [string]$GroupAbbreviation = 'Pno.'
)
$ErrorActionPreference = 'Stop'
function Check($condition, [string]$name) {
    if (!$condition) { throw "FAIL $name" }
    "PASS $name"
}
Check ((Get-FileHash -LiteralPath $Fixture).Hash -eq $FixtureSha256) 'verified source fixture'
$i = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $ApprovedHelper).Path)
$i.UseShellExecute = $false
$i.RedirectStandardInput = $true
$i.RedirectStandardOutput = $true
$i.RedirectStandardError = $true
$i.StandardOutputEncoding = [Text.UTF8Encoding]::new($false,$true)
$p = [Diagnostics.Process]::Start($i)
try {
    $out = $p.StandardOutput.ReadToEndAsync()
    $err = $p.StandardError.ReadToEndAsync()
    $inputBytes = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Fixture).Path)
    $p.StandardInput.BaseStream.Write($inputBytes, 0, $inputBytes.Length)
    $p.StandardInput.BaseStream.Close()
    if (!$p.WaitForExit(20000)) { $p.Kill(); $p.WaitForExit(); throw 'Converter timeout' }
    Check ($p.ExitCode -eq 0) "helper converts source ($($err.Result.Trim()))"
    [xml]$xml = $out.Result
} finally {
    $p.Dispose()
}
Check ($xml.SelectNodes('/score-partwise/part').Count -eq 2) 'keeps Voice and two-staff Piano as two instruments'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[1]/part-name').InnerText -ceq $UpperName) 'retains explicit staff name'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[2]/part-name').InnerText -ceq $GroupName) 'uses source group name once'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[2]/part-abbreviation').InnerText -ceq $GroupAbbreviation) 'retains group abbreviation'
Check ($xml.SelectNodes('/score-partwise/part-list/score-part[@id="P3"]').Count -eq 0) 'does not invent Staff 3'
$pianoPath = '/score-partwise/part[@id="P2"]'
Check ($xml.SelectSingleNode("$pianoPath/measure[1]/attributes/staves").InnerText -eq '2') 'Piano declares two staves'
$attr = $xml.SelectSingleNode("$pianoPath/measure[1]/attributes")
Check ($attr.SelectSingleNode('clef[@number="1"]/sign').InnerText -eq 'G' -and
       $attr.SelectSingleNode('clef[@number="2"]/sign').InnerText -eq 'F') 'each staff retains its own clef'
Check ($attr.SelectSingleNode('part-symbol').InnerText -eq 'brace') 'single centered instrument label across a grand-staff brace'
$upper = $xml.SelectNodes("$pianoPath/measure/note[staff='1']/voice") | ForEach-Object InnerText | Sort-Object -Unique
$lower = $xml.SelectNodes("$pianoPath/measure/note[staff='2']/voice") | ForEach-Object InnerText | Sort-Object -Unique
Check ($upper.Count -ge 1 -and $lower.Count -ge 1 -and !($upper | Where-Object { $_ -in $lower })) 'staves retain separate voices'
Check ($xml.SelectNodes("$pianoPath/measure/backup[duration > 0]").Count -ge 1) 'MusicXML cursor rewinds before lower staff'
Check ($xml.SelectNodes('/score-partwise/part/measure[last()]/barline[@location="right"]/bar-style[text()="light-heavy"]').Count -eq 2) 'final barline option applies to both parts'
Check ($xml.SelectNodes('/score-partwise/part/measure[position() < last()]/barline[@location="right"]/bar-style[text()="light-heavy"]').Count -eq 0) 'does not add final barlines to earlier measures'
Check ($xml.SelectNodes('//beam[@number="1" and text()="begin"]').Count -gt 0 -and
       $xml.SelectNodes('//beam[@number="1" and text()="begin"]').Count -eq
       $xml.SelectNodes('//beam[@number="1" and text()="end"]').Count) 'written primary beam groups have explicit balanced boundaries'
$subtitle = $xml.SelectSingleNode('/score-partwise/identification/miscellaneous/miscellaneous-field[@name="repriseFinaleSubtitle"]')
if ($subtitle) {
    $credit = $xml.SelectSingleNode('/score-partwise/credit[@page="1" and credit-type="subtitle"]/credit-words')
    $pageHeight = $xml.SelectSingleNode('/score-partwise/defaults/page-layout/page-height')
    Check ($credit -and $pageHeight -and $credit.InnerText -ceq $subtitle.InnerText -and
           [double]$credit.GetAttribute('default-y') -gt [double]$pageHeight.InnerText / 2) 'explicit Finale subtitle is a top-of-page MusicXML credit'
}
Check ((Get-FileHash -LiteralPath $Fixture).Hash -eq $FixtureSha256) 'original fixture unchanged'
