# SPDX-License-Identifier: GPL-3.0-only
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Executable, [string]$ScoreIcon = (Join-Path $PSScriptRoot '..\..\..\share\icons\ScoreIcon\RepriseScoreIcon.ico'))
$ErrorActionPreference = 'Stop'
# Load as data only, not as executable code. Validate every PNG image referenced
# by the two document RT_GROUP_ICON entries against the approved ICO.
if (-not ('RepriseIconResources' -as [type])) {
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
using System.ComponentModel;
public static class RepriseIconResources {
  [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)] public static extern IntPtr LoadLibraryExW(string file, IntPtr reserved, uint flags);
  [DllImport("kernel32.dll", SetLastError=true)] public static extern bool FreeLibrary(IntPtr module);
  [DllImport("kernel32.dll", EntryPoint="FindResourceW", CharSet=CharSet.Unicode, SetLastError=true)] private static extern IntPtr FindNamed(IntPtr module, string name, IntPtr type);
  [DllImport("kernel32.dll", EntryPoint="FindResourceW", SetLastError=true)] private static extern IntPtr FindId(IntPtr module, IntPtr id, IntPtr type);
  [DllImport("kernel32.dll", SetLastError=true)] private static extern uint SizeofResource(IntPtr module, IntPtr resource);
  [DllImport("kernel32.dll", SetLastError=true)] private static extern IntPtr LoadResource(IntPtr module, IntPtr resource);
  [DllImport("kernel32.dll")] private static extern IntPtr LockResource(IntPtr resource);
  private static byte[] Read(IntPtr module, IntPtr found) {
    if(found==IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());
    uint size=SizeofResource(module,found); if(size==0 || size>16*1024*1024) throw new InvalidOperationException("Invalid resource length");
    IntPtr data=LoadResource(module,found); if(data==IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());
    IntPtr ptr=LockResource(data); if(ptr==IntPtr.Zero) throw new InvalidOperationException("Cannot lock resource");
    byte[] bytes=new byte[(int)size]; Marshal.Copy(ptr,bytes,0,bytes.Length); return bytes;
  }
  public static byte[] Group(IntPtr module,string name) { return Read(module,FindNamed(module,name,new IntPtr(14))); }
  public static byte[] Icon(IntPtr module,ushort id) { return Read(module,FindId(module,new IntPtr(id),new IntPtr(3))); }
}
"@
}
$ico = [IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $ScoreIcon).ProviderPath)
if($ico.Length -lt 6 -or [BitConverter]::ToUInt16($ico,0) -ne 0 -or [BitConverter]::ToUInt16($ico,2) -ne 1){throw 'Invalid ICO header'}
$count = [BitConverter]::ToUInt16($ico,4)
if($count -lt 1 -or $ico.Length -lt (6+16*$count)){throw 'Invalid ICO directory'}
function Get-BytesHash([byte[]]$bytes){$sha=[Security.Cryptography.SHA256]::Create();try{([BitConverter]::ToString($sha.ComputeHash($bytes))).Replace('-','')}finally{$sha.Dispose()}}
$expected = @{}
for($i=0;$i -lt $count;$i++){
  $at=6+16*$i; $size=[int][BitConverter]::ToUInt32($ico,$at+8);$offset=[int][BitConverter]::ToUInt32($ico,$at+12)
  if($size -lt 1 -or $offset -lt 6+16*$count -or [long]$offset+$size -gt $ico.Length){throw 'Invalid ICO image offset'}
  $key="$($ico[$at])x$($ico[$at+1])-$([BitConverter]::ToUInt16($ico,$at+6))"
  if($expected.ContainsKey($key)){throw 'Unexpected duplicate icon frame'}
  $expected[$key]=Get-BytesHash ([byte[]]$ico[$offset..($offset+$size-1)])
}
$module=[RepriseIconResources]::LoadLibraryExW((Resolve-Path -LiteralPath $Executable).ProviderPath,[IntPtr]::Zero,0x22)
if($module -eq [IntPtr]::Zero){throw "Cannot map executable resources: $Executable"}
try {
 foreach($name in 'IDI_ICON2','IDI_ICON3'){
  $group=[RepriseIconResources]::Group($module,$name)
  if($group.Length -lt 6 -or [BitConverter]::ToUInt16($group,0) -ne 0 -or [BitConverter]::ToUInt16($group,2) -ne 1 -or [BitConverter]::ToUInt16($group,4) -ne $count -or $group.Length -ne (6+14*$count)){throw "Invalid group $name"}
  $seen=@{}
  for($i=0;$i -lt $count;$i++){
   $at=6+14*$i; $key="$($group[$at])x$($group[$at+1])-$([BitConverter]::ToUInt16($group,$at+6))"
   if(!$expected.ContainsKey($key) -or $seen.ContainsKey($key)){throw "Unexpected image group $name frame $key"};$seen[$key]=$true
   $data=[RepriseIconResources]::Icon($module,[BitConverter]::ToUInt16($group,$at+12))
   if($data.Length -ne [BitConverter]::ToUInt32($group,$at+8) -or (Get-BytesHash $data) -cne $expected[$key]){throw "Incorrect icon group $name frame $key"}
  }
  Write-Output "$name : $count image resources match the approved ICO"
 }
} finally { [void][RepriseIconResources]::FreeLibrary($module) }