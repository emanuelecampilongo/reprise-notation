# SPDX-License-Identifier: GPL-3.0-only
[CmdletBinding()]
param(
 [Parameter(Mandatory)][string]$BaseStage,
 [Parameter(Mandatory)][string]$VariantAssets,
 [Parameter(Mandatory)][string]$OutputDirectory,
 [string]$MakePri = 'C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\makepri.exe'
)
$ErrorActionPreference='Stop'
$base=(Resolve-Path -LiteralPath $BaseStage).Path
$variants=(Resolve-Path -LiteralPath $VariantAssets).Path
$out=[IO.Path]::GetFullPath($OutputDirectory)
if(Test-Path -LiteralPath $out){throw 'OutputDirectory must be fresh'}
foreach($src in @($base,$variants)){ if($out.StartsWith($src.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'OutputDirectory must be outside input trees'} }
$sig=Get-AuthenticodeSignature -LiteralPath $MakePri
if($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'CN=Microsoft Corporation,'){throw 'MakePri must be valid Microsoft executable'}
$manifest=Join-Path $base 'AppxManifest.xml'
[xml]$m=Get-Content -LiteralPath $manifest -Raw
$id=$m.Package.Identity.Name
if($id -ne 'EmanueleCampilongo.RepriseNotation'){throw "Unexpected identity: $id"}
$app=$m.Package.Applications.Application
if($app.Id -ne 'RepriseNotation' -or $app.VisualElements.Square44x44Logo -ne 'Assets\Logo44.png'){throw 'Unexpected application contract'}
# Index only PNG resources. Including the desktop-shortcut ICO makes Windows
# serialize an indirect ms-resource icon reference that can render as a blank page.
# The ICO must remain in the final package as an ordinary file.
$shortcut=@($m.SelectNodes('//*[local-name()="Shortcut"]'))
if($shortcut.Count -ne 1 -or $shortcut[0].Icon -ne 'Assets\RepriseAppIcon.ico'){throw 'Unexpected desktop shortcut icon'}
$shortcutIcon=Join-Path $base $shortcut[0].Icon
if(-not (Test-Path -LiteralPath $shortcutIcon -PathType Leaf)){throw 'Missing desktop shortcut ICO'}
$baseNames=@('Logo150.png','Logo44.png','Logo50.png','mscx.png','mscz.png')
$expected=@{}
foreach($n in 16,20,24,30,32,36,40,48,60,64,72,80,96,256){foreach($f in '','UNPLATED','LIGHTUNPLATED'){$suffix=if($f){'_altform-'+$f.ToLowerInvariant()}else{''};$expected["Logo44.targetsize-${n}${suffix}.png"]=@{TargetSize=[string]$n;AlternateForm=$f}}}
$actual=@(Get-ChildItem -LiteralPath $variants -File | Select-Object -ExpandProperty Name)
if($actual.Count -ne 42 -or @(Compare-Object @($expected.Keys) $actual).Count){throw 'Unexpected variant names'}
Add-Type -AssemblyName System.Drawing
foreach($name in $actual){$im=[Drawing.Bitmap]::new((Join-Path $variants $name));try{ $n=[int]$expected[$name].TargetSize;if($im.Width -ne $n -or $im.Height -ne $n -or $im.GetPixel(0,0).A -ne 0){throw "Invalid dimensions/alpha: $name"} }finally{$im.Dispose()}}
$mirror=Join-Path $out 'mirror'
New-Item -ItemType Directory -Path "$mirror\Assets" | Out-Null
Copy-Item -LiteralPath $manifest -Destination $mirror
foreach($n in $baseNames){Copy-Item -LiteralPath (Join-Path "$base\Assets" $n) -Destination "$mirror\Assets"}
foreach($n in $actual){Copy-Item -LiteralPath (Join-Path $variants $n) -Destination "$mirror\Assets"}
foreach($n in @('AppxManifest.xml')+@($baseNames|ForEach-Object{"Assets\$_"})){if((Get-FileHash -LiteralPath (Join-Path $base $n)).Hash -ne (Get-FileHash -LiteralPath (Join-Path $mirror $n)).Hash){throw "Changed base file $n"}}
& $MakePri createconfig /cf "$out\priconfig.xml" /dq en-US
if($LASTEXITCODE){throw "createconfig $LASTEXITCODE"}
& $MakePri new /pr $mirror /cf "$out\priconfig.xml" /mn "$mirror\AppxManifest.xml" /of "$out\resources.pri" /il "$out\pri-index-log.xml"
if($LASTEXITCODE){throw "new $LASTEXITCODE"}
& $MakePri dump /if "$out\resources.pri" /of "$out\pri-dump.xml" /dt detailed
if($LASTEXITCODE){throw "dump $LASTEXITCODE"}
[xml]$d=Get-Content -LiteralPath "$out\pri-dump.xml" -Raw
$maps=@($d.SelectNodes('//ResourceMap'))
if($maps.Count -ne 1 -or $maps[0].name -ne $id -or $maps[0].primary -ne 'true'){throw 'Unexpected resource map'}
$nodes=@($maps[0].SelectNodes('ResourceMapSubtree[@name="Files"]/ResourceMapSubtree[@name="Assets"]/NamedResource'))
if($nodes.Count -ne 5 -or @(Compare-Object $baseNames @($nodes|ForEach-Object{$_.name})).Count){throw 'Unexpected asset resources'}
if(@($maps[0].SelectNodes('.//NamedResource')).Count -ne 6){throw 'Unexpected named resources'}
$logo=$nodes|Where-Object {$_.name -eq 'Logo44.png'}
$candidates=@($logo.SelectNodes('Candidate'))
if($candidates.Count -ne 43 -or @($candidates | Where-Object {$_.Value -eq 'Assets\Logo44.png'}).Count -ne 1){throw 'Missing base or variant candidates'}
$seen=@{}
foreach($c in $candidates){if($c.type -ne 'Path'){throw 'Candidate must be a path'}; $rel=[string]$c.Value;if($rel -eq 'Assets\Logo44.png'){if(@($c.SelectNodes('QualifierSet/Qualifier')).Count -ne 0){throw 'Base candidate is not neutral'};continue};$name=[IO.Path]::GetFileName($rel);if($rel -ne "Assets\$name" -or -not $expected.ContainsKey($name) -or $seen.ContainsKey($name)){throw "Unexpected or duplicate candidate $rel"};$q=@{};foreach($qual in $c.SelectNodes('QualifierSet/Qualifier')){$q[$qual.name]=[string]$qual.value};$ex=$expected[$name];if($q.TargetSize -ne $ex.TargetSize -or [string]$q.AlternateForm -ne $ex.AlternateForm -or $q.Count -ne $(if($ex.AlternateForm){2}else{1})){throw "Qualifier mismatch $rel"};$seen[$name]=$true}
if($seen.Count -ne 42){throw 'Incomplete candidate coverage'}
[ordered]@{PackageIdentity=$id;ManifestSha256=(Get-FileHash $manifest).Hash;ResourceMap=$maps[0].name;NamedResources=6;DesktopShortcutIconIndexed=$false;DesktopShortcutIconSha256=(Get-FileHash -LiteralPath $shortcutIcon).Hash;Logo44Candidates=43;TargetSizeCandidates=$seen.Count;ResourcesPriSha256=(Get-FileHash "$out\resources.pri").Hash;BaseFilesByteIdentical=$true;MakePriVersion=(Get-Item $MakePri).VersionInfo.FileVersion;VariantFiles=@($actual|Sort-Object)}|ConvertTo-Json -Depth 4|Set-Content -LiteralPath "$out\resource-index-audit.json" -Encoding UTF8
Write-Output 'PASS: 42 qualified candidates + one neutral base; 6 named resources; desktop shortcut ICO excluded from PRI; exact package identity; unchanged base files.'
