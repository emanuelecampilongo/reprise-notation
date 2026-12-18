# Work through real extension tasks

[Developer guide contents](README.md)

## Exercise A: from an action to one undoable score edit

1. Open a copy of a short score in an isolated development profile. Select a whole measure by clicking empty measure space; for clefs, also try a single note. Close text entry before invoking the action.
2. Read `runtime/modules/clef-picker/choose.js` and its manifest together. A registered action runs `main()` (or its manifest-declared function); it does not receive arbitrary score handles. Use the existing action verbatim before changing its label or experiment.
3. Open its native-styled QML and follow `scoreEdits` from the offer host into the form. Display its context, choose a real palette ID and check the returned status before dismissing. The preview image is not the command. Do not retain `scoreEdits` when the window closes.
4. Perform the edit, undo once and redo once. Compare the selected and surrounding measures, staff, and part. If the selection moves while the dialog is open, reject rather than applying the choice to the new target. Repeat after disabling the extension.

Copy these examples **inside an authorized host form**, not into the console:

```qml
// Demonstration fragment: the existing form supplies scoreEdits.
function describeClefScope() {
    if (!scoreEdits) return ""
    const data = scoreEdits.clefContext()
    if (!data || !data.staffGroup) return ""
    return data.staffGroup + " / " + data.currentClef
}
function previewQuarterDots() {
    if (!scoreEdits) return {}
    return scoreEdits.previewSelectedDurationReflow(1, 4, 1)
}
```

The duration preview never mutates; do not treat a usable preview as permission to edit later without applying through the same still-live scope. Reflow may redistribute durations across existing locations; do not use it as a generic duration setter. Unsupported voice, notation dependencies or insufficient safe space are reasons to refuse an edit rather than lose music.

## Exercise B: make preferences transactional

The integrated form separates staged edits from persistence. Read `{revision: string, value: object}` when opening. An empty string is a valid initial revision; an empty map means the port is unavailable. Edit a copy in QML; on OK compare against the original revision. The revision is opaque (including an empty initial value); do not parse it. The storage layer accepts a compact JSON representation at most 16,384 bytes and serializes writers with a non-blocking lock. Return an explicit UI state on conflict and offer to reload; never silently overwrite the new revision. Closing the form or disabling the contributor revokes access to the corresponding ports.

```qml
property var baseline: null
function beginEdit(port) {
    const current = port ? port.read() : ({})
    baseline = typeof current.revision === "string" ? current : null
}
function saveSetting(port, value) {
    if (!port || !baseline) return false
    const draft = Object.assign({}, baseline.value, { showTutorial: value })
    const next = port.compareAndSetRevision(baseline.revision, draft)
    if (!next) return false          // stay open; reload after user review
    baseline = { revision: next, value: draft }
    return true
}
```

Test by opening two authorized editors for the same preference store (or running the CAS fixture): create two snapshots, change A, attempt B with its original revision, then refresh B. Do not use the store for credentials, source score bytes or unbounded caches.

## Exercise C: distinguish an action, a gesture and an input policy

A button can show an editor or arm the plugin's own tool; a gesture captures a candidate and previews it; a policy returns a validated request. Never make edits in a paint callback. Store source state in the plugin session and use the explicit native action at commit, not a series of artificial keypresses.

```text
manifest action → require("MuseApi.NotationGestures") → own tool lease
pointer or key event → injected callback → capture/sample or typed request
live scope + matching target → validated native command → one Undo
cancel / score switch / lost lease → discard local session and preview
```

In `smart-slur/gesture.js`, follow begin/move/finish. Destination hit testing uses view coordinates; do not assume the same x/y after scrolling or zooming. In `speed-entry/computer-keyboard.js`, follow `rhythmKey` into its policy: an input token only represents the current event and target; never cache it across asynchronous work. Look at the actual rhythm result receipt before clearing transient state. A consumed key does not prove a score edit occurred.

