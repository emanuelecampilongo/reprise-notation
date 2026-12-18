param(
    [Parameter(Mandatory)][string]$MusxdomSource,
    [string]$ApprovedHelper
)
$ErrorActionPreference = 'Stop'
function Check($condition, [string]$name) {
    if (!$condition) { throw "FAIL $name" }
    "PASS $name"
}
Check ((& git -C $MusxdomSource rev-parse HEAD).Trim() -eq 'dcc858ddc61a4600a762798d18344d057c872868') 'pinned musxdom'
$fixture = Join-Path $MusxdomSource 'tests/data/tied_chords.enigmaxml'
$hash = '50E48C165D4692B203548D0B76AE931991C7BD93C3C3FB61C233AA8C4203E5AB'
Check ((Get-FileHash -LiteralPath $fixture).Hash -eq $hash) 'pinned public XML fixture'
function New-RepeatFixture([string]$trigger) {
    [xml]$dom = Get-Content -LiteralPath $fixture -Raw
    $measures = $dom.SelectNodes("//*[local-name()='measSpec']")
    if ($measures.Count -ne 2) { throw 'Fixture no longer has two bars' }
    $uri = $dom.DocumentElement.NamespaceURI
    [void]$measures[0].AppendChild($dom.CreateElement('forRepBar', $uri))
    $measures[0].SelectSingleNode("*[local-name()='barline']").InnerText = 'double'
    [void]$measures[1].AppendChild($dom.CreateElement('bacRepBar', $uri))
    if ($trigger -ne 'untilPass') {
        [void]$measures[1].AppendChild($dom.CreateElement('barEnding', $uri))
        [void]$measures[1].AppendChild($dom.CreateElement('txtRepeats', $uri))
    }
    $repeat = $dom.CreateElement('repeatBack', $uri)
    $repeat.SetAttribute('cmper','2')
    foreach ($pair in @(@('actuate','3'),@('trigger',$trigger))) {
        $element = $dom.CreateElement($pair[0], $uri); $element.InnerText = $pair[1]
        [void]$repeat.AppendChild($element)
    }
    [void]$measures[1].ParentNode.AppendChild($repeat)
    $raw = [Text.Encoding]::UTF8.GetBytes($dom.OuterXml)
    $plain = [IO.MemoryStream]::new()
    $gzip = [IO.Compression.GZipStream]::new($plain, [IO.Compression.CompressionLevel]::Optimal, $true)
    $gzip.Write($raw,0,$raw.Length); $gzip.Dispose()
    $packed = $plain.ToArray(); $plain.Dispose()
    # Existing MIT score_encoder.h format, using derived public fixture bytes only.
    $state = 0L
    for ($i=0; $i -lt $packed.Length; $i++) {
        if ($i % 0x20000 -eq 0) { $state = 0x28006d45L }
        $state = ($state * 0x41c64e6dL + 0x3039) -band 0xffffffffL
        $u = $state -shr 16
        $packed[$i] = $packed[$i] -bxor (($u + [Math]::Floor($u/255)) -band 255)
    }
    $zipBytes = [IO.MemoryStream]::new()
    $zip = [IO.Compression.ZipArchive]::new($zipBytes, [IO.Compression.ZipArchiveMode]::Create, $true)
    $entry = $zip.CreateEntry('score.dat').Open()
    $entry.Write($packed,0,$packed.Length); $entry.Dispose(); $zip.Dispose()
    $result = $zipBytes.ToArray(); $zipBytes.Dispose()
    return ,$result
}
$standard = New-RepeatFixture untilPass
$custom = New-RepeatFixture onPass
Check ($standard.Length -gt 100 -and $custom.Length -gt 100 -and $standard[0] -eq 0x50 -and $custom[1] -eq 0x4b) 'synthetic review archives built in memory'
if (!$ApprovedHelper) { 'SOURCE ONLY: no native converter or import run'; return }
function Convert-Repeat([byte[]]$bytes) {
    $i = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $ApprovedHelper).Path)
    $i.UseShellExecute = $false
    $i.RedirectStandardInput = $true; $i.RedirectStandardOutput = $true; $i.RedirectStandardError = $true
    $p = [Diagnostics.Process]::Start($i)
    try {
        $out = $p.StandardOutput.ReadToEndAsync(); $err = $p.StandardError.ReadToEndAsync()
        $p.StandardInput.BaseStream.Write($bytes,0,$bytes.Length); $p.StandardInput.BaseStream.Close()
        if (!$p.WaitForExit(20000)) { $p.Kill(); $p.WaitForExit(); throw 'Converter timeout' }
        if ($p.ExitCode -ne 0) { throw $err.Result }
        return [xml]$out.Result
    } finally { $p.Dispose() }
}
$straight = Convert-Repeat $standard
$r = '/score-partwise/part[1]/measure'
Check ($straight.SelectNodes("$r[@number='1']/barline[@location='left']/repeat[@direction='forward']").Count -eq 1) 'forward repeat at first bar start'
Check ($straight.SelectNodes("$r[@number='1']/barline[@location='right']/bar-style[text()='light-light']").Count -eq 1) 'double barline at first bar end'
Check ($straight.SelectNodes("$r[@number='2']/barline[@location='right']/repeat[@direction='backward' and @times='3']").Count -eq 1) 'three-pass conventional repeat at second bar end'
Check ($straight.SelectNodes("//tie[@type='start']").Count -gt 0 -and $straight.SelectNodes("//tie[@type='stop']").Count -gt 0) 'pre-existing ties retained'
$unsupported = Convert-Repeat $custom
Check ($unsupported.SelectNodes("//repeat[@direction='backward']").Count -eq 0) 'no fabricated finite playback for on-pass jump'
$loss = $unsupported.SelectSingleNode("//miscellaneous-field[@name='repriseImportLoss']").InnerText
foreach($name in 'custom-backward-repeat-not-preserved','repeat-endings-not-preserved','repeat-text-markers-and-jumps-not-preserved') {
    Check (($loss -split ';') -ccontains $name) "reports $name"
}
