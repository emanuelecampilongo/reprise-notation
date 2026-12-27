# Get started with Reprise extensions

[Developer guide contents](README.md)

## 1. Read the system from the bundle inward

Start with the bundle manifest. An action specifies its title, script and where it appears; installed and enabled are different states. The project keeps tool choices, presets, visible text, local settings, gesture interpretation and toolbar actions in plugin bundles. The bridge owns authorization, input routing, scoped editor lifetimes and commit through native score operations. MuseScore remains responsible for engraving, playback, native shortcuts, score storage and Undo. A result returned by a scoped editor is not a general permission to modify a score.

**API availability.** The Reprise-registered JavaScript module is MuseApi.NotationGestures. The stock framework modules remain upstream APIs. The methods on editor objects and pointer callbacks are separate injected contracts, not separately require-able global APIs. Registration does not mean unrestricted access: trusted installed API2 scope, live enabled state, matching canonical manifest and declared local file matter. The ordinary Info form requires no tool privileges. A copied URI, user folder or hand-built manifest does not authorize privileged commands.

The installed product declares `contributes.initialActivation: [{enabled: true}]`. The native registry applies this generic default only for an unambiguous, non-legacy bundle from the installed extension directory when no stored choice exists. User-installed extensions cannot enable themselves with this declaration; an explicit disable is retained on reload, restart, and upgrade. This is activation only, not a privilege grant.

Read the [source-derived entry-point inventory](api-index.md) alongside the runnable bundle examples below. It distinguishes exported methods from internal QML/gesture hosts.

## 2. Add a labelled action without editing a native toolbar

Use the [Smart Shape manifest](../../runtime/modules/smart-slur/manifest.json) as the working example. Duplicate its pattern within an **authorized development bundle**: give the action a unique code, a clear title, the existing icon code and the relative script basename; use the manifest toolbar flag only when a visible button is intended. Use the same entry point for menu and toolbar rather than duplicating the edit. The [action script](../../runtime/modules/smart-slur/toolbar.js) selects the tool and the [gesture script](../../runtime/modules/smart-slur/gesture.js) owns how the gesture is interpreted. Do not copy the bundle’s identity into a separate extension. New arbitrary tools are not automatically trusted.

