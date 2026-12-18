# SPDX-License-Identifier: MIT
param([Parameter(Mandatory)][string]$Corpus,[Parameter(Mandatory)][string]$Helper)
$ErrorActionPreference='Stop'
function Check($condition,[string]$label){if(!$condition){throw "FAIL $label"}; Write-Output "PASS $label"}
function ConvertMusx([byte[]]$data) {
 $i=[Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $Helper).Path)
 $i.UseShellExecute=$false; $i.RedirectStandardInput=$true; $i.RedirectStandardOutput=$true; $i.RedirectStandardError=$true
 $i.StandardOutputEncoding=[Text.UTF8Encoding]::new($false,$true); $i.CreateNoWindow=$true
 $p=[Diagnostics.Process]::Start($i)
 try {
  $o=$p.StandardOutput.ReadToEndAsync(); $e=$p.StandardError.ReadToEndAsync(); $p.StandardInput.BaseStream.Write($data,0,$data.Length); $p.StandardInput.Close()
  if(!$p.WaitForExit(20000)){$p.Kill(); throw 'Timeout'}; if($p.ExitCode){throw $e.Result}; return [xml]$o.Result
 } finally { $p.Dispose() }
}
function Wrap([xml]$xml) {
 $raw=[Text.Encoding]::UTF8.GetBytes($xml.OuterXml); $plain=[IO.MemoryStream]::new()
 $gzip=[IO.Compression.GZipStream]::new($plain,[IO.Compression.CompressionLevel]::Optimal,$true)
 $gzip.Write($raw,0,$raw.Length); $gzip.Dispose(); $packed=$plain.ToArray(); $plain.Dispose()
 $state=0L
 for($i=0;$i -lt $packed.Length;$i++){if($i%0x20000 -eq 0){$state=0x28006d45L}; $state=($state*0x41c64e6dL+0x3039)-band 0xffffffffL; $u=$state-shr 16; $packed[$i]=$packed[$i] -bxor (($u+[Math]::Floor($u/255))-band 255)}
 $ms=[IO.MemoryStream]::new(); $zip=[IO.Compression.ZipArchive]::new($ms,[IO.Compression.ZipArchiveMode]::Create,$true)
 $f=$zip.CreateEntry('score.dat').Open(); $f.Write($packed,0,$packed.Length); $f.Dispose(); $zip.Dispose(); $bytes=$ms.ToArray(); $ms.Dispose(); return ,$bytes
}
$key=Join-Path $Corpus 'tie_across_key.musx'
Check ((Get-FileHash -LiteralPath $key).Hash -eq '8AAF17AFDD13BC2684F533C1C333D8774CF71A6DBC8BA9FA3F209B22221EB15E') 'pinned key fixture'
$notes=ConvertMusx ([IO.File]::ReadAllBytes($key))
Check ($notes.SelectSingleNode('/score-partwise/part[1]/measure[@number="1"]/attributes/key/fifths').InnerText -eq '1') 'one sharp in first measure'
Check ($notes.SelectSingleNode('/score-partwise/part[1]/measure[@number="2"]/attributes/key/fifths').InnerText -eq '-4') 'four flats in second measure'
Check ($notes.SelectNodes('//tie[@type="start"]').Count -gt 0 -and $notes.SelectNodes('//tie[@type="stop"]').Count -gt 0) 'tie retained across key change'
$exFile=Join-Path $Corpus 'expdef.enigmaxml'
$base=Join-Path $Corpus 'tied_chords.enigmaxml'
Check ((Get-FileHash -LiteralPath $base).Hash -eq '50E48C165D4692B203548D0B76AE931991C7BD93C3C3FB61C233AA8C4203E5AB') 'pinned two-measure source'
Check ((Get-FileHash -LiteralPath $exFile).Hash -eq '1353DC0BAAC7FE48D8C253CD27A2C3891B97297692B3EC7F1498384F7F334312') 'pinned expression layout source'
[xml]$x=[IO.File]::ReadAllText($base); [xml]$example=[IO.File]::ReadAllText($exFile)
$other=$x.SelectSingleNode("/*/*[local-name()='others']"); $texts=$x.SelectSingleNode("/*/*[local-name()='texts']")
if(!$texts){$texts=$x.CreateElement('texts',$x.DocumentElement.NamespaceURI); [void]$x.DocumentElement.AppendChild($texts)}
$category=$x.SelectSingleNode("//*[local-name()='markingsCategory'][*[local-name()='categoryType']='tempoMarks']")
if(!$category){$category=$x.ImportNode($example.SelectSingleNode("//*[local-name()='markingsCategory' and @cmper='2']"),$true); if($x.SelectSingleNode("//*[local-name()='markingsCategory' and @cmper='2']")){$category.SetAttribute('cmper','92')}; [void]$other.AppendChild($category)}
$m=$other.SelectNodes("*[local-name()='measSpec']")
function Put($parent,[string]$name,[string]$value){
 $e=$parent.SelectSingleNode("*[local-name()='$name']"); if(!$e){$e=$x.CreateElement($name,$x.DocumentElement.NamespaceURI); [void]$parent.AppendChild($e)}; $e.InnerText=$value
}
foreach($j in 0,1){
 $id=90+$j; $num=[int]$m[$j].GetAttribute('cmper')
 if($x.SelectSingleNode("//*[(@cmper='$id' and (local-name()='textBlock' or local-name()='textExprDef')) or (@number='$id' and local-name()='expression')]")){throw 'Fixture ID conflict'}
 $e=$x.CreateElement('expression',$x.DocumentElement.NamespaceURI); $e.SetAttribute('number',[string]$id); $e.InnerText=@('Andante','Piu mosso')[$j]; [void]$texts.AppendChild($e)
 $block=$x.ImportNode($example.SelectSingleNode("//*[local-name()='textBlock' and @cmper='2']"),$true); $block.SetAttribute('cmper',[string]$id); Put $block 'textID' ([string]$id); [void]$other.AppendChild($block)
 $def=$x.ImportNode($example.SelectSingleNode("//*[local-name()='textExprDef' and @cmper='1']"),$true); $def.SetAttribute('cmper',[string]$id); Put $def 'categoryID' ($category.GetAttribute('cmper')); Put $def 'textIDKey' ([string]$id); Put $def 'value' (@('100','90')[$j]); Put $def 'auxdata1' (@('1024','1536')[$j]); [void]$other.AppendChild($def)
 $assign=$x.CreateElement('measExprAssign',$x.DocumentElement.NamespaceURI); $assign.SetAttribute('cmper',[string]$num)
 $existing=$other.SelectNodes("*[local-name()='measExprAssign' and @cmper='$num']"); $assign.SetAttribute('inci',[string]$existing.Count)
 Put $assign 'textExprID' ([string]$id); Put $assign 'staffAssign' '1'; Put $assign 'playbackStart' 'attach'
 if($j){Put $assign 'horzEduOff' '1024'}; [void]$other.AppendChild($assign); Put $m[$j] 'hasExpr' ''
}
$tempo=ConvertMusx (Wrap $x); $arr=$tempo.SelectNodes('//direction[sound/@tempo]')
Check ($arr.Count -eq 2) 'two independent global tempi'
Check ($arr[0].ParentNode.number -eq '1' -and [double]$arr[0].sound.tempo -eq 100 -and !$arr[0].offset) '100 quarters/min at measure 1 onset'
$div=[int]$tempo.SelectSingleNode('/score-partwise/part[1]/measure[1]/attributes/divisions').InnerText
Check ($arr[1].ParentNode.number -eq '2' -and [double]$arr[1].sound.tempo -eq 135 -and [int]$arr[1].offset.InnerText -eq $div -and $arr[1].offset.GetAttribute('sound') -eq 'yes') '90 dotted quarters/min becomes 135 quarters/min on second beat in measure 2'
