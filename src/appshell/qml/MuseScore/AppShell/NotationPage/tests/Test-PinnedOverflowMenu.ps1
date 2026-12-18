param(
    [Parameter(Mandatory=$true)][string]$FrameworkRoot,
    [Parameter(Mandatory=$true)][string]$QmlTestRunner,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
# Runs the actual pinned loader. The full StyledMenu C++ base cannot run in
# stock qmltestrunner; substitute that port, using the exact pinned sizing
# binding instead of a different popup implementation.
$module = Join-Path $FrameworkRoot 'framework/uicomponents/qml/Muse/UiComponents'
$content = Get-Content -LiteralPath (Join-Path $module 'internal/StyledMenu.qml') -Raw
$binding = [regex]::Match($content, '(?ms)^    desiredHeight:\s*(\{.*?^    \})')
if (!$binding.Success) { throw 'Pinned StyledMenu sizing contract changed; inspect it first.' }
$prod = Get-Content -LiteralPath (Join-Path $PSScriptRoot '../NotationPage.qml') -Raw
$menu = [regex]::Match($prod, '(?ms)StyledMenuLoader\s*\{\s*id:\s*overflowMenu\b(.*?)(?=\bonHandleMenuItem)')
if (!$menu.Success -or $menu.Groups[1].Value -match '(?m)^\s*menuAnchorItem\s*:') {
    throw 'The overflow menu must use default viewport bounds; a button anchor clips native menu height.'
}
foreach ($path in @('internal','imports/Muse/UiComponents')) {
    [void](New-Item -ItemType Directory -Force (Join-Path $OutputDirectory $path))
}
Copy-Item -LiteralPath (Join-Path $module 'StyledMenuLoader.qml') -Destination $OutputDirectory
'module Muse.UiComponents
singleton PopupView 1.0 PopupView.qml' | Set-Content (Join-Path $OutputDirectory 'imports/Muse/UiComponents/qmldir')
@'
pragma Singleton
import QtQml
QtObject { enum Policy { Default, NoActivateFocus, NoFocus } }
'@ | Set-Content (Join-Path $OutputDirectory 'imports/Muse/UiComponents/PopupView.qml')


$shim = @'
import QtQuick
import QtQuick.Window
Item {
 id: root
 property int openPolicies
 property int focusPolicies
 property string accessibleName
 property bool hasSiblingMenus
 property int placementPolicies
 property var parentWindow
 property bool isSearchable
 property bool isOpened
 property Item anchorItem
 property var model: []
 property real padding: 11
 property real desiredHeight: __PINNED_BINDING__
 readonly property QtObject listView: QtObject { readonly property real actualHeight: root.model.length * 32 }
 readonly property QtObject searchLoader: QtObject { readonly property real height: 0 }
 signal opened()
 signal closed(bool force)
 signal handleMenuItem(string itemId)
 signal openPrevMenu()
 signal openNextMenu()
 function closeSubMenu() {}
 function requestFocus() {}
 function open() { isOpened = true; opened() }
 function close() { isOpened = false; closed(false) }
}
'@
$shim.Replace('__PINNED_BINDING__', $binding.Groups[1].Value) | Set-Content (Join-Path $OutputDirectory 'internal/StyledMenu.qml')
@'
import QtQuick
import QtTest
Item {
 width: 1166
 height: 700
 Item {
  id: button
  x: 900
  width: 36
  height: 32
  StyledMenuLoader { id: stockBounds }
  StyledMenuLoader { id: buttonBounds; menuAnchorItem: button }
 }
 TestCase {
  name: "ExtensionOverflowProductionMenu"
  when: windowShown
  function test_actual_loader_maps_items_and_button_anchor_clips_height() {
   const items = [{id:"shape",title:"Smart Shape",enabled:true},{id:"repeat",title:"Repeats",enabled:true}];
   buttonBounds.toggleOpened(items);
   compare(buttonBounds.menu.model.length, 2);
   compare(buttonBounds.menu.desiredHeight, 10);
   buttonBounds.close();
   stockBounds.toggleOpened(items);
   compare(stockBounds.menu.model.length, 2);
   compare(stockBounds.menu.model[0].title, "Smart Shape");
   compare(stockBounds.menu.model[1].title, "Repeats");
   compare(stockBounds.menu.desiredHeight, 64);
   compare(stockBounds.menu.parent, button);
   compare(stockBounds.menu.y, button.height);
   stockBounds.close();
  }
 }
}
'@ | Set-Content (Join-Path $OutputDirectory 'tst_PinnedOverflowMenu.qml')
$env:QT_QPA_PLATFORM = 'offscreen'
$out = Join-Path $OutputDirectory 'test-result.txt'
$arguments = "-input `"$OutputDirectory`" -import `"$OutputDirectory/imports`" -o `"$out`",txt"
$p = Start-Process -FilePath $QmlTestRunner -ArgumentList $arguments -WindowStyle Hidden -Wait -PassThru
Get-Content -LiteralPath $out
exit $p.ExitCode
