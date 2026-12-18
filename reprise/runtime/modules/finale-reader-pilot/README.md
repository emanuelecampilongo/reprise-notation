# Reprise Finale Reader pilot

This is an experimental, opt-in Windows x64 bundle for local engineering validation. Its manifest owns the file suffix, English and Italian filter labels, read-only policy and description. It has no application menu action. It appears in Extensions > Manage extensions and needs to be enabled explicitly; a clean profile must not offer its reader by default. It reads a structural subset in concert pitch and never writes back to the original.

## Build the standalone helper from source

Use a developer prompt and CMake with three already available source roots: musxdom exactly at dcc858ddc61a4600a762798d18344d057c872868 and clean, pugixml 1.15, and zlib 1.3.1. The source fingerprint file in helper/PinnedSources.cmake verifies the latter two projects. Obtain exact source trees through your approved supply-chain procedure; this recipe does not fetch any dependencies.

    cmake -S helper -B reader-build -G Ninja -DCMAKE_BUILD_TYPE=Release ^
      -DREPRISE_MUSXDOM_SOURCE="X:\src\musxdom" ^
      -DREPRISE_PUGIXML_SOURCE="X:\src\pugixml-1.15" ^
      -DREPRISE_ZLIB_SOURCE="X:\src\zlib-1.3.1"
    cmake --build reader-build --target reprise-finale-reader --parallel 2

No built executable, static archive or third-party dataset is vendored in this bundle. The helper is an ordinary native binary, without shell, interpreter, network or filesystem extraction. Input ZIP bytes arrive through stdin; output is MusicXML via stdout. Windows CRT dependencies follow the application runtime policy. Keep the four upstream notices paired with the package and preserve the source lock/build instructions.

## Provision a local experimental app

Enable the existing Reprise bridge and pass these additional CMake arguments to an otherwise unchanged Windows pilot configure:

    -DMUE_INSTALL_TRUSTED_FORMAT_READER_PILOT=ON
    -DREPRISE_TRUSTED_READER_PILOT_BUNDLE=X:\path\to\finale-reader-pilot
    -DREPRISE_TRUSTED_READER_PILOT_HELPER=X:\path\to\reader-build\reprise-finale-reader.exe

The packaging flag is OFF by default. When ON, it stages the manifest, exact helper and notices to the protected application extensions directory and compiles exact SHA-256 values into the generic host roster. The host reads only that packaged manifest, obtains label and suffixes from the manifest, and consults the global Extensions registry at filter lookup and dispatch. A copied, removable or changed bundle and modified helper are rejected. Relocated local writable app trees are for controlled testing, not an assurance of a protected installation. No core source names or defines this file format.

## Candidate smoke test

The verified consolidated pilot adds **Preferences > Reprise Notation > Finale import > Allow opening Finale scores (.musx)**. Existing private builds keep their enabled-by-default behavior when the Reprise plugin is enabled. Changes take effect only after confirming Preferences; Cancel discards them. Turning import off removes the Finale filter (and its entry under All supported), blocks new opens and drops, and leaves scores already open untouched. Builds without the verified reader expose no switch. The setting is an additional allow condition, never a substitute for checking the manifest, helper and plugin.

With a fresh isolated profile, verify that Ctrl+O and drag/drop reject a small authorized sample before enabling the pilot. Toggle it in Manage extensions, reopen Ctrl+O and check the new localized per-format entry plus All supported. Open tied_chords.musx (four notes in the first chord: C4/D4/E4/G4); separately drop layers.musx (two staves, with independent C5 and F4 voices on the first staff). Save to a new .mscz and reopen it. Check the original SHA-256 before/after. Disable the extension and ensure both Ctrl+O and drop reject a *new* sample, without closing an already imported score. A copied user bundle with the same URI must not redirect the trusted helper. Try corrupted/oversized fixtures and confirm no empty project is opened. Recheck in a second window then close the first.

The successful prototype does not preserve original notation layout, special clefs or key signatures, linked parts, transposing instrument playback metadata, custom symbols, repeats and graphic tuplet nesting. Some meters, unusual overfull secondary voices, and non-12-EDO tuning are rejected. The adapter limits time and transferred bytes, but a responsive application-level Cancel, OS sandbox/worker budgets, rich loss notice after opening and production rights/compliance review remain necessary. None of those claims are implied by an opt-in pilot flag.

Linear hidden major/minor signatures preserve their actual concert fifths/mode as MusicXML key with print-object=no. Finale's separate forced-accidental display policy is not recreated, and the helper emits forced-accidental-display-not-preserved. Keyless/custom modes and written transposition remain unsupported or explicitly approximate under the existing policy; no inference from glyph maps.

## Compound and additive meters

The helper interprets the actual score meter using pinned musxdom's TimeSignature components. A supported dotted beat is normalized to its undotted power-of-two unit, for example two dotted quarters to 6/8. Positive whole-count additive groups with a shared denominator survive as a MusicXML numerator such as 2+2+3/8. This retains the source bar duration and uses the one-pair MusicXML representation read by the pinned MuseScore parser. It does not claim per-note beam or tuplet graphic fidelity. Independent staff meters, multiple or mismatched composite groups/units, and fractional counts are rejected rather than written with the wrong timing. Divergent display-only time signatures are reported as display-only-meter-not-preserved, while the actual supported meter is kept.

