# Callable Reprise examples

[Developer guide contents](README.md)

[Reprise source](../../../reprise). The examples below are **source-checked**, not newly executed in a running app. Use each inside the named installed, enabled and authorized API2 bundle, with its companion files and manifest. They are not portable scripts for arbitrary third-party extensions.

## Importable module: MuseApi.NotationGestures

In a manifest-declared JS action, import once before the calls below:

    const tools = require("MuseApi.NotationGestures");
    if (!tools) return; // inside main(); host/module unavailable

Call one example per action. Filenames are relative basenames in the matching bundle, not user paths. Titles are display strings.

| Purpose and bundle | Copyable call inside the action | Result and refusal handling |
| --- | --- | --- |
| Clef gesture | tools.toggle("measure-gesture.js"); | True means armed; false can mean toggle-off or refusal. |
| Mark Copy with explicit policy | tools.toggle("gesture.js", "articulations"); | Bundle-defined option, not a native command name. Same toggle result. |
| Smart Shape fallback, after opening its catalog | tools.arm("gesture.js", "catalog"); | Requests arming rather than toggling off. False means it did not arm. |
| Smart Shape exit | tools.disarm("gesture.js"); | Releases the calling bundle's matching tool only. False is not permission to stop another tool. |
| Product Info normal mode | tools.releaseOwnTool(); | No arguments. Releases only the caller's tool. |
| Keyboard Entry | tools.toggleRhythmicTool("keyboard.js", "keyboard", ""); | Script, source and bundle mode. Same toggle result; the default cursor is native. |
| Computer Keyboard entry | tools.toggleRhythmicToolWithCursor("computer-keyboard.js", source, option, "plugin-overlay"); | Source and option come from the binding script below. Use native or plugin-overlay; measure-frame is a compatibility spelling, not a native shape. Unsupported source/cursor returns false. physical-midi requires the installed held-MIDI review configuration and is not authorized by a development override. |
| Smart Shape catalog | tools.showInlineTool("InlineCatalog.qml", "Smart Shape", "gesture.js", "catalog", true); | QML, title, policy script, option, optional stock-palette-icons flag (default false). True if inline host accepted; source falls back to a scoped dialog. |
| MetaTools audition | tools.openSelectedStaffEditor("Audition.qml", "Audition onset"); | True if the scoped editor opens. If false, prompt for a suitable note/rest or selection; do not retry against another scope implicitly. |
| MetaTools Expressions | tools.openSelectedAnnotationEditor("ExpressionsPicker.qml", "Expressions"); | Annotation-anchor editor; true if opened, not whether an edit succeeds. See the worked example below. |
| MetaTools articulations | tools.openSelectedMarkEditor("ArticulationsPicker.qml", "Articulations"); | Same result, with mark-selection scope rather than staff scope. |
| Clef picker | tools.openSelectedMeasureEditor("Picker.qml", "Change clef"); | Same result with the selected-measure editor contract. |
| Volta custom | tools.openSelectedWholeMeasureEditor("CustomEnding.qml", "Repeats"); | Same result with the whole-measure scope. |
| Existing Volta | tools.openSelectedRepeatEndingEditor("Picker.qml", "Repeats"); | Same result with selected ending context; false allows the bundle's explicit measure-editor fallback. |
| Repeats quick boundary | tools.setSelectedMeasureSpanRepeatBoundaries("gesture.js", true, false, false); | Script plus start-before, end-after and start-after flags. True indicates the native operation accepted; false means no successful edit. |
| Repeats quick pair | tools.insertSelectedPairedRepeatEndings("gesture.js"); | Uses the same active owned measure context. False means no successful edit. |
| Keyboard Entry settings | const options = tools.scopedToolPreferences("computer-keyboard.js"); | Read-only scoped map; absent values need safe defaults. It is not all app settings. |
| Compatible MIDI check | const midi = tools.hasCompatibleMidiInput(); | No arguments. False means no usable compatible source or unauthorized/unavailable scope, not necessarily disconnected hardware. |
| MetaTools configured preferences | if (!tools.openConfiguredPreferences()) tools.openEditor("PreferencesSection.qml", "Configure Metatools"); | First call has no arguments and returns true if the configured route succeeded. The fallback is a bundle-local editor, not arbitrary URL dispatch. |
| Speed Entry toolbar settings | tools.openEditor("ToolbarPreferences.qml", "Speed Entry toolbar"); | QML basename and display title; true if opening succeeded, not proof the user saved. |

