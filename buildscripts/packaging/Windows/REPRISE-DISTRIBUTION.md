# Windows build and distribution

Reprise Notation is distributed through the Microsoft Store. GitHub hosts the source code and documentation, not application packages.

The [corresponding source commit](https://github.com/emanuelecampilongo/reprise-notation/tree/01dd432c84b9e8bda6f65018f545d4f05ce0c38b) and the [matching framework overlay](muse-framework-overlay.patch) identify the source inputs for the Windows 1.3.211 candidate. The version in the configuration below identifies that build; it is not a separate distribution channel.

## Prepare a new Microsoft Store candidate

Use the source revision, framework overlay, and product version for the new candidate. Pass all three options when configuring the app:

- `-DCMAKE_BUILD_TYPE=Release` selects the compiler configuration.
- `-DMUSE_APP_BUILD_MODE:STRING=release` selects the retail application mode. The compiler configuration alone leaves this separate setting at its default or previously cached value.
- `-DREPRISE_WINDOWS_STORE:BOOL=ON` selects the Windows Store profile compatibility and retail UI rules. It preserves the settings identity used by previous Store versions and hides developer entries even when the profile contains an old developer-mode preference. It does not reset or rewrite that preference.
- `-DMUE_BUILD_REPRISE_BRIDGE:BOOL=ON` is required in a fresh build directory. The consolidated extension and reader flags alone do not enable the bridge. Verify the installed extension and reader before packaging.

After a successful configure, and again before packaging, run the guard on the exact build directory used to produce the payload:

```powershell
cmake "-DREPRISE_APP_BUILD_DIR:PATH=$out/app" -P "$root/buildscripts/packaging/Windows/Verify-RepriseStoreBuild.cmake"
if ($LASTEXITCODE -ne 0) { throw 'Reprise Store build mode verification failed.' }
```

Record both app flags with the candidate's provenance. A valid cache alone does not establish that an old staged executable was rebuilt: stage from the verified build and test the resulting package. Test both a fresh Windows profile and an upgrade with a previously saved developer-mode preference. Verify developer commands are absent in the retail UI and unrelated preferences remain intact; do not reset user settings to make the check pass.

## Build on Windows

Use a Visual Studio 2026 x64 Developer PowerShell, CMake with Ninja, Python, Node.js, and Qt 6.10.2 MSVC x64. Start from the [official MuseScore Windows build instructions](https://github.com/musescore/MuseScore/wiki/Compiling-MuseScore) for prerequisites. For the corresponding Windows source, download the [matching framework overlay](muse-framework-overlay.patch), then check out commit `01dd432c84b9e8bda6f65018f545d4f05ce0c38b` in a clean clone of this repository. Keep the patch outside that checkout. Run `git submodule update --init --recursive` and check that `muse` is at `ec2eb0d5cb70a889fbd530856f4bfc3cca1b7aef` and `muse_deps` at `4dc7c4db3a6156cbf09738815b5768e77f0cc603`. At the framework root, set $patch to the absolute path of the downloaded patch file and apply the full overlay **once**, not on top of the individual development patches:

```powershell
git -C muse apply --check $patch
git -C muse apply $patch
```

Set `$musxdom` to a clean checkout of [musxdom dcc858d](https://github.com/openmusx/musxdom/commit/dcc858ddc61a4600a762798d18344d057c872868), `$pugixml` to the [pugixml v1.15](https://github.com/zeux/pugixml/tree/v1.15) source, `$zlib` to the [zlib v1.3.1](https://github.com/madler/zlib/tree/v1.3.1) source and `$qt` to the Qt installation root. Use source bytes as distributed by those projects (avoid Git newline conversion for files whose hashes are checked; see `PinnedSources.cmake`). Qt module source and licensing information are available from the [Qt 6.10.2 source archives](https://download.qt.io/official_releases/qt/6.10/6.10.2/submodules/) and the notices included with the package. The narrow score-data decoder is included in the repository under its own notice. No access to Finale, a proprietary font library, or the example score is required to build.

```powershell
$root = (Get-Location).Path
$out = Join-Path (Split-Path -Parent $root) 'reprise-build'
$helper = Join-Path $out 'reader/reprise-finale-reader.exe'
cmake -S reprise/runtime/modules/finale-reader-pilot/helper -B "$out/reader" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DREPRISE_MUSXDOM_SOURCE=$musxdom" "-DREPRISE_PUGIXML_SOURCE=$pugixml" "-DREPRISE_ZLIB_SOURCE=$zlib"
cmake --build "$out/reader" --target reprise-finale-reader --parallel 2
New-Item -ItemType Directory -Force "$out/product" | Out-Null
node reprise/runtime/stage-product-review.cjs "$out/product" --named-presets --release-artwork --held-midi --reader-pilot
$bundle = "$out/product/reprise-unified-review/bundle"
cmake -S . -B "$out/app" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$qt" "-DMUSE_FRAMEWORK_PATH=$root/muse" -DREPRISE_PRODUCT_VERSION=1.3.211 -DMUSESCORE_REVISION=f9d465aa806cb800fea5d2540886e43576e16c59 -DMUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW=ON -DMUE_INSTALL_REPRISE_SHORTCUT_PROFILE_REVIEW=ON -DMUE_INSTALL_REPRISE_HELD_MIDI_REVIEW=ON "-DREPRISE_REVIEW_BUNDLE_DIR=$bundle" -DMUE_INSTALL_TRUSTED_FORMAT_READER_PILOT=ON "-DREPRISE_TRUSTED_READER_PILOT_HELPER=$helper" "-DREPRISE_TRUSTED_READER_PILOT_BUNDLE=$bundle" -DMUE_RUN_LRELEASE=ON -DMUE_DOWNLOAD_SOUNDFONT=OFF -DMUE_INSTALL_SOUNDFONT=ON -DMUSE_MODULE_UPDATE=OFF
cmake --build "$out/app" --target translations --parallel 2
cmake --build "$out/app" --target MuseScoreStudio --parallel 2
cmake --install "$out/app" --prefix "$out/stage"
& "$qt/bin/windeployqt.exe" --release --no-translations --no-compiler-runtime --qmldir "$root/src" --qmldir "$root/muse/framework" "$out/stage/bin/RepriseNotation5.exe"
```

Keep the notices for the SDK and redistributable runtime libraries in the Windows distribution. Store packaging and signing are distribution steps. The configuration above includes the separately licensed MS Basic SoundFont already present under share/sound; keep its license next to the sound bank. No separate sound download is necessary. These instructions identify the corresponding inputs and configuration, not a promise of bit-for-bit reproducible timestamps.

Verified candidate SHA-256: app `EFC0060D7F0EE3C72099A664EC090AB4FF2DE3FE0AD2CD482DBBFA18A229EC1C`; standalone reader `25E4411E39A5C52CD5E8594253FAAFB7FA2C1E2E4B6F7096D1B1CC0DFAD9BE92`.

Windows candidate QA: 263 JavaScript tests, 178 native bridge tests and 15 Windows notation input-controller tests passed. Four native checks were skipped by their environment gates and one controller test is disabled. MSIX structure, package identity, embedded document PNGs, reader, and bundled MS Basic files were checked; Store installation and WACK were not run.

Framework overlay SHA-256: A7A9F4F83226D9CDF9CF50B92B59A5994AD2454B67563273F914B377A1B1893B. Verified tree: 3813c675cb9f7b18a3167b3eead8f7a61293053e.

See also: [developer verification guide](../../../reprise/docs/developers/review-build.md) · [license](../../../LICENSE.txt) · [reader notices](../../../reprise/runtime/modules/finale-reader-pilot/notices/).


## Release check: desktop shortcut and score-file icons

Run these checks against the actual candidate package, not just an unpackaged build.

- Keep the package identity and application ID stable across Store updates. On a clean Windows profile, verify that the package creates a visible desktop shortcut before the first launch, then launch from Start and that shortcut. Update from the previous signed Store build and verify the desktop icon before launching either entry. Reprise does not repair or create shortcuts on startup; verify that an existing shortcut is not rewritten at launch and that deliberately removing it does not recreate it at launch. The explicit Preferences action remains available for a missing or legacy shortcut.
- In Preferences, use **Create desktop shortcut** on a clean desktop, repeat it to check that no duplicate appears, and exercise an old Reprise Store shortcut left from an update. The new link should use the Windows app identity rather than a version-specific executable path. Verify that a different link with the same name or an existing link with launch arguments is not overwritten.
- Before packing, stage the Reprise document PNGs with [Copy-RepriseDocumentIcons.ps1](Copy-RepriseDocumentIcons.ps1). After packing, run [Test-RepriseDocumentIcons.ps1](Test-RepriseDocumentIcons.ps1) against the actual MSIX. A mismatched embedded icon or manifest reference blocks release. Confirm that the application executable also embeds the Reprise document icons.
- In Explorer, check both .mscz and .mscx after a Store update and on a clean profile. Repeat with MuseScore installed after Reprise, choosing Reprise as the default. Do not mask a packaging problem by clearing the icon cache or editing associations.

### Target-size application icons and Windows resource index

For a fresh, **unpacked** Store stage with its final AppxManifest.xml and the six base Assets files, create the application icon variants from the approved app ICO and generate an isolated Windows PRI index:

```powershell
$qa = Join-Path $out 'taskbar-assets-qa'
& "$root/buildscripts/packaging/Windows/Generate-RepriseTaskbarAssets.ps1" -SourceIco "$root/share/icons/AppIcon/RepriseAppIcon.ico" -OutputDirectory "$qa/variants"
& "$root/buildscripts/packaging/Windows/New-RepriseTaskbarResourceIndex.ps1" -BaseStage "$out/stage" -VariantAssets "$qa/variants/Assets" -OutputDirectory "$qa/index"
```

The two scripts refuse existing output directories. They validate the original ICO, the 42 target-size PNGs, the base assets and identity, the Microsoft-signed MakePri SDK tool, and the complete resource candidate map. Keep the audit files outside the final stage. Once both scripts pass, copy **only** the 42 PNGs into the new stage Assets directory and the verified resources.pri into its root; do not overwrite existing files. The MSIX verification allowlist must expect exactly these additional 43 paths and preserve all previous base icons and document associations. Do not copy the QA mirror, configuration, logs or audit records into the package.

Keep the desktop shortcut ICO (Assets/RepriseAppIcon.ico) in the final package, but never index it in resources.pri. The PNG app and score-file resources remain indexed. Windows otherwise produces an indirect ms-resource icon reference that may render as a blank page. On installation and on update, verify the desktop icon before launching the application. The application identity and its Square44x44Logo manifest reference remain unchanged. After packing, test signed Store installation and upgrade, Start and taskbar fresh/existing pins, light and dark themes, and 100%, 125%, 150% display scaling. The resource-map QA does not by itself establish the cause of an existing generic or white Windows taskbar icon.

## Current extension policy overlay (1.3.214)
The 1.3.211 values above identify the historical build. The current overlay extends the settings API with a read-only stored-value query and leaves policy choices to the extension. A new build requires the bridge and consolidated bundle explicitly.
Current framework overlay SHA-256: 4F884CF550D87F20C08EAD0457BCFEAF33B2D6A92B3721C1E31D1C9177ADC362. Verified framework tree: b8ad05e5b78dd63613eea5b018ae2ee2377ee318.

## Windows Store candidate 1.3.239

The compiled application code is commit `af80dd07bbbad05395b79de67ff5f9b4910abfac`; subsequent documentation and corresponding-source changes do not alter the executable. The candidate uses MuseScore revision `f9d465aa806cb800fea5d2540886e43576e16c59`, framework `ec2eb0d5cb70a889fbd530856f4bfc3cca1b7aef`, muse_deps `4dc7c4db3a6156cbf09738815b5768e77f0cc603`, Qt 6.10.2 MSVC x64 and the complete matching [framework overlay](muse-framework-overlay.patch). Apply this overlay once to the pinned framework; its SHA-256 is `76377318CD56C695C59479B63B4F21A87BC073528AFB05763F9C639A4D58D568`. It includes the fresh-install extension activation changes; do not stack the earlier historical overlays.

The build uses `REPRISE_PRODUCT_VERSION=1.3.239`, `CMAKE_BUILD_TYPE=Release`, `MUSE_APP_BUILD_MODE=release`, `REPRISE_WINDOWS_STORE=ON` and `MUE_BUILD_REPRISE_BRIDGE=ON`. The rest of the bundle, reader and dependency pins are as described above; the staged consolidated extension is byte-identical to the previous candidate.

The verified executable SHA-256 is `7830A4C6A4EDD0BB31DB827001F533D85475B8ADD4EFF6C0BFB68C942932F67A`. Local QA: 282 JavaScript tests, 213 native bridge tests (4 skipped), 43 audio and 6 extension tests passed. A synthetic score was tested in the Windows VM using the threaded renderer, including chord duration changes, Undo and repitching on two staves. This does not certify every crash scenario or a signed Store installation and upgrade.

## Windows Store candidate 1.3.242

The compiled application code is commit 757dd810f5728305e8c7b571a37e045bedc8dc8c; native regression test correction 92a1527925e049591c34a8587f7b9f8230cb62d6 and subsequent documentation changes do not alter the executable. The upstream MuseScore, framework and dependency pins, Qt 6.10.2 MSVC x64, matching framework overlay and other build options are unchanged from 1.3.239, with REPRISE_PRODUCT_VERSION=1.3.242 and the freshly staged consolidated extension bundle. The framework overlay SHA-256 remains 76377318CD56C695C59479B63B4F21A87BC073528AFB05763F9C639A4D58D568.

The verified application SHA-256 is 639421D4862F512627ABAF8515DB5DDDD8F2522159BEDD6CC479752579A37A6C. Package identity and approved artwork are unchanged; the executable and package version are updated. The staged extension contents and reader match the previous release. Local QA: 282 JavaScript tests; 218 native bridge tests with no failures (environment-gated skips remain); 43 audio and 6 extension tests passed. The straight and wavy glissando variants were verified under opposite score styles, refresh, Undo/Redo and save/reopen. The Windows QA candidate opened a synthetic score and successfully saved during playback. The final unsigned package was audited against the previous package, including every block-map hash, the application and document icon resources, and 42 qualified taskbar PNGs plus the neutral base. This does not certify every intermittent engine crash, signed Store installation, or Store certification.
