# API reference: MuseApi.NotationGestures

[Developer guide contents](README.md)

```js
const tools = require("MuseApi.NotationGestures");
```

**Availability:** authorized installed API2 bundle; not a generic permission for arbitrary plugins. Calls below are synchronous requests. A true result from an opener is acceptance of the request, not the user's later decision. A false result can also be the normal no-action outcome; do not throw or retry blindly. Seed scripts and editor filenames refer to declared, bundle-local files. See [complete runnable examples](callable-examples.md) and [all bindings by owner](method-reference.md).

| Signature | Inputs | Result / what to check |
| --- | --- | --- |
| `toggle(script)` / `toggle(script, toolOption)` | Relative script path; optional plugin-defined string. | Boolean handling; repeat from the same authorized action to exercise toggling, not repeated scores edits. |
| `arm(script, toolOption)` | Tool script and its option string. | Boolean request; verify the next eligible score gesture reaches the armed tool. |
| `disarm(script)` / `releaseOwnTool()` | Script identity for the first form; none for the second. | Boolean handling. Never release a tool owned by a different extension. If no tool is owned, keep the native interaction unchanged. |
| `toggleRhythmicTool(script, source, toolOption)` | Script, allowed rhythmic input source, policy option. | Boolean handling. Do not invent a source string; follow the installed keyboard or MIDI entry point. |
| `toggleRhythmicToolWithCursor(script, source, toolOption, cursorPresentation)` | As above, plus a supported cursor presentation string. | Boolean handling; test both cursor and actual score result. An overlay does not prove a valid insertion target. |
| `showInlineTool(file, title, script, option, stockPaletteIcons=false)` | QML file, title, gesture script, option, Boolean palette-access request. | Boolean request. The Smart Shape example falls back to `openEditor` and arms only if the fallback opens. |
| `openEditor(file, title)` | QML file and human-readable title. | Boolean request; use for a bundle-local form, not a way to acquire an arbitrary score selection. |
| `openSelectedStaffEditor(file, title)` | QML file/title; current eligible staff selection. | Boolean request; the authorized form receives the scoped score editor. Try single note versus unsupported selection. |
| `openSelectedAnnotationEditor(file, title)` / `openSelectedMarkEditor(file, title)` | QML file/title; appropriate annotation or mark anchor. | Boolean request. No active text edit; verify target and range before Apply. |
| `openSelectedMeasureEditor(file, title)` / `openSelectedWholeMeasureEditor(file, title)` | QML file/title, with selected measure or whole-measure scope as appropriate. | Boolean request. Do not substitute a partial selection for a required bar range. |
| `openSelectedRepeatEndingEditor(file, title)` | QML file/title, with an existing eligible repeat ending. | Boolean request; check edit and no-op separately, and test playback order independently of the glyph. |
| `setSelectedMeasureSpanRepeatBoundaries(script, startBefore, endAfter, startAfter)` | Calling script and three Booleans for boundary placement. | Boolean request/result. Verify only the intended boundaries and a single Undo. |
| `insertSelectedPairedRepeatEndings(script)` | Calling script, with a compatible selection. | Boolean request/result. Reject incompatible span or repeat structure instead of improvising partial edits. |
| `scopedToolPreferences(script)` | Valid tool script. | Object of settings available for that tool, or empty if absent or unavailable. Not an arbitrary profile editing API. |
| `hasCompatibleMidiInput()` | None. | Boolean capability; it is not proof of held notes, remote-mapping compatibility or physical device verification. |
| `openConfiguredPreferences()` | None. | Boolean request to open the registered preferences surface; does not write settings. |

**Example and outcome.** In an approved action, `tools.openSelectedMeasureEditor("Picker.qml", "Change clef")` opens the clef editor only when authorized and the selection is eligible. Opening the form leaves the staff untouched. Applying a valid clef invokes a scoped edit; Cancel or stale selection leaves the score unchanged. Follow the [installed caller](../../runtime/modules/clef-picker/choose.js) for the actual locals and the [first workshop](workshops.md) for reproduction.

## Declarative pointer artwork

A pointer tool can return an `additionCursor(settings)` hint with `types`, `onlyUnmarked` and an `artwork` object. The extension owns the appearance, not the bridge. The host checks eligibility, validates artwork, rasterizes it at the monitor's device pixel ratio, and caches the result. It does not consume hover events or replace native drag/edit cursors. Missing or invalid artwork suppresses the custom hint.

```js
return { types: ["articulation"], onlyUnmarked: true,
    artwork: {
        size: 32, hotX: 16, hotY: 16,
        segments: [[16, 9, 16, 23], [9, 16, 23, 16]],
        strokes: [{color: "#333333", width: 4}, {color: "#ffffff", width: 2}]
    }
};
```

The square canvas size is an integer from 16 to 64 logical pixels; the integer hotspot must be inside it. Each of up to 32 independent segments is `[x1, y1, x2, y2]` in canvas coordinates. Up to eight ordered strokes use a six-digit RGB color and a positive width of at most 16 logical pixels. Stroke caps and joins are rounded. The contract does not grant file access or score writes.

### Scoped profile key and duration choices

A profile can export `profilePlaybackKeys` (up to 16 portable, unmodified key names) and `profilePlaybackBinding(input)` (return `"play"`, `"play-selection"`, `"pause-and-select"`, `""` for no replay, or `null` to decline). Input includes `key`, `physical`, `phase`, `modifiers`, and `noteEntry`. The host verifies the exact live shortcut and multistroke prefixes, focus and lease before accepting or replaying a native command. Escape and loss of the lease remain native cancellation paths. The actual shortcut and choice of fallback belong to the extension.

A `toggle-selected-dot` request may omit its value for bounded retiming, or supply `"native-gap"` for the native overwrite operation in eligible note-name input. The extension selects which key issues the request; the host checks scope, entry, duration and Undo. A profile declares `profileSelectionEntrySequences` (up to 16 portable single-stroke sequences) and a `start-simple-entry` request supplies a validated duration identifier; the host requires the exact matching live native set-duration command, not a duplicated key-to-duration table. Selection activation likewise uses `profileSelectionActivationKeys` (up to 16 portable unmodified keys), with the host checking the focused single selection and the live native binding.

An armed rhythmic extension can export `fixedMidiCancelKeys` (up to 16 portable, unmodified key names). The host stops the fixed-duration latch on any declared cancellation key and always on Escape. Physical MIDI data, token, device identity, cursor and revision validation remain native; the extension decides the mode from the captured facts.
### Extension-owned note input mark target

An authorized installed extension can contribute `noteInputMarkTarget` with `behavior` set to `"previous"` or `"next"` and a scoped Boolean `setting`. The bridge installs a revocable runtime default only while the contribution is enabled. Explicit stored native choices and a changed native preference draft take precedence. Conflicting active owners fall back to the native value. The Reprise plugin exposes a checkbox to enable its previous-note default or follow the native setting, without writing or resetting the native preference.

## Which binding do I look up?

| Working context | Where to look |
| --- | --- |
| Action script imported through API2 | This page and [real action examples](callable-examples.md). |
| Pointer/keyboard callbacks | [Event contracts and scoped lifecycle](workshops.md). |
| Form needs score, palette or settings | [Per-method reference](method-reference.md), then the linked source owner. Do not import these as modules. |
| Looking for a declaration by name | [Compact signature index](api-index.md). |
| File association or decoder | [Reader pipeline](concepts.md) and [packaging workshop](workshops.md); not a public script-launch API. |
