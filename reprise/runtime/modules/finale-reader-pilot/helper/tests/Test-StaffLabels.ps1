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
Check ($xml.SelectNodes('/score-partwise/part').Count -eq 3) 'keeps one voice staff and two keyboard staves separate'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[1]/part-name').InnerText -ceq $UpperName) 'retains explicit staff name'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[2]/part-name').InnerText -ceq $GroupName) 'uses source group name once'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[2]/part-abbreviation').InnerText -ceq $GroupAbbreviation) 'retains group abbreviation'
Check ($xml.SelectSingleNode('/score-partwise/part-list/score-part[3]/part-name').GetAttribute('print-object') -ceq 'no') 'lower name remains hidden'
$start = $xml.SelectSingleNode('/score-partwise/part-list/part-group[@type="start"]')
$stop = $xml.SelectSingleNode('/score-partwise/part-list/part-group[@type="stop"]')
Check ($start.'group-symbol' -eq 'brace' -and $start.number -eq $stop.number -and
       $start.PreviousSibling.id -eq 'P1' -and $stop.PreviousSibling.id -eq 'P3') 'brace covers keyboard staves only'
Check ($xml.SelectSingleNode('//miscellaneous-field[@name="repriseImportLoss"]').InnerText -match 'staff-group-name-on-upper-staff-part-not-merged') 'reports structural grouping limit'
Check ((Get-FileHash -LiteralPath $Fixture).Hash -eq $FixtureSha256) 'original fixture unchanged'
