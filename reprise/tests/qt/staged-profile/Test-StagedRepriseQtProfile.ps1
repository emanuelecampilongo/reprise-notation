# SPDX-License-Identifier: GPL-3.0-only
param(
    [Parameter(Mandatory=$true)][string]$PluginRoot,
    [Parameter(Mandatory=$true)][string]$QtSdkRoot,
    [string]$OutputDirectory = (Join-Path ([System.IO.Path]::GetTempPath()) "reprise-qt-profile-qa")
)
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath $PluginRoot).ProviderPath
$sdk=(Resolve-Path -LiteralPath $QtSdkRoot).ProviderPath
$modules=[ordered]@{}
Get-ChildItem -LiteralPath $root -Recurse -File -Filter '*.js' | Sort-Object FullName | ForEach-Object {
    $id=$_.FullName.Substring($root.Length).TrimStart('\','/').Replace('\','/')
    $modules[$id]=[IO.File]::ReadAllText($_.FullName)
}
if(!$modules.Contains('product-info/finale-pointer.js')){throw "Not a staged Reprise product extension: $root"}
New-Item -ItemType Directory -Force $OutputDirectory | Out-Null
$template=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'QtProfileRuntime.qml.in') -Raw
$qml=Join-Path $OutputDirectory 'tst_QtProfileRuntime.qml'
[IO.File]::WriteAllText($qml,$template.Replace('@@REPRISE_MODULES@@',($modules | ConvertTo-Json -Compress)))
$env:PATH="$sdk\bin;$env:PATH"
$env:QT_QPA_PLATFORM='offscreen'
$env:QT_PLUGIN_PATH="$sdk\plugins"
$env:QT_QPA_PLATFORM_PLUGIN_PATH="$sdk\plugins\platforms"
$env:QML_IMPORT_PATH="$sdk\qml"
$log=Join-Path $OutputDirectory 'qt-profile.log'
& "$sdk\bin\qmltestrunner.exe" -input $qml -o "$log,txt"
$rc=$LASTEXITCODE
if(Test-Path -LiteralPath $log){Get-Content -LiteralPath $log}
exit $rc