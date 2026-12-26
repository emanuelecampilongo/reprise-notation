# SPDX-License-Identifier: GPL-3.0-only
<# Packaging-only helper. Generates a new QA output directory; never modifies an existing package/stage or runs application/SDK tools. #>
[CmdletBinding()]
param(
  [Parameter(Mandatory)][string]$SourceIco,
  [Parameter(Mandatory)][string]$OutputDirectory,
  [string]$ExpectedSourceSHA256='B7A09BD5FB7347DA4C657D689D111710D7DB6682C4518ACDEA1E401A08812877'
)
$ErrorActionPreference='Stop'
$source=(Resolve-Path -LiteralPath $SourceIco).ProviderPath
if((Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash -cne $ExpectedSourceSHA256){throw 'Unapproved application ICO'}
$out=[IO.Path]::GetFullPath($OutputDirectory)
if(Test-Path -LiteralPath $out){throw 'Refuse to overwrite any existing output directory'}
# Source consists of PNG-compressed 32-bit ICO frames; preserve exact-size frames.
[byte[]]$ico=[IO.File]::ReadAllBytes($source)
if($ico.Length -lt 6 -or [BitConverter]::ToUInt16($ico,0) -ne 0 -or [BitConverter]::ToUInt16($ico,2) -ne 1){throw 'Invalid ICO'}
$n=[BitConverter]::ToUInt16($ico,4)
if($n -ne 7 -or $ico.Length -lt 6+16*$n){throw 'Unexpected icon directory'}
$frames=@{}
for($i=0;$i -lt $n;$i++){
  $at=6+16*$i
  $w=if($ico[$at] -eq 0){256}else{[int]$ico[$at]}
  $h=if($ico[$at+1] -eq 0){256}else{[int]$ico[$at+1]}
  $bits=[BitConverter]::ToUInt16($ico,$at+6)
  $len=[int][BitConverter]::ToUInt32($ico,$at+8)
  $ofs=[int][BitConverter]::ToUInt32($ico,$at+12)
  if($w -ne $h -or $bits -ne 32 -or $len -lt 8 -or $ofs -lt 6+16*$n -or [long]$ofs+$len -gt $ico.Length -or $frames.ContainsKey($w)){throw 'Invalid ICO frame'}
  [byte[]]$bytes=$ico[$ofs..($ofs+$len-1)]
  if([BitConverter]::ToString($bytes,0,8) -cne '89-50-4E-47-0D-0A-1A-0A'){throw 'Expected PNG icon frame'}
  $frames[$w]=$bytes
}
if(Compare-Object @($frames.Keys|Sort-Object) @(16,24,32,48,64,128,256)){throw 'Approved ICO sizes changed'}
$sizes=16,20,24,30,32,36,40,48,60,64,72,80,96,256
$suffixes='','_altform-unplated','_altform-lightunplated'
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Path $out|Out-Null
$assets=Join-Path $out 'Assets'
New-Item -ItemType Directory -Path $assets|Out-Null
$sourceStream=[IO.MemoryStream]::new([byte[]]$frames[256],$false)
$large=[Drawing.Bitmap]::new($sourceStream)
try{
 if($large.Width -ne 256 -or $large.Height -ne 256){throw 'Wrong largest source frame'}
 $results=@(foreach($size in $sizes){
   if($frames.ContainsKey($size)){
     [byte[]]$bytes=$frames[$size]
     $method='exact approved ICO frame'
   } else {
     $bmp=[Drawing.Bitmap]::new($size,$size,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
     $g=[Drawing.Graphics]::FromImage($bmp)
     $attr=[Drawing.Imaging.ImageAttributes]::new()
     $mem=[IO.MemoryStream]::new()
     try{
       $g.Clear([Drawing.Color]::Transparent)
       $g.CompositingMode=[Drawing.Drawing2D.CompositingMode]::SourceCopy
       $g.CompositingQuality=[Drawing.Drawing2D.CompositingQuality]::HighQuality
       $g.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
       $g.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::Half
       $attr.SetWrapMode([Drawing.Drawing2D.WrapMode]::TileFlipXY)
       $dst=[Drawing.Rectangle]::new(0,0,$size,$size)
       $g.DrawImage($large,$dst,0,0,256,256,[Drawing.GraphicsUnit]::Pixel,$attr)
       $bmp.Save($mem,[Drawing.Imaging.ImageFormat]::Png)
       [byte[]]$bytes=$mem.ToArray()
     }finally{$mem.Dispose();$attr.Dispose();$g.Dispose();$bmp.Dispose()}
     $method='resized approved 256px ICO frame'
   }
   # Validate transparency and content once per size, then emit the same approved
   # colorful icon in each shell form (it contrasts on dark and light surfaces).
   $m=[IO.MemoryStream]::new($bytes,$false)
   $check=[Drawing.Bitmap]::new($m)
   try{
     if($check.Width -ne $size -or $check.Height -ne $size){throw "Wrong PNG dimensions $size"}
     $transparent=0;$opaque=0;$colors=[Collections.Generic.HashSet[int]]::new()
     for($y=0;$y -lt $size;$y++){for($x=0;$x -lt $size;$x++){
       $c=$check.GetPixel($x,$y)
       if($c.A -eq 0){$transparent++}elseif($c.A -eq 255){$opaque++;[void]$colors.Add($c.ToArgb())}
     }}
     if($transparent -le 0 -or $opaque -le 0 -or $colors.Count -lt 2){throw "Blank or non-transparent icon $size"}
     foreach($corner in @(@(0,0),@(($size-1),0),@(0,($size-1)),@(($size-1),($size-1)))){
       if($check.GetPixel($corner[0],$corner[1]).A -gt 32){throw "Unexpected backplate in icon $size"}
     }
   }finally{$check.Dispose();$m.Dispose()}
   foreach($suffix in $suffixes){
     $name="Logo44.targetsize-$size$suffix.png"
     $path=Join-Path $assets $name
     if(Test-Path -LiteralPath $path){throw "Duplicate asset $name"}
     [IO.File]::WriteAllBytes($path,$bytes)
     [pscustomobject][ordered]@{
       name=$name; width=$size; height=$size; transparentPixels=$transparent;
       opaquePixels=$opaque; opaqueColors=$colors.Count; source=$method;
       bytes=$bytes.Length; sha256=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
     }
   }
 })
 if($results.Count -ne 42 -or @(Get-ChildItem -LiteralPath $assets -File).Count -ne 42){throw 'Taskbar asset count mismatch'}
 [ordered]@{sourceIcoSHA256=$ExpectedSourceSHA256;generated=42;themeForms=@('default','unplated','lightunplated');sizes=$sizes;files=$results;priGenerated=$false;packaged=$false;installed=$false} |
   ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $out 'asset-audit.json') -Encoding UTF8
 "42 taskbar variants verified: $assets"
}finally{$large.Dispose();$sourceStream.Dispose()}
