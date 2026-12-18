# Build and verification

[Developer guide contents](README.md)

Follow the [Windows build and distribution instructions](../../../buildscripts/packaging/Windows/REPRISE-DISTRIBUTION.md). Record the top-level revision, framework revision, toolchain, architecture, CMake options and artifact hashes.

When building the optional Finale reader, follow the [packaging workshop](workshops.md#exercise-d-optional-score-reader-from-manifest-to-a-native-score). A reader-enabled engineering build does not verify reader rights or Store inclusion. For a distribution build, check exactly which bundle and helper were packaged; also confirm runtime state, file filter and error handling on a fresh isolated profile.

Nine automated converter test groups passed in the 1.3.174 engineering build. The Windows application opened the supplied *La Danza* MUSX from a copy, saved a separate MSCZ and reopened the MSCZ. That GUI exercise did not verify audible playback, arbitrary scores or every automated converter case end-to-end. For exact capabilities and known gaps, see [Reader scope](concepts.md#reader-scope).

The extension examples have been checked against the source definitions and call sites, not individually executed on 1.3.174. Test your own enabled bundle with the exact packaged host; check disabled and unauthorized states too. Do not equate computer keyboard input with physical MIDI, optional TAB input, or full Finale shortcut parity.


## Version identifiers

Record the **Reprise product version**, full **source commit**, **MuseScore engine revision**, and **Windows package version** separately. The version in **Help > About Reprise Notation** identifies the product, not the upstream engine. Windows package metadata includes its own four-part version. A locally compiled executable does not identify which package is currently in the Store.