Verify enabled and disabled states, menu and toolbar availability, accessible label, re-entry and focus, cancellation without score mutation, and one Undo for one completed edit. Check [toolbar labels and overflow](concepts.md#toolbar-labels-and-overflow) at narrow widths.

### Worked example: add a toolbar action inside an approved development bundle

This example adds a **second entry point to the existing Smart Shape tool**, not a new engraving feature. Use an isolated package or the existing standalone Smart Shape development target. Do not copy the installed URI to a separate extension. In the approved Smart Shape bundle's existing `actions` array, add this object and put the new file beside `toolbar.js`:

```json
{
  "code": "open-shapes-demo",
  "title": "Open Shape Catalog (Demo)",
  "icon": "SLUR",
  "ui_context": "ProjectOpened",
  "show_on_toolbar": true,
  "show_on_appmenu": false,
  "path": "open-shapes-demo.js"
}
```

```js
// open-shapes-demo.js — same bundle as InlineCatalog.qml, Catalog.qml and gesture.js
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools) return;
    if (tools.showInlineTool("InlineCatalog.qml", "Smart Shape", "gesture.js", "catalog", true))
        return;
    if (tools.openEditor("Catalog.qml", "Smart Shape"))
        tools.arm("gesture.js", "catalog");
}
```

The action code must be unique within its bundle, and the action's installed relative asset must be included by packaging. Icon and title are plugin data; no native toolbar source change is needed. The icon in this exercise is a stock `SLUR` code; use the [installed product manifest](../../runtime/modules/product-info/manifest.json) for the vetted asset and localized label schema. The [consolidation script](../../runtime/compose-product-manifest.cjs) creates prefixed codes, verifies toolbar labels and restricts installed contribution assets; adding a button to the **consolidated** product also requires its validated label, placement and install declarations. Do not assume simply copying the object makes it a supported retail action.

The manifest fields are not permission grants. Trust comes from installation and host binding: an enabled API2 bundle with the expected canonical registered root, and a valid bundle-local action asset. A separate generic toolbar action can invoke ordinary MuseScore APIs; it cannot use privileged score/gesture capabilities just by listing a title or a URI. There is no flag that enables those capabilities for an arbitrary extension. Do not widen a bundle's trust or ship a duplicate action to test it.

Confirm the button is present only for the expected project and enabled bundle, that its accessible label and native-style icon are readable, and that switching tools hides stale previews. The button alone must not change the score; use a valid gesture, Cancel and one Undo separately. Remove the demo before creating a release package.


## 3. Worked examples: use the real bundle entry points

| Scenario | Working source and contract | Reproduce and inspect |
| --- | --- | --- |
| Arm, toggle or release a pointer tool | [Smart Shape entry](../../runtime/modules/smart-slur/toolbar.js), [release action](../../runtime/modules/smart-slur/exit.js), [gesture](../../runtime/modules/smart-slur/gesture.js). The JavaScript action acquires its own lease. The gesture uses host anchors, sampled targets, preview and commit; preview is not an edit. | Hold the second click and drag to the intended endpoint. Check correct tool selection, valid target, one Undo, and switch between two tools without stale previews. Disable only this tool and verify native input and other enabled tools. |
| Clef, meter and key editors | [Clef](../../runtime/modules/clef-picker/choose.js), [meter](../../runtime/modules/meter-picker/choose.js), [key](../../runtime/modules/key-picker/choose.js), and [scoped editors](concepts.md#scoped-editors-and-filtered-copy). Plugin QML proposes a typed edit. Host owns the selected staff or measure and validates the edit when applied. | Use a known score. Check Bass then Undo; bounded 4/4 to two 2/4 bars and rejected 3/4; concert key in written view and later boundary. Verify unaffected staff/parts and pitches separately. |
| Repeat boundary and existing Volta | [Repeat actions](../../runtime/modules/volta-picker/quick-actions.js), [picker entry](../../runtime/modules/volta-picker/choose.js), [manifest](../../runtime/modules/volta-picker/manifest.json). Selection-based host calls are distinct from choosing labels and presets. | Select an existing ending, test a no-op, Cancel and a changed label/hook. Test insertion/boundaries and actual playback order as separate cases; an edited glyph does not prove playback. |
| Point or range marking copy | [Copy manifest](../../runtime/modules/mark-copy/manifest.json), [pointer gesture](../../runtime/modules/mark-copy/gesture.js), [filtered-copy behavior](concepts.md#scoped-editors-and-filtered-copy). The gesture drives anchor, preview and editor requests; a scoped copy object bounds allowed operations. | Copy only articulations and then only dynamics. Check that destination notes and rhythm stay intact; verify preview/cancel, range limits and one Undo. |
| MetaTools editor and applied marking | [Configure action](../../runtime/modules/metatools/actions.js), [editor](../../runtime/modules/metatools/Assignments.qml), [gesture](../../runtime/modules/metatools/gesture.js). The bundle owns assignment semantics; the host checks scope, edit lifetime and native score drop. | Change one assignment, compare Cancel and OK, reopen and restart. Test physical hold-and-click in each intended context; verify native shortcuts outside the tool. A mocked hit/selection test is not a physical gesture test. |
| Keyboard entry and live MIDI | [Entry action](../../runtime/modules/speed-entry/toggle.js), [keyboard mapping](../../runtime/modules/speed-entry/keyboard.js), [MIDI policy](../../runtime/modules/speed-entry/midi-duration.js), [rhythmic entry and MIDI checks](concepts.md#rhythmic-entry-and-midi). The bundle interprets keys/duration/advance; host scopes edit tokens and writes via native transactions. | Check note/chord/rest and individual GUI Undo/Redo, cancel and lease loss. Test physical Italian keyboard and a real MIDI device separately. A MIDI unit fixture does not establish hardware parity. |
| Audition and playback | [Scrub policy](../../runtime/modules/metatools/scrub-audition.js), [play-at-point](../../runtime/modules/metatools/play-from-point.js). Use sampled onsets instead of arbitrary score access. | Work with multiple staves and a shared track. Compare transient audition to ordinary playback; stop or disable and verify native mixer state is unchanged. |
| Preferences, normal mode, and Info | [Product bundle manifest](../../runtime/modules/product-info/manifest.json), [integrated settings form](../../runtime/modules/product-info/IntegratedPreferences.qml), [normal-mode action](../../runtime/modules/product-info/normal-mode.js). Bundle-owned values are not a general native INI interface. | Use a fresh and existing profile. Check English/Italian, keyboard navigation, disabled state, Cancel, save and restart; distinguish a Reprise-only reset from native reset. Inspect real host wiring before relying on older prototype notes. |
| Register a file reader | [Finale bundle manifest](../../runtime/modules/finale-reader-pilot/manifest.json), [helper build and smoke guide](../../runtime/modules/finale-reader-pilot/README.md). A pinned, enabled provider exposes a suffix to the generic registry; the helper consumes bytes through stdin and emits MusicXML, which goes through the native reader. It is not a writer or a public script-launch API. | Test disabled/enabled Ctrl+O and drag/drop, bad input, original SHA, new MSCZ and reopening. Do not infer layout, written-transposition or complex-voice fidelity from structural import. |

## 4. Build and verify an exact Windows candidate

Record the main commit, framework/submodule pins, dependency pins, architecture, toolchain and CMake configuration. Use the existing app CMake entry point; [src/app/CMakeLists.txt](../../../src/app/CMakeLists.txt) is authoritative for build and install options. MUE_BUILD_REPRISE_BRIDGE and each MUE_INSTALL_REPRISE option control build-time inclusion. None is a substitute for verifying runtime state in the packaged profile. Use the linked reader guide for the separate source-only helper and explicit package inclusion. See [version identifiers](review-build.md#version-identifiers) for the distinction between the product, notation engine and package.

Run focused native, Node or Qt tests appropriate to the touched contracts; record skipped/disabled tests separately. GUI verification must start through the user's actual menu, button, shortcut or Open dialog, not only a script or created object. Use a disposable score and profile. Save the original hash; test transaction/Undo, cancellation and enabling/disabling in an existing session. Check an untouched fresh install separately. State precisely which platform, version, keyboard/layout and settings were exercised.

## 5. Release review, not a publication recipe

Verify the exact signed Windows package identity, version, architecture, contents and clean install/upgrade. Check branding, English and Italian text, native behavior when Reprise is disabled, opt-in and intended fresh defaults, and the Reprise-only reset scope. Compare helper binary, pinned dependencies, third-party notices and corresponding source against what is actually distributed; a historical test bundle or source archive is not the final package. Keep upstream copyright and credits. Do not infer Store or licensing readiness from a local build. Approval, final QA and publishing remain separate decisions.

## 6. Copyable Reprise API reference

Use the [callable examples](callable-examples.md) for all importable Reprise methods, real manifest-action excerpts and scoped JS/QML patterns. The signature index is an internal diagnostic inventory, not a public surface.

Read the [Annotation and note-entry examples](callable-examples.md#annotation-anchors-range-marks-and-note-entry-13123) for the annotation editor contract and native note-entry lifecycle.

Read [Cursor-only pointer handling and pending entry state](callable-examples.md#cursor-only-pointer-handling-and-pending-entry-state) for the split between host and extension. See [Build and verification](review-build.md) for reproduction and verification boundaries.