### Complete runnable action excerpts

These source excerpts preserve the bundle's real guards and fallback behavior. They are alternative files, not a single combined action.

#### smart-slur/toolbar.js

    // SPDX-License-Identifier: GPL-3.0-only
    function main() {
        const tools = require("MuseApi.NotationGestures");
        if (!tools) return;
        if (typeof tools.showInlineTool === "function" && tools.showInlineTool("InlineCatalog.qml", "Smart Shape", "gesture.js", "catalog", true)) return;
        if (tools.openEditor("Catalog.qml", "Smart Shape")) {
            tools.arm("gesture.js", "catalog");
        }
    }

#### speed-entry/computer-keyboard-toggle.js

    // SPDX-License-Identifier: GPL-3.0-only
    function toggleEntry(tools, source, option) {
        if (!tools) return false;
        if (typeof tools.toggleRhythmicToolWithCursor === "function") {
            return tools.toggleRhythmicToolWithCursor("computer-keyboard.js", source, option, "plugin-overlay");
        }
        return tools.toggleRhythmicTool("computer-keyboard.js", source, option);
    }
    function main() {
        const tools = require("MuseApi.NotationGestures");
        if (toggleEntry(tools, "keyboard", "")) {
            api.log.info("Computer Speed Entry armed: click an eligible note or rest, or press N. Choose a pitch with Caps Lock and a letter, then press 1-8.");
        }
    }
    function toolbar() {
        const tools = require("MuseApi.NotationGestures");
        if (tools && typeof tools.hasCompatibleMidiInput === "function" && tools.hasCompatibleMidiInput()
            && typeof tools.scopedToolPreferences === "function"
            && tools.scopedToolPreferences("computer-keyboard.js")?.useHeldMidiPitches !== false) {
            heldMidi();
        } else {
            main();
        }
    }
    
    function heldMidi() {
        const tools = require("MuseApi.NotationGestures");
        if (toggleEntry(tools, "physical-midi", "held-midi")) {
            api.log.info("MIDI Speed Entry armed: click a note or rest to enter by duration. With Caps Lock off, hold MIDI notes and press a duration. With Caps Lock on, choose a fixed duration and then tap notes.");
        }
    }

#### metatools/actions.js

    // SPDX-License-Identifier: GPL-3.0-only
    function articulations() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.toggle("articulations.js");
    }
    function chooseArticulations() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.openSelectedMarkEditor("ArticulationsPicker.qml", "Articulations");
    }
    function expressions() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.toggle("expressions.js");
    }
    function configure() {
        const tools = require("MuseApi.NotationGestures");
        if (tools && !(typeof tools.openConfiguredPreferences === "function" && tools.openConfiguredPreferences()))
            tools.openEditor("PreferencesSection.qml", "Configure Metatools");
    }
    
    function auditionOnset() {
        const tools = require("MuseApi.NotationGestures");
        if (tools && !tools.openSelectedStaffEditor("Audition.qml", "Audition onset"))
            api.interactive.info("Audition onset", "Select one note or rest before opening the audition.");
    }
    
    function playFromPoint() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.toggle("play-from-point.js", "all");
    }
    function playStaffFromPoint() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.toggle("play-from-point.js", "staff");
    }
    
    function scrubAllStaves() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.toggle("scrub-audition.js", "all");
    }
    function scrubOneStaff() {
        const tools = require("MuseApi.NotationGestures");
        if (tools) tools.toggle("scrub-audition.js", "staff");
    }
    
    function chooseExpressions() {
        const tools = require("MuseApi.NotationGestures");
        if (tools && !tools.openSelectedStaffEditor("ExpressionsPicker.qml", "Expressions"))
            api.interactive.info("Expressions", "Select one note or rest to add an expression, or select a tempo to edit it.");
    }