| Input surface | Arguments / result | Lifecycle checks |
| --- | --- | --- |
| `begin`, `move`, `finish` | `(host, x: number, y: number, doublePress: boolean, option: string, modifiers)`; take the exact return contract from the corresponding handler, not a generic edit receipt. | Required exports. Invalid script or throw disables callbacks for that session; disabled extension cannot receive calls. |
| `key` | `(phase, key, plain: boolean, keypad: boolean, repeat: boolean, host)`; return a handling decision. | Normalize physical keypad/row/locale behavior through host data; let irrelevant keys pass through. |
| `profileEntryCommand`, `profileNoteKey` | Each receives one input object; return only a command recognized by the matching native validation branch. | Context/profile checks are repeated on the host. A similarly named command in another callback is not equivalent. |
| `profileNativeInputKey`, `profileNativeInputChoice` | Key: `(articulationApi, input)`; choice: `(articulationApi, id: string, value: string)`. | Empty choice can indicate cancel or stale target. Never interpret empty as a new notation action. |
| `profileKey` | `(host, input)`; interpreted by the profile router. | Wrong profile or typing context must keep other shortcuts intact. |
| `rhythmKey` | `(phase, key, plain, keypad, repeat, active, token, settings, layoutBracket, snapshot)`; current snapshot may include generation, held MIDI pitches `[{pitch, velocity}]`, entry duration and appearance. | Optional fields are not false defaults. Empty token means no request authorization. MIDI capability and held-note lease are separate. |
| `inputReset` | No arguments; clears the bundle's transient input state. | Test Escape, score change and MIDI device loss separately. |
| `inputOverlay` | Geometry object: `{entryX, entryTop, entryHeight, measureLeft, measureWidth, staffSpace, referencePitchY, diatonicStepHeight}`; return `[[x,y,width,height], ...]` or `[]`. | At most 32 finite rectangles; width/height positive and bounds checked. Empty or malformed output paints nothing. No mutation here. |
| `pointerInNoteInput`, `noteInputPointerPolicy` | Exported values, not functions: boolean and optional string `"cursor-only"`. | Applies only when the eligible tool actually owns live note input; not a global override. |
| `fixedMidiBatch`, `rhythmicEntryResult` | Internal event bindings supplied by the scoped rhythmic bridge; use the installed Speed Entry consumers, not a free-standing event listener. | Do not route a physical device to both native remote handling and plugin capture. Recheck device epoch before delayed work. |

Read the exact `QJSValue::call` sites in `scriptedpointertool.cpp` whenever changing callback arguments. New optional arguments should be appended; existing tools must still disarm and handle focus changes. API2 `require` returns the module, not a persistent per-document session.

## Exercise D: optional score reader, from manifest to a native score

At this revision the protected host recognizes a **packaged contribution**, not an arbitrary JavaScript file-reader API. The following is the reader bundle's contribution shape; put any new provider through a separate host/package review, not by borrowing this ID or executable name.

```json
{
  "reprise.reader.v1": [{
    "labels": {"en":"Finale scores","it":"Partiture Finale"},
    "suffixes":["musx"],
    "preference":{"key":"finaleImportEnabled","defaultEnabled":true},
    "helper":"reprise-finale-reader.exe"
  }]
}
```

The normal configure leaves reader packaging off. Explicit consolidated engineering stages use `stage-product-review.cjs --reader-pilot`; see its usage for required paths. Build the Windows x64 helper *before* host configure from clean musxdom `dcc858ddc61a4600a762798d18344d057c872868`, source-pinned pugixml 1.15 and zlib 1.3.1. Use the helper's `PinnedSources.cmake`, not a downloaded replacement binary. Then configure the same staged bundle for both `REPRISE_REVIEW_BUNDLE_DIR` and `REPRISE_TRUSTED_READER_PILOT_BUNDLE`; set `MUE_INSTALL_TRUSTED_FORMAT_READER_PILOT=ON` and point `REPRISE_TRUSTED_READER_PILOT_HELPER` at that exact build. Rerun configure when any pinned manifest or helper byte changes. Save toolchain, pins and digests with verification results. No reader changes are needed in the core for each format.

Eligibility is not implied by `defaultEnabled`: installation, protection/integrity checks, active plugin and the preference must still authorize the attempt. The host checks both filter visibility and dispatch; the helper receives bytes over stdin, emits MusicXML to stdout, and is not authorized to write the original. The native MusicXML reader opens that structural result. Compare source hashes and save changes to a new MSCZ path. Good structural examples include independent voices, note ties, supported written slurs and additive/compound meter; original geometry, linked parts, some key/meter/voice cases and custom symbols are not guaranteed. See [the 1.3.174 reader scope](concepts.md#reader-scope) for working features and current limits. A successful import does not certify playback, layout, transposing instrument metadata, OS sandboxing or rights clearance. Ship third-party notices only with reviewed corresponding artifacts, and record excluded files and negative controls as well as successes.
