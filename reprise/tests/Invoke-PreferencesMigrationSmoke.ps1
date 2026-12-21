# SPDX-License-Identifier: GPL-3.0-only
# Interactive QA. Isolated synthetic data only. No browser or desktop automation.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$LegacyExe,
    [Parameter(Mandatory)][string]$CandidateExe,
    [Parameter(Mandatory)][string]$ScratchParent, [switch]$ManualLaunch
)
$ErrorActionPreference = 'Stop'
$LegacyExe = (Resolve-Path -LiteralPath $LegacyExe).Path
$CandidateExe = (Resolve-Path -LiteralPath $CandidateExe).Path
if ($LegacyExe -eq $CandidateExe) { throw 'Supply two distinct staged executables.' }
$ScratchParent = (Resolve-Path -LiteralPath $ScratchParent).Path
$data = Join-Path $ScratchParent ('Reprise-Prefs-QA-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $data | Out-Null
Write-Host "Isolated profile (retained for diagnosis): $data"

function Run-Reprise([string]$exe, [string]$steps) {
    if ($ManualLaunch) {
        Write-Host $steps
        Write-Host "Start this exact command in an isolated QA Windows session. Never use an existing Reprise window."
        Write-Host ('& "{0}" --user-data-dir "{1}"' -f $exe, $data)
        if ((Read-Host 'After verifying a new process and closing just that QA window, type isolated') -cne 'isolated') {
            throw 'Isolated app session not confirmed.'
        }
        return
    }
    $name = [IO.Path]::GetFileNameWithoutExtension($exe)
    if (Get-Process -Name $name -ErrorAction SilentlyContinue) {
        throw "Close other $name instances first; test must not forward to a running app."
    }
    Write-Host $steps
    $proc = Start-Process -FilePath $exe -ArgumentList @('--user-data-dir', ('"{0}"' -f $data)) -Wait -PassThru
    if ($proc.ExitCode -ne 0) { throw "Reprise exited $($proc.ExitCode)." }
}
function Read-State {
    $values = @{}
    foreach ($file in Get-ChildItem -LiteralPath $data -File -Recurse) {
        $relative = $file.FullName.Substring($data.Length + 1).Replace([IO.Path]::DirectorySeparatorChar, [char]'/')
        if ($relative -match '(^|/)(extension-preferences/[^/]+\.ini|shortcuts/[^/]+\.json|shortcuts\.xml)$') {
            $values[$relative] = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
        } elseif ($relative -match '\.ini$') {
            # Global INI also contains unrelated window geometry and last-page state.
            $preset = @(Select-String -LiteralPath $file.FullName -Pattern '^\s*(shortcuts[\\/])?currentPreset\s*=')
            if ($preset.Count -gt 0) { $values["preset:$relative"] = ($preset.Line -join "\n") }
        }
    }
    return $values
}
function Changed-Keys([hashtable]$before, [hashtable]$after) {
    return @($before.Keys + $after.Keys | Sort-Object -Unique |
        Where-Object { !$before.ContainsKey($_) -or !$after.ContainsKey($_) -or $before[$_] -ne $after[$_] })
}
function Assert-Unchanged([hashtable]$before, [string]$label) {
    $changed = @(Changed-Keys $before (Read-State))
    if ($changed.Count -gt 0) { throw "$label changed: $($changed -join ', ')" }
    Write-Host "PASS: $label"
}
function Scope-Name([string]$uri) {
    $digest = [Security.Cryptography.SHA256]::Create()
    try { return ([BitConverter]::ToString($digest.ComputeHash([Text.Encoding]::UTF8.GetBytes($uri)))).Replace('-','').ToLowerInvariant() + '.ini' }
    finally { $digest.Dispose() }
}

Run-Reprise $LegacyExe @"
1.3.201: use Edit > Preferences > Reprise. Turn off held MIDI, click-only cursor and click playback;
set a custom Reprise shortcut (accidental parentheses -> Ctrl+J), one articulation and one expression MetaTool;
set one MetaTool in each of Clef, Meter and Key and customize a setting for each (e.g. selected-measures off).
Disable one duplicate-palette filter and hide a toolbar button; turn off the toolbar master AFTER customizing
individual buttons. Leave click playback off for the one-edit check. Apply all using the main OK.
Under Edit > Preferences > Shortcuts choose Finale 27, customize one harmless stock command, confirm OK.
Record actual choices, close the app normally. No changes are made to your normal profile.
"@
$baseline = Read-State
foreach ($scope in @('product','speed-entry','metatools','clef-picker','meter-picker','key-picker')) {
    $name = Scope-Name "extension://reprise/$scope"
    if (!($baseline.Keys | Where-Object { $_ -like "*/$name" })) { throw "Legacy seed did not persist $scope." }
}
if (!($baseline.Keys | Where-Object { $_ -like 'preset:*' })) { throw 'Active preset was not persisted; explicitly activate Finale 27 in 1.3.201.' }
if (!($baseline.Keys | Where-Object { $_ -match '(^|/)shortcuts(/.*\.json|\.xml)$' })) { throw 'No personalized native shortcut file.' }

Run-Reprise $CandidateExe @"
Candidate: use the same Edit > Preferences > Reprise entry point. Visit Tools, Keyboard, Editing and Appearance.
Verify the actual legacy values, including disabled child values. Open both keyboard editor dialogs and inspect
their assignments, then close without editing; use Cancel in parent Preferences. Close Reprise normally.
"@
Assert-Unchanged $baseline 'opening, navigating and Cancel'
Run-Reprise $CandidateExe 'Reopen Preferences > Reprise, visit the four tabs, use main OK without edits, then close Reprise.'
Assert-Unchanged $baseline 'tab switches and no-op OK'
Run-Reprise $CandidateExe 'Change only Click playback from off to on, then Cancel the main Preferences. Close Reprise.'
Assert-Unchanged $baseline 'cancel a pending Reprise edit'
Run-Reprise $CandidateExe 'Change only Click playback from off to on, now confirm with main OK. Close Reprise.'
$edited = Read-State
$changed = @(Changed-Keys $baseline $edited)
$product = Scope-Name 'extension://reprise/product'
if ($changed.Count -ne 1 -or $changed[0] -notlike "*/$product") {
    throw "One edit should touch only product storage; changed: $($changed -join ', ')"
}
Run-Reprise $CandidateExe 'Reopen Reprise Preferences: verify click playback on and legacy shortcuts, MetaTools, filters and toolbar choices intact. Close normally.'
Assert-Unchanged $edited 'reopen after a deliberate single-bundle edit'
Write-Host 'PASS: isolated 1.3.201 to candidate preference migration.'