#### volta-picker/quick-actions.js

    // SPDX-License-Identifier: GPL-3.0-only
    const tool = "gesture.js";
    
    function refused() {
        api.interactive.info("Repeats", "This repeat cannot be applied to the selected measures.");
    }
    
    function boundaries(startBefore, endAfter, startAfter) {
        const tools = require("MuseApi.NotationGestures");
        if (!tools || !tools.setSelectedMeasureSpanRepeatBoundaries(tool, startBefore, endAfter, startAfter)) refused();
    }
    
    function pairedEndings() {
        const tools = require("MuseApi.NotationGestures");
        if (!tools || !tools.insertSelectedPairedRepeatEndings(tool)) refused();
    }
    
    function customEnding() {
        const tools = require("MuseApi.NotationGestures");
        if (!tools || !tools.openSelectedWholeMeasureEditor("CustomEnding.qml", "Repeats")) refused();
    }
    
    exports = { boundaries, pairedEndings, customEnding };

#### volta-picker/choose.js

    // SPDX-License-Identifier: GPL-3.0-only
    function main() {
        const tools = require("MuseApi.NotationGestures");
        if (!tools) return;
        if (tools.openSelectedRepeatEndingEditor("Picker.qml", "Repeats")) return;
        if (tools.openSelectedWholeMeasureEditor("Picker.qml", "Repeats")) return;
        api.interactive.info("Repeats", "Select one note or rest, a range of complete measures, or an existing repeat ending line.");
    }

## Injected hosts: do not import these as modules

The action opens a host that supplies the object for the current bundle and selection. Do not retain it after the dialog or gesture closes, pass it to another bundle, or attempt to synthesize its authorization.

### Pointer callbacks: anchors and previews

Within the Smart Shape gesture, keep the host received from begin/move/finish. Calls like these have meaning only after a valid capture. Sampled endpoint state is bound to the current gesture, not a general coordinate query.

    if (!host.captureStart(x, y, 9, true)) return false;
    const target = host.sampleTarget(x, y, 14, true);
    if (target && target.later && target.sameStaff) {
        host.showSpanPreview("slur", x, y, true);
    }

The released gesture clears the preview even if it cannot commit. Use commitSpan only after the bundle validates the released endpoint; its boolean reports acceptance. Other gesture hosts use the same structure but different contracts: [mark copy](../../runtime/modules/mark-copy/gesture.js) samples or stores anchors, previews then commits only on an accepted release; [audition](../../runtime/modules/metatools/scrub-audition.js) samples an onset and uses the scoped playback/audition methods, not a generic mixer API.

### QML editors: selection, native edit result, and settings

In the installed Clef picker, the injected scoreEdits object owns the current measure selection. The bundle chooses a catalog id. The returned status is not a boolean; handle stale state and other failures before closing.

    const outcome = scoreEdits?.changeSelectedClef(clef.id) ?? "stale";

The existing [Clef picker](../../runtime/modules/clef-picker/Picker.qml) shows the enclosing handler and outcome UI. For other scopes see the [key picker](../../runtime/modules/key-picker/Picker.qml), [meter picker](../../runtime/modules/meter-picker/Picker.qml) and [Volta picker](../../runtime/modules/volta-picker/Picker.qml). Do not pass an arbitrary object or rebuild the selection in QML.

In the existing [Passage Copy form](../../runtime/modules/product-info/PassageCopy.qml), the injected scoreEdits object exposes copy limits and returns a status such as applied, not an unrestricted clipboard or layout writer. In a multiple-copy branch the actual call is:

    root.scoreEdits.copyMultiple(root.down, root.effectiveCopies)

