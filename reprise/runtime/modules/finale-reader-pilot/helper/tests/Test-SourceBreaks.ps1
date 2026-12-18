param([Parameter(Mandatory=$true)][string]$MusxdomSource,[string]$ApprovedHelper,[string]$OwnerApprovedScratchFixture)
$ErrorActionPreference='Stop'
function Check($condition,[string]$name) { if (!$condition) { throw "FAIL $name" }; Write-Host "PASS $name" }
Check ((& git -C $MusxdomSource rev-parse HEAD).Trim() -eq 'dcc858ddc61a4600a762798d18344d057c872868') 'pinned source'
$dir=Join-Path $MusxdomSource 'tests/data'
$known=@{part_page='0B4D9521182F3A0E001A75DFC778BEB84E8CFABB46136FBDC56864CEFD5BB68A';page_text='E2E145519CE20C98C86C8F2442CA503F0CAD3B7E1F58F16FB39D453E556769D6'}
foreach($name in $known.Keys) { Check ((Get-FileHash -LiteralPath (Join-Path $dir "$name.musx")).Hash -eq $known[$name]) "$name fixture hash" }
function Base-Records([xml]$doc,[string]$tag) { $doc.SelectNodes("//*[local-name()='$tag' and (not(@part) or @part='0')]") }
[xml]$src=Get-Content -LiteralPath (Join-Path $dir 'part_page.enigmaxml') -Raw
Check (((Base-Records $src 'staffSystemSpec'|ForEach-Object startMeas)-join ',') -eq '1,4,8,12,16,20,24,28,32,36,40,44,48,52,56,60,64,68,72,76,80,84,88,92,96,100') '26 score system starts'
Check (((Base-Records $src 'pageSpec'|ForEach-Object firstSystem)-join ',') -eq '1,9,17,25') 'four score pages'
[xml]$src=Get-Content -LiteralPath (Join-Path $dir 'page_text.enigmaxml') -Raw
Check (((Base-Records $src 'pageSpec'|ForEach-Object firstSystem)-join ',') -eq '-1,1,-1') 'blank pages have no score system anchor'
if (!$ApprovedHelper) { 'SOURCE ONLY: converter not executed.'; return }
function Convert-Fixture([string]$file,[string]$hash) {
    Check ((Get-FileHash -LiteralPath $file).Hash -eq $hash) 'approved input hash'
    $bytes=[IO.File]::ReadAllBytes($file)
    $info=[Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $ApprovedHelper).Path)
    $info.UseShellExecute=$false; $info.RedirectStandardInput=$true
    $info.RedirectStandardOutput=$true; $info.RedirectStandardError=$true
    $p=[Diagnostics.Process]::Start($info)
    try {
        $stdout=$p.StandardOutput.ReadToEndAsync(); $stderr=$p.StandardError.ReadToEndAsync()
        $p.StandardInput.BaseStream.Write($bytes,0,$bytes.Length)
        $p.StandardInput.BaseStream.Close()
        if (!$p.WaitForExit(30000)) { $p.Kill(); $p.WaitForExit(); throw 'helper timeout' }
        Check ($p.ExitCode -eq 0 -and !$stderr.Result -and $stdout.Result) 'binary stdin/stdout conversion'
        Check ((Get-FileHash -LiteralPath $file).Hash -eq $hash) 'input unchanged'
        [xml]$stdout.Result
    } finally { $p.Dispose() }
}
$doc=Convert-Fixture (Join-Path $dir 'part_page.musx') $known.part_page
$pageMeasures=($doc.SelectNodes('//print[@new-page="yes"]')|ForEach-Object {$_.ParentNode.number})-join ','
$systemMeasures=($doc.SelectNodes('//print[@new-system="yes"]')|ForEach-Object {$_.ParentNode.number})-join ','
Check ($pageMeasures -eq '32,64,96') 'three exact noninitial page edges'
Check ($systemMeasures -eq '4,8,12,16,20,24,28,36,40,44,48,52,56,60,68,72,76,80,84,88,92,100') 'remaining boundaries are ordinary system breaks'
Check ($doc.SelectNodes('/score-partwise/part[position()>1]/measure/print').Count -eq 0 -and $doc.SelectNodes('//defaults|//credit').Count -eq 0) 'only score-global breaks, without page geometry or credits'
$doc=Convert-Fixture (Join-Path $dir 'page_text.musx') $known.page_text
Check ($doc.SelectNodes('//print|//credit').Count -eq 0 -and $doc.SelectSingleNode('//miscellaneous-field[@name="repriseImportLoss"]').InnerText -match 'unresolved-score-page-breaks') 'blank pages not invented; omission reported'
if ($OwnerApprovedScratchFixture) {
    $doc=Convert-Fixture $OwnerApprovedScratchFixture '1F5FDE14B51EFCC8ABB32CAF4E5EAFE7D233DF1BF2A6789F7D0A0A328554FAE3'
    $p=$doc.SelectNodes('//print')
    Check ($p.Count -eq 1 -and $p[0].'new-system' -eq 'yes' -and $p[0].ParentNode.number -eq '5') 'private fixture only stored system break at m5'
}