The public source fixtures are part of the pinned musxdom revision; no Finale files or glyph maps are included in this bundle. The test verifies their exact SHA-256 values and the published source notation without executing the helper:

    pwsh -File helper/tests/Test-MetricGroups.ps1 -MusxdomSource X:\pinned\musxdom

Only in a separately authorized environment, supply -ApprovedHelper with the approved helper path and -SchemaDirectory with Reprise's MusicXML schema directory; this runs the converter on beam_stubs, two independent-meter refusals, and layers, checks MusicXML against the bundled XSD, and verifies the source scores are unchanged. Optionally compare note/backup/forward serialization to the previous approved layers output with -PriorLayersMusicXml. In the application, verify the imported 2+2+3 and 3+2+2 groups, measure lengths and voice timing in a protected test profile. The source checks do not substitute for this runtime verification.

## Third-party code provenance

This helper links clean musxdom (MIT, commit dcc858ddc61a4600a762798d18344d057c872868), source-pinned pugixml 1.15 (MIT) and source-pinned zlib 1.3.1 (zlib license); the score container encoder is MIT code credited in its header to Robert Patterson with acknowledgment to Deguerre. The first three shipped notices match the pinned source license texts (line-ending normalization only). The encoder comes from [Denigma's score encoder at 7da485a](https://github.com/openmusx/denigma/blob/7da485a34de1618d7147d3a95a402bad14b5c9f4/src/score_encoder/score_encoder.h) (Git blob 472a3871f857c490be84657f00c8e81ad59f4d49). Compared to that local Git blob, the vendored header matches after line-ending normalization and reordering the two C++ specifiers on two declarations. Keep the encoder's notice with its original copyright and credit. The helper does not link the Denigma converter, font maps or bundled notation resources. The converter reads numeric meter metadata, not musical-font/glyph mapping data. Code notice checks are not legal clearance for sample scores, bundled fonts, external glyph resources, or rights related to a production release.
## File Info metadata

The helper carries plain score title, creator roles and rights from File Info into MusicXML. Subtitle and description are preserved as named miscellaneous fields in the intermediate XML; their display or survival on a subsequent MuseScore save is not promised. It does not reconstruct the Finale text layout. Instead of producing invalid XML, overlong or malformed optional fields are skipped and reported as losses. The helper does not import Finale font resources.

## Written slurs versus ties

The helper carries plain score-level, entry-attached slurs with two unambiguous pitched entries at different positions in the same staff and imported voice. It checks musxdom's exact entry and measure assignments, retains explicit above/below intent, and uses numbered MusicXML slur start/stop marks on the first note of each endpoint chord. It does not infer a nearby note, convert a slur into playback ties, or change the note-level tie flags and layer timing already imported.

Shared sounding pitch at both ends is treated conservatively as ambiguous, even if an ordinary repeated-note slur is possible. Such shapes are reported as same-pitch-slur-or-graphical-tie-not-preserved. Grace/rest endpoints, cross-staff or cross-voice shapes, hidden slurs, beat-attached/dashed/contoured and exact note-anchored shapes are not recreated. Unsupported visible shapes and missing/ambiguous assignments have explicit loss flags. Finale's control points, custom shapes and manual layout are not copied. Six concurrent numbered spans per staff are supported; further simultaneous slurs are reported rather than reusing an occupied number.

    pwsh -File helper/tests/Test-WrittenSlurs.ps1 -MusxdomSource X:\pinned\musxdom

The source-only suite checks hashes and upstream encoding for the exact start/end and the actual tie flags in slur, slur_ties, lvslurs, tied_chords and layers. In an approved environment, pass -ApprovedHelper and -SchemaDirectory to validate the output against Reprise's MusicXML XSD and confirm the original score hashes after conversion. Optionally compare existing approved chord and layer MusicXML with -PriorChordsMusicXml and -PriorLayersMusicXml. In Reprise, verify an ordinary visible slur from the first to third notes of the slur public fixture and confirm that the original ties and second voices still play independently. The source checks alone do not claim a running converter or QA build.

This uses native musxdom data types and numeric entry assignments at the same pinned revision, with no new dependency, bundled test score, map, or copy of Finale shape geometry. The PIN/NOTICE files and production provenance caveats above are unchanged.

## Consolidated Windows engineering bundle

For isolated engineering work, stage the consolidated plugin with the explicit --reader-pilot flag. This adds the reader declaration and the exact code notices to the same Reprise Notation Plugin; it does not add a second extension or a binary. Build the Windows x64 helper separately from the pinned sources. Point both REPRISE_REVIEW_BUNDLE_DIR and REPRISE_TRUSTED_READER_PILOT_BUNDLE at the same staged bundle, pass the exact helper with REPRISE_TRUSTED_READER_PILOT_HELPER, and enable MUE_INSTALL_TRUSTED_FORMAT_READER_PILOT explicitly. The native bridge pins the manifest and helper digests at configure time. The native host remains a format-neutral dispatcher; decoding and MusicXML conversion live with the plugin helper.

The normal candidate omits --reader-pilot and leaves the CMake flag off. Do not treat successful engineering packaging as proof of Store readiness, interoperability fidelity, or clearance to redistribute Finale-derived data. This stage does not bundle fonts, mappings, proprietary assets, test scores, or the Denigma converter.