The markings branch supplies the two filtered categories. Inspect the result, preserve the original target rhythm, and do not close on a failed operation. Use the actual form to see validation and the reported status.

The scoped settings port holds bundle-owned data only. Work on a separate draft, read the current snapshot including its revision, and compare-and-set on explicit Apply. A stale revision must not silently overwrite another edit. Read, compareAndSet and compareAndSetRevision are injected host declarations, not global storage methods. See the [MetaTools settings form](../../runtime/modules/metatools/Assignments.qml) and [product preferences](../../runtime/modules/product-info/ProductPreferences.qml) for the actual host usage. The exhaustive [signature index](api-index.md) includes additional implementation hooks for diagnostics, not contract or support promises.

## Annotation anchors, range marks and note entry (1.3.123)

### Open Expressions for the current annotation selection

Use this API2 action inside the installed, enabled and authorized MetaTools bundle, next to its existing ExpressionsPicker.qml. It is not a stock MuseScore API or an arbitrary file opener.

```js
function chooseExpressions() {
    const tools = require("MuseApi.NotationGestures");
    if (tools && !tools.openSelectedAnnotationEditor("ExpressionsPicker.qml", "Expressions"))
        api.interactive.info("Expressions", "Select notes, rests or measures to add an expression, or select a tempo to edit it.");
}
exports = { chooseExpressions };
```

The two arguments are a bundle-relative QML basename and a display title. The Boolean reports whether the scoped editor opens, not whether the selection accepts a specific mark, and not whether the score changed. The host can refuse unauthorized callers, rejected assets or unavailable editor context. The accepted QML receives selection-scoped `scoreEdits`; disabled controls should check that binding separately. Selection or score changes can invalidate captured targets.

In the existing editor, these are alternative button handlers, not a series of edits to run together:

```qml
// In the scope of the existing picker with required property var scoreEdits.
onClicked: {
    if (!scoreEdits || !scoreEdits.canApplySelectedMark())
        return
    if (scoreEdits.applySelectedMark("dynamic", "mf"))
        root.finished(true)
}
```

To place a fermata on an individually selected ordinary rest, use the Articulations editor via `openSelectedMarkEditor("ArticulationsPicker.qml", "Articulations")` and call `scoreEdits.applySelectedMark("fermata", "fermataAbove")` in the same guard. Not every articulation can be placed on a rest. Native placement and selection filtering still apply.

- For an annotation range, the host uses the first eligible chord or ordinary rest in each selected staff; it does not mark every note. Select a visible empty measure with an ordinary measure rest to add an expression without entering a dummy note. The range is bounded to 128 measures; collapsed multimeasure rests and annotation ranges in scores with linked parts are rejected. An unresolved required staff invalidates the batch.
- Discrete multi-selection resolves eligible note/rest anchors, coalescing duplicate staff/onset positions. Tempo and Swing use a single earliest score-wide anchor; staff-local expressions can land on several staves. The annotation batch avoids identical duplicates; an existing different tempo at the chosen onset is not replaced implicitly. A true result may mean the batch was already present and no Undo step was added.
- Mark-range handling and annotation anchors are different scopes. Use the existing Articulations picker for supported range marks; do not infer that every subtype, every rest or every target list behaves like an individual fermata.

### Interoperability with native note input and shortcut profiles

Entering native note input releases the active pointer tool. If the matching inline panel belongs to that tool and storage scope, it closes; the host does not close an unrelated modal or disable the extension. This is native view lifecycle behavior, not a new importable script call. With a pointer tool armed, press the native Note Input command and confirm the tool indicator clears, note entry works and Escape does not resurrect the tool. Repeat without an inline panel and with the keyboard/rhythmic tool path to detect unintended cross-tool releases.

Accidental parentheses on plain `P` are Finale 27 profile policy, not a new global shortcut or an importable method. The bundled policy leaves other effective commands alone except that it can supersede the usual piano-keyboard action in an eligible notation context; armed tools take first refusal. Compare an eligible selected accidental with an ineligible target, another profile, an explicit conflicting assignment, and a text editor. Do not treat source inspection as a physical-keyboard or full parity test.

