# Reprise Notation 1.3.174 — Windows x64

This is the corresponding-source and documentation branch for Reprise Notation 1.3.174. The tested application and plugin were built from development revision ec1f8d6e55eabe86a54a5e7d184d79a918ef23e6. The [public source snapshot](https://github.com/emanuelecampilongo/reprise-notation/tree/08133895951e08629debb5a05c0a3c57ee563a64) has the identical Git tree 71fc024a27c8ccccf383781a971dad791ecef557; the commit hash differs only because the public snapshot does not depend on partial development history. The package release version is 1.3.174.0. The documentation commit does not change compiled sources.

- [User guide (PDF)](user-guide.pdf)
- [Developer guide (PDF)](developer-guide.pdf)
- [Exact framework source overlay](muse-framework-1.3.174.patch)
- See the repository's [GPL license](../../../LICENSE.txt) and the [reader notices](../../runtime/modules/finale-reader-pilot/notices).

## What was tested

The Windows candidate opened the owner-provided Finale score in Reprise and saved and reopened a separate MSCZ copy. Nine converter test groups covered keys, tempo, meter, repeat bars, score breaks, staff labels, lyrics, written marks and slurs. This does not imply exact engraving or audio playback parity. Linked parts, page geometry and page-attached text, endings and custom jumps, custom symbols, and some staff labels, beam grouping and final barlines are not preserved reliably. For an important score, visually compare with the original and try Finale's MusicXML export if necessary.

## Build the corresponding source

Use a Visual Studio 2026 x64 Developer PowerShell, CMake with Ninja, Python, Node.js, and Qt 6.10.2 MSVC x64. Start from the [official MuseScore Windows build instructions](https://github.com/musescore/MuseScore/wiki/Compiling-MuseScore) for prerequisites. Use this branch to retrieve this README and its patch, then check out tag `reprise-v1.3.174` in a clean clone of the same repository (keep the patch outside that checkout). Run `git submodule update --init --recursive` and check that `muse` is at `ec2eb0d5cb70a889fbd530856f4bfc3cca1b7aef` and `muse_deps` at `4dc7c4db3a6156cbf09738815b5768e77f0cc603`. At the framework root, set $patch to the absolute path of the downloaded patch file and apply the full overlay **once**, not on top of the individual development patches:

```powershell
git -C muse apply --check $patch
git -C muse apply $patch
```

Set `$musxdom` to a clean checkout of [musxdom dcc858d](https://github.com/openmusx/musxdom/commit/dcc858ddc61a4600a762798d18344d057c872868), `$pugixml` to the [pugixml v1.15](https://github.com/zeux/pugixml/tree/v1.15) source, `$zlib` to the [zlib v1.3.1](https://github.com/madler/zlib/tree/v1.3.1) source and `$qt` to the Qt installation root. Use source bytes as distributed by those projects (avoid Git newline conversion for files whose hashes are checked; see `PinnedSources.cmake`). Qt module source and licensing information are available from the [Qt 6.10.2 source archives](https://download.qt.io/official_releases/qt/6.10/6.10.2/submodules/) and the notices included with the package. The narrow score-data decoder is included in the repository under its own notice. No access to Finale, a proprietary font library, or the example score is required to build.

```powershell
$root = (Get-Location).Path
$out = Join-Path (Split-Path -Parent $root) 'reprise-build-174'
$helper = Join-Path $out 'reader/reprise-finale-reader.exe'
cmake -S reprise/runtime/modules/finale-reader-pilot/helper -B "$out/reader" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DREPRISE_MUSXDOM_SOURCE=$musxdom" "-DREPRISE_PUGIXML_SOURCE=$pugixml" "-DREPRISE_ZLIB_SOURCE=$zlib"
cmake --build "$out/reader" --target reprise-finale-reader --parallel 2
node reprise/runtime/stage-product-review.cjs "$out/product" --named-presets --release-artwork --held-midi --reader-pilot
$bundle = "$out/product/reprise-unified-review/bundle"
cmake -S . -B "$out/app" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" "-DMUSE_FRAMEWORK_PATH=$root/muse" -DREPRISE_PRODUCT_VERSION=1.3.174 -DMUSESCORE_REVISION=f9d465aa806cb800fea5d2540886e43576e16c59 -DMUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW=ON -DMUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW=ON -DMUE_INSTALL_REPRISE_HELD_MIDI_REVIEW=ON "-DREPRISE_REVIEW_BUNDLE_DIR=$bundle" -DMUE_INSTALL_TRUSTED_FORMAT_READER_PILOT=ON "-DREPRISE_TRUSTED_READER_PILOT_HELPER=$helper" "-DREPRISE_TRUSTED_READER_PILOT_BUNDLE=$bundle" -DMUE_RUN_LRELEASE=ON -DMUE_DOWNLOAD_SOUNDFONT=OFF -DMUE_INSTALL_SOUNDFONT=OFF -DMUSE_MODULE_UPDATE=OFF
cmake --build "$out/app" --target translations --parallel 2
cmake --build "$out/app" --target MuseScoreStudio --parallel 2
cmake --install "$out/app" --prefix "$out/stage"
& "$qt/bin/windeployqt.exe" --release --no-translations --no-compiler-runtime --qmldir "$root/src" --qmldir "$root/muse/framework" "$out/stage/bin/RepriseNotation5.exe"
```

Keep the notices for the SDK and redistributable runtime libraries in the Windows distribution. Store packaging, signing and optional installation of the separately licensed MS Basic SoundFont are distribution steps, not requirements for compiling the source. These instructions identify the corresponding inputs and configuration, not a promise of bit-for-bit reproducible timestamps.

Verified candidate SHA-256: app `2ECAC02C2C1B2C243477D6FFE76638051749C7D8F065D6FA5EA6CD163219F380`; standalone reader `F7EB57E0D944BF003F15BA6E89AF4BF77C17053980C41C3DF73EC686EDC5C4AC`.

Framework overlay SHA-256: A7A9F4F83226D9CDF9CF50B92B59A5994AD2454B67563273F914B377A1B1893B. Verified tree: 3813c675cb9f7b18a3167b3eead8f7a61293053e.