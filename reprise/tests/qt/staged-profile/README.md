# Qt tests for the shipped Reprise profile

From PowerShell, using the Qt SDK version used to build Reprise:

```powershell
.`\reprise\tests\qt\staged-profile\Test-StagedRepriseQtProfile.ps1 -PluginRoot <product-extension-directory> -QtSdkRoot <qt-sdk-directory> -OutputDirectory <diagnostics-directory>
```

Pass the finalized extension directory that contains `manifest.json` and `product-info`, not the source tree. Run against trusted build output only: the test executes its JavaScript. The script runs Qt Test offscreen, with no preferences or score edits. It saves a generated test and `qt-profile.log` in the output directory and returns the runner's exit code.

The checks evaluate every shipped JS module as a CommonJS function using the Qt interpreter, then load the real Finale profile adapter and its local dependencies. A simulated Ctrl press/release exercises the adapter's preview and commit contract with a fake score host. This detects Qt-only syntax regressions and missing script exports; it does not exercise the native pointer router, score paste, or Undo. Run the bridge tests and app-level fixtures separately for those paths.