**Evidence boundary:** Source-checked against the release snapshot; examples were not individually rerun in the application. Test or package the optional reader only through the protected contribution workflow.

## Cursor-only pointer handling and pending entry state

The plugin can choose what a **scoped rhythmic input lease** means. Three layers remain distinct:

| Layer | Example | Outcome |
| --- | --- | --- |
| Importable API action | `toggleRhythmicToolWithCursor(script, source, option, "plugin-overlay")` | Arms/toggles an authorized tool. Opening an action is not a score edit. |
| Injected gesture callbacks | `begin(host, x, y, doublePress, option)`, `inputOverlay(geometry)`, `noteInputPointerPolicy: "cursor-only"` | The plugin interprets authorized pointer events and returns rectangles for the host to draw. The `host` exists only for callbacks of the active lease. |
| Internal notation service | `INotationNoteInput::prepareDuration(duration)`, `setTabInputString(visualLine)` | Host-validated native pending state. Neither is a public method on `MuseApi.NotationGestures`. |

### Note-input presentation

Use `native` for the standard cursor. Both `plugin-overlay` and the compatibility name `measure-frame` request an overlay on an eligible standard staff. The active tool can return up to 32 rectangles in score coordinates, each written as `[left, top, width, height]`. The host checks finite coordinates, positive dimensions and bounds within 32 staff spaces of the measure horizontally and the entry vertically. An empty array, invalid geometry or a rejected rectangle leaves the native cursor or ruler in place.

```js
function inputOverlay(g) {
    const width = 0.1 * g.staffSpace;
    return [[g.entryX - width / 2, g.entryTop, width, g.entryHeight]];
}
```

Keep `inputOverlay` and `profileNoteInputPreview` free of edits and side effects. The host can request presentation data repeatedly on the GUI thread. It prepares the current view before painting, so drawing needs no JavaScript session and creates no Undo entry. When checking a new tool, change staves, disable its overlay and leave note input. Verify that the previous marks disappear and that a native cursor returns when appropriate.

### Scoped previous/next entry navigation

An approved rhythmic callback may return `{token, kind: "entry-move", direction: "previous"}` or `"next"`. The host validates the current score, cursor revision, track and lease; it selects the exact destination and synchronizes the input segment without an Undo transaction or score write. It skips only missing entries and gap rests on that track, may enter one adjacent eligible measure, and does not jump to another voice or staff. At the end-of-score boundary, `snapshot.navigationOnly` permits only this navigation request; other typed edits remain inadmissible. The plugin decides which key events to handle and must return a Boolean for shortcut override rather than writing at that phase. No keyboard mapping belongs to the native implementation.

### CursorOnly: move the caret without entering a note

The [shipped source](../../runtime/modules/speed-entry/computer-keyboard.js) exports `pointerInNoteInput:true` and `noteInputPointerPolicy:"cursor-only"` on its approved rhythmic script. `CursorOnly` is the C++ policy enum; the string is the manifest-independent script value. For comparison, this minimal callback set can replace the pointer part of that script in a disposable build; use the actual `computer-keyboard.js` to test the rest of Speed Entry:

```js
let start = null;
let dragged = false;
let heldMidi = false;
function begin(host, x, y, isDoublePress, option) {
    start = null;
    dragged = false;
    heldMidi = option === "held-midi";
    if (isDoublePress || !host.captureInputPosition(x, y)) return false;
    start = {x, y};
    return true;
}
function move(host, x, y) {
    if (start && Math.abs(x - start.x) + Math.abs(y - start.y) >= host.platformDragDistance())
        dragged = true;
}
function finish(host, x, y) {
    move(host, x, y);
    const click = start && !dragged;
    start = null;
    if (click) host.enterNoteInputAtCapturedPosition(heldMidi);
}
function inputOverlay(g) {
    const width = g.staffSpace;
    const thickness = width * 0.12;
    return [[g.entryX - width / 2, g.referencePitchY - thickness / 2, width, thickness]];
}
exports = {
    begin, move, finish, inputOverlay,
    pointerInNoteInput: true,
    noteInputPointerPolicy: "cursor-only",
    inputReset: () => { start = null; dragged = false; heldMidi = false; }
};
```

