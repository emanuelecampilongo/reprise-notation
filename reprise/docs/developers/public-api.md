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

## Which binding do I look up?

| Working context | Where to look |
| --- | --- |
| Action script imported through API2 | This page and [real action examples](callable-examples.md). |
| Pointer/keyboard callbacks | [Event contracts and scoped lifecycle](workshops.md). |
| Form needs score, palette or settings | [Per-method reference](method-reference.md), then the linked source owner. Do not import these as modules. |
| Looking for a declaration by name | [Compact signature index](api-index.md). |
| File association or decoder | [Reader pipeline](concepts.md) and [packaging workshop](workshops.md); not a public script-launch API. |
