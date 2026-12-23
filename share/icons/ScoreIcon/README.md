# Reprise Windows score icon

MSCZ and MSCX deliberately share the approved folded-page Reprise document artwork.
The SVG, 512x512 PNG and Windows ICO are preserved from the Reprise 1.2 artwork.
The Windows ICO contains resized PNG frames from the same design. Do not recover
the legacy document icon from archived MSIX packages.

Use the PNG for MSIX document logos and the ICO for both existing
Windows executable document-icon slots. Keep the existing association
names and do not alter any user default. The upstream MuseScore artwork
remains available to other platforms.

For an MSIX stage, run the repository scripts before and after MakeAppx:

```powershell
& .\buildscripts\packaging\Windows\Copy-RepriseDocumentIcons.ps1 -SourceDirectory . -AssetsDirectory $stageAssets
& .\buildscripts\packaging\Windows\Test-RepriseExecutableIcons.ps1 -Executable $stageExe
# Run MakeAppx on the completed stage.
& .\buildscripts\packaging\Windows\Test-RepriseDocumentIcons.ps1 -Package $msix
```

The verifier follows both file associations from the manifest inside the package and checks both referenced assets against the canonical PNG. The executable verifier checks both document icon groups against the ICO without executing the program. Neither verifier changes Windows file associations. A fresh Windows build is required to pick up the resource-file change.