Inputs are view-space coordinates for capture/callbacks, and logical score-space geometry for overlay output. `captureInputPosition(x,y)` is false when it cannot acquire an eligible rhythmic target. `enterNoteInputAtCapturedPosition(byDuration)` revalidates the captured position and may refuse stale or unsupported targets; no note is inserted just by moving the caret. `displayedStepAt(viewY)` resolves the optional diatonic step for the active view; the live policy uses it to update pitch display. An invalid or empty overlay falls back to the native cursor. In cursor-only mode, the native mouse path suppresses the shadow note and doesn't turn an otherwise unhandled primary/secondary start into a score insertion/deletion; middle-button panning remains native. An ordinary native session has neither property enabled. Test a valid click, drag, unsupported target, double-click, right click, middle-button pan, switching view and disarming. A click must leave score content and Undo unchanged.

### Pending duration and optional TAB string commands

These are **typed replies from the installed profile's existing `profileEntryCommand(input)` callback**, not imports, command-dispatch URLs, extension permission fields, or unrestricted editor methods. The host checks context again when it commits. The selectors below isolate and illustrate source behavior; use the full [profile source](../../runtime/modules/product-info/finale-pointer-policy.js) for complete stock handling and fallbacks.

```js
// Place inside the approved profile policy; input comes from the scoped host.
const durations = ["128th","64th","32nd","16th","eighth","quarter","half","whole","breve"];
function choosePendingOrTab(input) {
    if (input.inputMethod !== "by-note-name") return null;
    if (input.staffGroup === "standard" && input.keypad && input.modifier === "plain") {
        const match = /^Num\+([1-8])$/.exec(input.physical);
        if (match) return {kind:"prepare-duration", value:durations[Number(match[1])]};
    }
    if (input.staffGroup !== "tablature" || input.settings?.finaleTabKeypad !== true) return null;
    if (!input.keypad && input.modifier === "plain" && /^[1-9]$/.test(input.key)
        && input.physical === input.key)
        return {kind:"set-tab-input-string", value:Number(input.key)-1};
    if (input.modifier === "plain" && ["Return","Enter","Num+Enter","Num+Return"].includes(input.physical))
        return {kind:"enter-fret", value:0};
    return null;
}
```

- **Prepare duration:** supported spelling values are the nine strings above. The host changes the *pending* duration, not a selected note/rest, and creates no Undo step. The native service can retain pending duration into the next by-note-name entry session. The selection-mode acceptance, modifier/laptop handling and optional Boolean `rest` differ from this minimal example: `rest` is accepted only in active note input. In contrast, `retime-selected-entry` needs a valid timed target and can change the score. Test selection vs active entry, wrong method, invalid value, and no score mutation until actual insertion.
- **Start Simple Entry from Selection:** the host offers the selection-keypad input method with a physical keypad digit. The installed policy maps a plain Num+1 through Num+8 to a start-simple-entry request with the corresponding duration name when no contextual binding takes precedence. The host checks score/view eligibility and native shortcut conflicts, prepares the duration and enters by-note-name input without writing a note. Test the same key with a selected note, an empty selection and an active competing tool.
- **Set TAB string:** zero-based visual string index, checked against actual eligible staff and tuning. The native operation returns false on an unavailable string. A recognized but unavailable in-range string request can be consumed without an edit; it is deliberately not replayed as a fret shortcut. On other staves or with opt-in off, return null from policy and keep the native path. Test in opposite string directions, an unavailable string on a short instrument, and preservation of existing fret/selection content.
- **Enter open fret:** `enter-fret(0)` is a separate score operation on the current valid TAB string, not an alias for moving the cursor. Verify that only this operation creates an Undo entry. Invalid tuning/fret cannot be treated as a successful edit simply because the key was consumed.

