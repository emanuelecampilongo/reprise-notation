# Reprise Notation for Windows

Reprise Notation is developed by [Emanuele Campilongo](https://emanuelecampilongo.com/) and is based on MuseScore Studio. See the accompanying LICENSE.txt for the program license and the upstream copyright notice.

Development source is available in the [Reprise Notation repository](https://github.com/emanuelecampilongo/reprise-notation). For a public binary, provide a link alongside its download to the exact corresponding source and build instructions for that version, including required third-party source and notices.

Visit the [Reprise Notation website](https://emanuelecampilongo.com/software/reprise-notation) for product information. Send problem reports to [info@emanuelecampilongo.com](mailto:info@emanuelecampilongo.com).

## Preparing a Store package

1. Build and stage the intended x64 Windows release with CMake. In the Store staging directory, name the executable `bin/Reprise Notation.exe` as required by the manifest. Deploy the matching Qt SDK with `windeployqt --release --no-translations --no-compiler-runtime --qmldir <source>/src "<stage>/bin/Reprise Notation.exe"` and include the redistributable runtime DLLs required by the executable. Test the staged executable on Windows without developer environment variables or a Qt SDK on the machine.
2. Run `pack-reprise-msix.ps1` against the staging directory. Pass the successful build's `reprise_product_version.h.last` as `-BuiltVersionFile`. The packager uses that application version with a final component of zero. On the local workstation, set `-WorkDirectory` to an existing directory under `F:/Workspace`. The default identity matches the reserved Partner Center app (Store ID `9P6V1L676P93`). For Store distribution, pass the corresponding public Git commit with `-SourceRevision` and the Qt license and attribution files with `-QtNoticesDirectory`.
3. For local signed testing, supply the thumbprint of an existing code-signing certificate in the current user's store. Its subject must match the package publisher. Test installation and coexistence with MuseScore in a clean Windows environment.
4. Record the MSIX version and the SHA-256 of the package submitted to Partner Center. Confirm that the package records the exact public source commit and includes the applicable notices. Verify that the Store user can find the corresponding source and build instructions at no additional charge, then validate the package and listing in Partner Center. Verify the desktop shortcut and update flow by installing one Store build and offering a newer one with the same package identity.
