# Reprise Windows score icon

MSCZ and MSCX deliberately share the Reprise document artwork, like the
archived Reprise Notation 1.1.4.0 Windows package. The PNG is the unchanged
original from that package's Assets/mscz.png (same as Assets/mscx.png).
The Windows ICO contains resized PNG frames from the same artwork.

Use the PNG for MSIX document logos and the ICO for both existing
Windows executable document-icon slots. Keep the existing association
names and do not alter any user default. The upstream MuseScore artwork
remains available to other platforms.

For an MSIX stage, run the two repository scripts before and after MakeAppx:

```powershell
& .\buildscripts\packaging\Windows\Copy-RepriseDocumentIcons.ps1 -SourceDirectory . -AssetsDirectory $stageAssets
# Run MakeAppx on the completed stage.
& .\buildscripts\packaging\Windows\Test-RepriseDocumentIcons.ps1 -Package $msix
```

The verifier follows both file associations from the manifest inside the package and checks both referenced assets against the canonical PNG. It does not check the desktop executable's icon groups or change the Windows file association. A fresh Windows build is required to pick up the resource-file change.