### Distinguish a written duration from the pending tool

The installed profile can return a toggle-selected-dot request for a plain period or keypad decimal, or toggle-pending-dots for the modified shortcut. The written-entry toggle uses the actual entry length, not the toolbar duration. In active by-note-name entry, unmodified keypad decimal uses the scoped native duration edit, which can trim or remove an overlapping following entry in that voice. The main-keyboard period retains the constrained in-place edit. A declined operation does not replay the key as a different edit.

The optional synchronous pointer callback receives facts about a verified notehead hit, not a mutable score element:

```js
function profileNoteInputPointer(input) {
    return input.inputMethod === "by-note-name" && input.staffGroup === "standard"
        && input.target === "notehead" && (input.preparedIsShorter || input.preparedIsLonger)
        ? "retime-to-prepared-duration" : "";
}
```

This opt-in applies the host’s native duration change to the whole chord in one Undo step. Shortening fills the released time with rests; lengthening can trim or remove following entries on the same voice. A click at another pitch, with the same duration, or from another input mode is not this command. A profile that also intercepts vertical drags may request `vertical-note-drag-or-remove-chord-note` instead for a same-duration notehead hit. The host then distinguishes a genuine drag from a stationary release at the same captured notehead; only the latter may remove a member of its chord, in one Undo step, leaving a lone note untouched.

For an existing pitch column, a profile can instead return a bounded capture policy and independently request a transient preview style:

```js
function profileNoteInputPointer(input) {
    if (input.inputMethod === "repitch" && input.staffGroup === "standard") {
        return {operation:"replace-chord-pitch-at-column", maxStaffSpaces:2.25};
    }
    return "";
}
function profileNoteInputPreview(input) {
    return input.inputMethod === "repitch" && input.staffGroup === "standard"
        ? {style:"head-only", horizontal:"target-column", vertical:"pointer-staff", maxStaffSpaces:2.25, durationIndicator:"hidden"} : "";
}
```

The host accepts only a finite horizontal tolerance of 0.25–4 staff spaces and captures the printed chord column during the press, including a double-press. A rest or distant empty position cannot fall through to another chord. The original, revision-checked chord is the target at release; the release Y supplies the pitch but no rhythmic duration change is requested. The preview callback returns a bounded presentation description (head-only styling with ledger lines, target-column horizontal preview using the same read-only hit resolver and tolerance as the edit (hidden when no chord can be captured), optional nearest visible staff instead of cursor-staff preference, optional duration highlight suppression), never arbitrary drawing code or score data. The generic edit view renders the filled head and pitch-defining ledger lines for that presentation without changing the shadow-note state or score. Other note-input methods and print/export keep native presentation. A profile may also respond to a native note-input toolbar command or a live score shortcut with a validated duration and method-switch request. The bridge performs the exact native mode switch and prepares the next duration without dispatching a second command or retiming the selected entry. The installed plugin owns its opt-in, tolerance, and the decision to request that presentation.

Ordinary pointer tools can opt into mutually exclusive note entry through the installed manifest:

```json
{"contributes":{"pointerOnNoteInput":[{"behavior":"exclusive"}]}}
```

With `exclusive`, arming an authorized ordinary pointer tool exits active note entry without clearing the score selection. Entering native note input releases the pointer lease. The older `release` setting opts into the latter transition only. Rhythmic tools are unaffected by this pointer policy.

### Evidence and release boundaries

These excerpts are source-checked against the release snapshot; they do not prove keyboard behavior on every layout or MIDI device. Full Simple Entry, Laptop, TAB and Speedy equivalence is not asserted. Courtesy accidentals and chromatic spelling are separate behaviors.

Keep `MUE_INSTALL_TRUSTED_FORMAT_READER_PILOT=OFF` for distribution until the separate rights, scope and release gates are satisfied. Neither the manifest declaration nor a successful internal import is authorization to ship the reader.

