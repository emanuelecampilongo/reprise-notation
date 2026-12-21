# Build and verification

[Developer guide contents](README.md)

Follow the [Windows build and distribution instructions](../../../buildscripts/packaging/Windows/REPRISE-DISTRIBUTION.md). Record the top-level revision, framework revision, toolchain, architecture, CMake options and artifact hashes.

When building the optional Finale reader, follow the [packaging workshop](workshops.md#exercise-d-optional-score-reader-from-manifest-to-a-native-score). A reader-enabled engineering build does not verify reader rights or Store inclusion. For a distribution build, check exactly which bundle and helper were packaged; also confirm runtime state, file filter and error handling on a fresh isolated profile.

For the reader, run converter fixtures and report the tested cases. On the packaged Windows host, open a copy of a MUSX file, save and reopen a separate MSCZ, and confirm the source bytes are unchanged. Test a multi-instrument file and compare the result against the original. Run a separate playback check if you need to claim audible fidelity. For exact capabilities and gaps, see [Reader scope](concepts.md#reader-scope).

The extension examples are checked against source definitions and call sites and are not individually verified on every packaged build. Test your own enabled bundle with the exact packaged host; check disabled and unauthorized states too. Do not equate computer keyboard input with physical MIDI, optional TAB input, or full Finale shortcut parity.


## Candidate checks

- Run the JavaScript policy tests and the native Reprise bridge suite. For integrated settings, confirm that visiting all four tabs is a no-op, Cancel preserves the saved store and OK changes only the intended setting.
- Measure on both a small and a dense score. Separate the cost of the bridge operation from native layout, transaction completion and Undo; record rejected operations separately. Include the score size, instruments, conditions and median timings so a later build can be compared on the same fixtures.
- On Windows, check that both score-file icon assets are in the actual package and that the app manifest still uses the expected app identity. Use a clean test profile for desktop shortcut and file association checks.

## Version identifiers

Record the **Reprise product version**, full **source commit**, **MuseScore engine revision**, and **Windows package version** separately. The version in **Help > About Reprise Notation** identifies the product, not the upstream engine. Windows package metadata includes its own four-part version. A locally compiled executable does not identify which package is currently in the Store.
