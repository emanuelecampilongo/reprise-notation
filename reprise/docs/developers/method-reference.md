# Method-by-method reference with implementation call sites

[Developer guide contents](README.md)

Source: [Reprise source](../../../reprise). The declarations below are exact C++ binding signatures; JavaScript sees corresponding Qt-converted values (arrays/lists, objects/maps, numbers, strings, booleans or injected objects). Examples are **source excerpts**, not stand-alone snippets; execute through the chapter's installed workflow. If no production use is shown, treat it as reference-only for this candidate. See the owning definition for semantic result codes and mutation checks.

## [passagecopyeditor.h](../../bridge/passagecopyeditor.h)

The injected passage-copy editor; its captured source and destination must still match. Cancel closes without copying.

### `markingsOnly`

```cpp
Q_INVOKABLE bool markingsOnly() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: PassageCopy.qml line 13](../../runtime/modules/product-info/PassageCopy.qml)

```js
property string languageTag: Qt.locale().name
readonly property bool filtered: scoreEdits.markingsOnly()
readonly property string bundleDialogTitle: filtered ? textFor("Copy selected markings", "Copia indicazioni selezionate")
```

### `copyLimits`

```cpp
Q_INVOKABLE QVariantMap copyLimits() const
```

Read the offered maximums before choosing the count; musical copy and filtered markings are distinct operations.

[Installed use: PassageCopy.qml line 16](../../runtime/modules/product-info/PassageCopy.qml)

```js
: textFor("Paste multiple copies", "Incolla copie multiple")
readonly property var limits: filtered ? ({}) : scoreEdits.copyLimits()
property bool down: false
```

### `copyFiltered`

```cpp
Q_INVOKABLE QString copyFiltered(bool articulations, bool dynamics)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: PassageCopy.qml line 103](../../runtime/modules/product-info/PassageCopy.qml)

```js
onClicked: {
root.status = root.filtered ? root.scoreEdits.copyFiltered(articulations.checked, dynamics.checked)
: root.scoreEdits.copyMultiple(root.down, root.effectiveCopies);
```

### `copyMultiple`

```cpp
Q_INVOKABLE QString copyMultiple(bool down, int count)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: PassageCopy.qml line 104](../../runtime/modules/product-info/PassageCopy.qml)

```js
root.status = root.filtered ? root.scoreEdits.copyFiltered(articulations.checked, dynamics.checked)
: root.scoreEdits.copyMultiple(root.down, root.effectiveCopies);
if (root.status === "applied") root.finished(true);
```

## [reprisebridgemodule.cpp](../../bridge/reprisebridgemodule.cpp)

The imported module (`require("MuseApi.NotationGestures")`); call from a declared, enabled, authorized bundle action.

### `toggle`

```cpp
Q_INVOKABLE bool toggle(const QString& script)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: arm.js line 4](../../runtime/modules/clef-picker/arm.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools) tools.toggle("measure-gesture.js");
}
```

### `toggle`

```cpp
Q_INVOKABLE bool toggle(const QString& script, const QString& toolOption)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: arm.js line 4](../../runtime/modules/clef-picker/arm.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools) tools.toggle("measure-gesture.js");
}
```

### `toggleRhythmicTool`

```cpp
Q_INVOKABLE bool toggleRhythmicTool(const QString& script, const QString& source, const QString& toolOption)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: computer-keyboard-toggle.js line 7](../../runtime/modules/speed-entry/computer-keyboard-toggle.js)

```js
}
return tools.toggleRhythmicTool("computer-keyboard.js", source, option);
}
```

### `toggleRhythmicToolWithCursor`

```cpp
Q_INVOKABLE bool toggleRhythmicToolWithCursor(const QString& script, const QString& source, const QString& toolOption, const QString& cursorPresentation)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: computer-keyboard-toggle.js line 5](../../runtime/modules/speed-entry/computer-keyboard-toggle.js)

```js
if (typeof tools.toggleRhythmicToolWithCursor === "function") {
return tools.toggleRhythmicToolWithCursor("computer-keyboard.js", source, option, "plugin-overlay");
}
```

### `arm`

```cpp
Q_INVOKABLE bool arm(const QString& script, const QString& toolOption)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: toolbar.js line 7](../../runtime/modules/smart-slur/toolbar.js)

```js
if (tools.openEditor("Catalog.qml", "Smart Shape")) {
tools.arm("gesture.js", "catalog");
}
```

### `releaseOwnTool`

```cpp
Q_INVOKABLE bool releaseOwnTool()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: normal-mode.js line 7](../../runtime/modules/product-info/normal-mode.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools && typeof tools.releaseOwnTool === "function") tools.releaseOwnTool();
// Native Escape leaves note entry or direct text/grip editing before
```

### `disarm`

```cpp
Q_INVOKABLE bool disarm(const QString& script)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: exit.js line 4](../../runtime/modules/smart-slur/exit.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools) tools.disarm("gesture.js");
}
```

### `openSelectedStaffEditor`

```cpp
Q_INVOKABLE bool openSelectedStaffEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: actions.js line 22](../../runtime/modules/metatools/actions.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools && !tools.openSelectedStaffEditor("Audition.qml", "Audition onset"))
api.interactive.info("Audition onset", "Select one note or rest before opening the audition.");
```

### `showInlineTool`

```cpp
Q_INVOKABLE bool showInlineTool(const QString& file, const QString& title, const QString& script, const QString& option, bool stockPaletteIcons = false)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: toolbar.js line 5](../../runtime/modules/smart-slur/toolbar.js)

```js
if (!tools) return;
if (typeof tools.showInlineTool === "function" && tools.showInlineTool("InlineCatalog.qml", "Smart Shape", "gesture.js", "catalog", true)) return;
if (tools.openEditor("Catalog.qml", "Smart Shape")) {
```

### `openSelectedAnnotationEditor`

```cpp
Q_INVOKABLE bool openSelectedAnnotationEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: actions.js line 46](../../runtime/modules/metatools/actions.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools && !tools.openSelectedAnnotationEditor("ExpressionsPicker.qml", "Expressions"))
api.interactive.info("Expressions", "Select notes, rests or measures to add an expression, or select a tempo to edit it.");
```

### `openSelectedMarkEditor`

```cpp
Q_INVOKABLE bool openSelectedMarkEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: actions.js line 8](../../runtime/modules/metatools/actions.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools) tools.openSelectedMarkEditor("ArticulationsPicker.qml", "Articulations");
}
```

### `openSelectedMeasureEditor`

```cpp
Q_INVOKABLE bool openSelectedMeasureEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: choose.js line 4](../../runtime/modules/clef-picker/choose.js)

```js
const tools = require("MuseApi.NotationGestures");
if (!tools || !tools.openSelectedMeasureEditor("Picker.qml", "Change clef")) {
api.interactive.info("Change clef", "Select one note or rest, or at least two complete measures on one staff, then reopen the clef picker.");
```

### `setSelectedMeasureSpanRepeatBoundaries`

```cpp
Q_INVOKABLE bool setSelectedMeasureSpanRepeatBoundaries(const QString& script, bool startBefore, bool endAfter, bool startAfter)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: quick-actions.js line 10](../../runtime/modules/volta-picker/quick-actions.js)

```js
const tools = require("MuseApi.NotationGestures");
if (!tools || !tools.setSelectedMeasureSpanRepeatBoundaries(tool, startBefore, endAfter, startAfter)) refused();
}
```

### `insertSelectedPairedRepeatEndings`

```cpp
Q_INVOKABLE bool insertSelectedPairedRepeatEndings(const QString& script)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: quick-actions.js line 15](../../runtime/modules/volta-picker/quick-actions.js)

```js
const tools = require("MuseApi.NotationGestures");
if (!tools || !tools.insertSelectedPairedRepeatEndings(tool)) refused();
}
```

### `openSelectedWholeMeasureEditor`

```cpp
Q_INVOKABLE bool openSelectedWholeMeasureEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: choose.js line 6](../../runtime/modules/volta-picker/choose.js)

```js
if (tools.openSelectedRepeatEndingEditor("Picker.qml", "Repeats")) return;
if (tools.openSelectedWholeMeasureEditor("Picker.qml", "Repeats")) return;
api.interactive.info("Repeats", "Select one note or rest, a range of complete measures, or an existing repeat ending line.");
```

### `openSelectedRepeatEndingEditor`

```cpp
Q_INVOKABLE bool openSelectedRepeatEndingEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: choose.js line 5](../../runtime/modules/volta-picker/choose.js)

```js
if (!tools) return;
if (tools.openSelectedRepeatEndingEditor("Picker.qml", "Repeats")) return;
if (tools.openSelectedWholeMeasureEditor("Picker.qml", "Repeats")) return;
```

### `scopedToolPreferences`

```cpp
Q_INVOKABLE QVariantMap scopedToolPreferences(const QString& script)
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: computer-keyboard-toggle.js line 19](../../runtime/modules/speed-entry/computer-keyboard-toggle.js)

```js
&& typeof tools.scopedToolPreferences === "function"
&& tools.scopedToolPreferences("computer-keyboard.js")?.useHeldMidiPitches !== false) {
heldMidi();
```

### `hasCompatibleMidiInput`

```cpp
Q_INVOKABLE bool hasCompatibleMidiInput()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: computer-keyboard-toggle.js line 17](../../runtime/modules/speed-entry/computer-keyboard-toggle.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools && typeof tools.hasCompatibleMidiInput === "function" && tools.hasCompatibleMidiInput()
&& typeof tools.scopedToolPreferences === "function"
```

### `openConfiguredPreferences`

```cpp
Q_INVOKABLE bool openConfiguredPreferences()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: actions.js line 16](../../runtime/modules/metatools/actions.js)

```js
const tools = require("MuseApi.NotationGestures");
if (tools && !(typeof tools.openConfiguredPreferences === "function" && tools.openConfiguredPreferences()))
tools.openEditor("PreferencesSection.qml", "Configure Metatools");
```

### `openEditor`

```cpp
Q_INVOKABLE bool openEditor(const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: actions.js line 17](../../runtime/modules/metatools/actions.js)

```js
if (tools && !(typeof tools.openConfiguredPreferences === "function" && tools.openConfiguredPreferences()))
tools.openEditor("PreferencesSection.qml", "Configure Metatools");
}
```

## [scopedbundlesettings.h](../../bridge/scopedbundlesettings.h)

A bundled QML storage port. CAS fails without overriding the last saved value; read the revision from this port and do not share revisions across stores.

### `read`

```cpp
Q_INVOKABLE QVariantMap read() const
```

Returns {revision: string, value: object}, or an empty map when unavailable.

[Installed use: Picker.qml line 180](../../runtime/modules/clef-picker/Picker.qml)

```js
function readPalette() {
paletteSnapshot = typeof storage?.read === "function" ? storage.read() : ({})
}
```

### `compareAndSet`

```cpp
Q_INVOKABLE bool compareAndSet(const QString& revision, const QVariantMap& value)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 184](../../runtime/modules/clef-picker/Picker.qml)

```js
const saved = typeof paletteSnapshot.revision === "string"
&& storage.compareAndSet(paletteSnapshot.revision, Object.assign({}, paletteSnapshot.value, changes))
readPalette()
```

### `compareAndSetRevision`

```cpp
Q_INVOKABLE QString compareAndSetRevision(const QString& revision, const QVariantMap& value)
```

Returns a nonempty new opaque revision only on successful write, or an empty string on stale, revoked, locked or invalid storage.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

## [scopededitoroffer.h](../../bridge/scopededitoroffer.h)

The authorized QML wrapper or loader. One-shot offer tickets are consumed even on rejection; obtain a fresh offer rather than reusing a ticket.

### `approve`

```cpp
Q_INVOKABLE bool approve(const QString& choice)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: InsertRhythm.qml line 76](../../runtime/modules/speed-entry/InsertRhythm.qml)

```js
text: root.italian ? "Sposta nella battuta successiva" : "Move into the next measure"
onClicked: { if (root.scoreEdits.approve("next")) root.finished(true) }
}
```

### `take`

```cpp
Q_INVOKABLE QVariantMap take(const QString& ticket)
```

Returns source URL and title plus optional scoreEdits, storage or ports, shortcutNavigationAvailable and shortcutLookupAvailable; empty map means invalid or spent offer.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `createRepriseDesktopShortcut`

```cpp
Q_INVOKABLE QString createRepriseDesktopShortcut() const
```

Windows only, opt-in and live binding required. Returns user-facing localized status (not a stable machine code) and must not overwrite an unrelated file.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `portableShortcut`

```cpp
Q_INVOKABLE QString portableShortcut(int key, int modifiers) const
```

Returns a normalized shortcut or empty string; keypad and modifier layout are not interchangeable.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `effectiveShortcutConflicts`

```cpp
Q_INVOKABLE QVariantMap effectiveShortcutConflicts(const QString& sequence) const
```

Read the current effective native profile. A collision hint does not modify native assignments.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

## [scriptedpointertool.h](../../bridge/scriptedpointertool.h)

The injected gesture host; view coordinates are floating-point pixels local to the score view. Use only inside the live gesture and do not retain its targets.

### `storeChordAnchor`

```cpp
Q_INVOKABLE bool storeChordAnchor(qreal x, qreal y)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: gesture.js line 34](../../runtime/modules/mark-copy/gesture.js)

```js
if (!host.hasChordAnchor()) {
host.storeChordAnchor(startX, startY);
return;
```

### `hasChordAnchor`

```cpp
Q_INVOKABLE bool hasChordAnchor() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: gesture.js line 33](../../runtime/modules/mark-copy/gesture.js)

```js
return;
if (!host.hasChordAnchor()) {
host.storeChordAnchor(startX, startY);
```

### `clearChordAnchor`

```cpp
Q_INVOKABLE void clearChordAnchor()
```

No return value; do not use as an edit receipt.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `copyMarkingsTo`

```cpp
Q_INVOKABLE int copyMarkingsTo(qreal x, qreal y, bool articulations, bool dynamics)
```

Integer result: an amount/availability or status specific to this operation, not a retained score handle.

[Installed use: gesture.js line 37](../../runtime/modules/mark-copy/gesture.js)

```js
}
host.copyMarkingsTo(startX, startY, filter !== "dynamics", filter !== "articulations");
}
```

### `previewNativeAlignedCopyAt` and `commitNativeAlignedCopyAt`

```cpp
Q_INVOKABLE bool previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial)
Q_INVOKABLE bool previewNativeAlignedCopyAt(qreal x, qreal y, bool allowPartial, bool allowOverlap)
Q_INVOKABLE bool commitNativeAlignedCopyAt(qreal x, qreal y)
```

At press, prepare a native range copy to the measure and staff at view coordinates `x, y`, preserving the source range's starting beat offset. Preparation does not edit the score. Pass `false` for `allowPartial` to require whole-measure boundaries in both source and destination. Native selection eligibility applies; the bridge also bounds traversal to 128 measures, the source to 16 staves, and the serialized payload to 16 MiB.

The four-argument overload lets the caller opt in to an overlapping destination with `allowOverlap`. The source is serialized before any destination change, so the native paste uses the original material even where the target intersects it. Exact self-copy is rejected. The three-argument overload still rejects overlapping destinations. Native paste preserves existing destination voices where the corresponding source measure contains no entries in those voices.

At release, commit only the matching prepared copy. The host checks score revision, source and destination again; native drop owns the undo transaction. The plugin chooses the modifiers and declines drags. Use the existing method pairs for filtered and parameterized copies.

```js
// Press callback: return the result to arm the gesture.
host.previewNativeAlignedCopyAt(x, y, allowPartial);
// Matching release callback, if no drag occurred:
host.commitNativeAlignedCopyAt(x, y);
```

### `previewRangeCopyAt`

```cpp
Q_INVOKABLE bool previewRangeCopyAt(qreal x, qreal y)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: range-at-point.js line 7](../../runtime/modules/mark-copy/range-at-point.js)

```js
dragged = false;
if (doublePress || !host.previewRangeCopyAt(x, y)) return false;
origin = {x, y};
```

### `previewFilteredRangeCopyAt`

```cpp
Q_INVOKABLE bool previewFilteredRangeCopyAt(qreal x, qreal y)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: finale-pointer.js line 15](../../runtime/modules/product-info/finale-pointer.js)

```js
previewCopy(x, y, action) {
const accepted = action === "filtered" ? host.previewFilteredRangeCopyAt(x, y) : host.previewRangeCopyAt(x, y);
return accepted ? {x, y} : null;
```

### `commitRangeCopyAt`

```cpp
Q_INVOKABLE bool commitRangeCopyAt(qreal x, qreal y)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: range-at-point.js line 16](../../runtime/modules/mark-copy/range-at-point.js)

```js
move(host, x, y);
if (origin && !dragged) host.commitRangeCopyAt(x, y);
origin = null;
```

### `requestPassageCopyEditor`

```cpp
Q_INVOKABLE bool requestPassageCopyEditor(qreal x, qreal y, const QString& file, const QString& title, bool markings)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: finale-pointer.js line 25](../../runtime/modules/product-info/finale-pointer.js)

```js
copyDialog(action) {
host.requestPassageCopyEditor(release.x, release.y, "PassageCopy.qml", "Passage copy", action === "filtered");
},
```

### `platformDragDistance`

```cpp
Q_INVOKABLE int platformDragDistance() const
```

Native drag threshold in pixels; use it for the motion threshold, not as a score hit radius.

[Installed use: gesture.js line 17](../../runtime/modules/mark-copy/gesture.js)

```js
startY = y;
minimumDrag = host.platformDragDistance();
intent = filter;
```

### GestureHost selection, marquees, and follow-up actions

These methods operate only on the current gesture or authorized tool callback. A point is in view pixels unless specified. The host resolves locations and validates the current score, interaction state, hit type and, where required, score revision. Do not retain a host or its captured target across unrelated gestures. Type-filtered marking selection and its native mark edits are permitted in the active editable master score even when it contains linked parts, and in an active editable excerpt. The selected elements must belong to that view; native editing maintains links and Undo. Unrelated bounded structural operations keep their own restrictions.

| Binding | Contract |
| --- | --- |
| `bundlePreferenceEnabled(setting)` | Checks a Boolean in the gesture's bundle preference scope. It does not open a configuration editor or change that setting. Do not use this as a general settings-file API. |
| `previewMeasureAlignedRangeCopyAt(x, y)` | At press, prepares an eligible partial range copy targeting the clicked measure and staff while preserving the original beat offsets. Complete on the corresponding release using `commitRangeCopyAt`; no score edit occurs during preview. |
| `selectionHitType(x, y)` | On press or release, returns a native type name such as `Note`, `Articulation` or `Measure`, or an empty string when unavailable. The measure category includes eligible empty measure surfaces and full-measure rests. |
| `selectHitElement(x, y, expectedType)` | On release, revalidates the type and selects an individual existing element. Use the measure methods for surfaces; this does not select or edit a measure. |
| `selectMeasureAt(x, y, allStaves)` | On release, selects the measure at a valid measure surface on the clicked staff, or across the score's displayed staves if explicitly requested. Unlike `selectMeasureSurfaceAt`, it does not round a remembered partial range. |
| `startNoteInputAtNotehead(x, y)` | On release, selects an eligible existing notehead and enters by-note-name input without inserting anything. It declines shared-part notes and already-active note input. |
| `hasLiveRangeSelection()` | Checks whether the currently editable score has a live range selection. This is separate from checking a saved range. |
| `rememberScoreRangeAt(x, y)` | Saves a musical range for a position inside it. The snapshot records the score, original segment addresses, staff bounds and edit revision. It does not select or edit anything. |
| `hasRememberedScoreRange()` | Checks that the snapshot still applies to the present score and selection context. A projected selection changed by another action, or a stale edit revision, can invalidate it. |
| `restoreRememberedScoreRange()` | On release, uses up the valid snapshot to restore a range. This is a selection change, not Undo. |
| `beginElementRectangle(x, y, types)` | Arms a blank-area drag for the named types when the position resolves to a staff. It deliberately leaves existing score items and handles to ordinary editing. |
| `previewElementRectangle(x, y)` | During motion, draws the normalized rectangle without editing notation. Use it after an accepted rectangle or marquee press. |
| `selectElementRectangle(x, y)` | Completes the accepted element rectangle on release; this path selects only the requested types. |
| `beginMarkMarquee(x, y, types, additiveClick)` | Arms a type-filtered marquee in the score canvas; leaves an ordinary drag of an already selected movable mark to native editing. |
| `selectMarkMarquee(x, y, allowEntries, preferEntries, firstEntryPerStaff)` | On release, returns `marks` or `entries` according to what it selected, or an empty string on no match or rejection. Marks must be enclosed; an eligible entry's center can be included when entry targeting is allowed. Staff-scoped commands can request only the first entry per staff. |
| `selectMarkMarqueeClick(x, y, additive)` | Single-click companion to a marquee. Additive mode only adds a matching sign; a nonmatching click preserves the selection. Plain clicks may select an individual entry or filter the clicked staff-measure. |
| `selectUnmarkedRhythmAt(x, y, radiusInViewPixels)` | On release, selects an eligible entry near the point only if it does not already carry a matching marking. A direct hit on an existing matching mark is not treated as an insertion. |
| `applyMarqueeMark(kind, code, oncePerStaff)` | Commits a validated marking against a just-authorized selection of entries, consuming that permission for this release. Choose staff-level behavior for staff directions, not per-note annotations. A successful bulk edit selects the newly added signs. |
| `selectFilteredMeasureAt(x, y, types)` | Selects matching marks within the eligible measure on the clicked staff. It first remembers the underlying region so a valid follow-up can act on its musical range. |
| `projectRememberedScoreRange(types)` | Replaces the visible range selection with its matching marks while keeping a validated underlying range. For a span, both ends must be within that musical range and its staff bounds. |
| `deleteFilteredSelection(types)` | Void, usable only within the authorized Delete callback. Filters before deleting and leaves unrelated notes and rests alone. An empty or invalid selection makes no score edit. |
| `beginVerticalNoteDrag(x,y)` | Capture an exact pitched notehead on press. No score edit. |
| `previewVerticalNoteDrag(x,y)` | Update a bounded, snapped vertical preview of the captured note without editing the score. |
| `commitVerticalNoteDrag(x,y,applyPreparedDuration)` | On release, revalidate the captured note and use the native vertical drag. Optional prepared-duration edit uses the existing duration operation; merge the two undo changes where both are applied. |
| `commitCapturedChordNoteRemoval(x,y)` | On a stationary release over the same captured notehead, validate the score revision, chord membership and live by-note-name entry context (same prepared duration and active voice). Remove exactly that note via native deletion in one Undo transaction if another member remains; do not remove a lone note. |
| `beginChordPitchReplacement(x,y,maxStaffSpaces=1.5)` | Capture the closest visible pitched entry by printed notehead column in the current voice, within a validated horizontal tolerance (0.25–4 staff spaces). Rests block neighbouring entries. No score edit. |
| `commitChordPitchReplacement(x,y,auditionChangedPitch=false)` | On matched release in native Re-pitch mode, reposition the input cursor to the captured entry and invoke native pitch replacement, preserving rhythmic duration. An opt-in flag requests native edit audition only when the committed sounding pitches differ, using the original track and tick. |
| `cancelVerticalNoteDrag()` | Discard an uncommitted captured drag or pitch replacement; clear the preview. |
| `commitSpanToNextEntry(kind, includeRests)` | On release with a capture made by `captureStart`, resolves the next eligible entry and attempts the span. False means it did not commit, for example when there is no suitable next entry. |

[Installed marquee handling](../../runtime/modules/metatools/gesture.js), [selection and copy policy](../../runtime/modules/product-info/finale-pointer-policy.js), and [adjacent span handling](../../runtime/modules/smart-slur/gesture.js) show the complete routing. The following excerpt shows the intended press → move → release order for selection only:

```js
const types = ["Articulation"];
// On press:
if (!host.beginMarkMarquee(x, y, types, shiftHeld)) return false;
// During motion, once the platform drag threshold has been crossed:
host.previewElementRectangle(x, y);
// On release:
if (dragged) return host.selectMarkMarquee(x, y, false, false, false) === "marks";
return host.selectMarkMarqueeClick(x, y, shiftHeld);
```

For a direct held-key insertion, allow and prefer entries on release and check for `entries` before calling `applyMarqueeMark`. For note entry from ordinary Selection, check for `Note` under the matched release and call `startNoteInputAtNotehead`. For an adjacent slur, capture the first note on press and call `commitSpanToNextEntry("slur", false)` on the matched release. Selection-only calls do not write notation; verify any actual edit in the score and with one Undo.
### `captureStart`

```cpp
Q_INVOKABLE bool captureStart(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: gesture.js line 12](../../runtime/modules/mark-copy/gesture.js)

```js
if (doublePress || (filter !== "articulations" && filter !== "dynamics" && filter !== "both")
|| !host.captureStart(x, y, 9, false)) {
return false;
```

### `captureStaffMeasureRhythm`

```cpp
Q_INVOKABLE bool captureStaffMeasureRhythm(qreal x, qreal y)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: MeasureMetaPolicy.js line 124](../../runtime/modules/shared-ui/MeasureMetaPolicy.js)

```js
}
if (!host.captureStaffMeasureRhythm(x, y)) return false;
candidate = {x, y, id, doublePress};
```

### `captureInputPosition`

```cpp
Q_INVOKABLE bool captureInputPosition(qreal x, qreal y)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: computer-keyboard.js line 180](../../runtime/modules/speed-entry/computer-keyboard.js)

```js
if (doublePress) return false;
const capture = typeof host.captureInputPosition === "function" ? host.captureInputPosition(x, y)
: typeof host.captureStaffMeasureRhythm === "function" && host.captureStaffMeasureRhythm(x, y);
```

### `selectCapturedRhythm`

```cpp
Q_INVOKABLE bool selectCapturedRhythm()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: MeasureMetaPolicy.js line 147](../../runtime/modules/shared-ui/MeasureMetaPolicy.js)

```js
if (!click.doublePress) return undefined;
const selected = range ? host.selectRememberedMeasureInterval() : host.selectCapturedRhythm();
return selected ? "edit-selection" : undefined;
```

### `capturedMeasureEdits`

```cpp
Q_INVOKABLE QObject* capturedMeasureEdits(bool useRememberedInterval)
```

Scoped object, or null when the required target cannot be captured.

[Installed use: MeasureMetaPolicy.js line 142](../../runtime/modules/shared-ui/MeasureMetaPolicy.js)

```js
|| typeof host.capturedMeasureEdits !== "function") return undefined;
const edit = host.capturedMeasureEdits(range);
if (apply(context, edit, click.id) && !click.doublePress) lastClefClick = click;
```

### `hasSelectedRepeatEnding`

```cpp
Q_INVOKABLE bool hasSelectedRepeatEnding() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: gesture.js line 39](../../runtime/modules/volta-picker/gesture.js)

```js
const rhythm = host.captureStaffMeasureRhythm(x, y);
const ending = !rhythm && host.hasSelectedRepeatEnding();
press = rhythm || ending ? {x, y, ending} : null;
```

### `rememberSelectedMeasureInterval`

```cpp
Q_INVOKABLE bool rememberSelectedMeasureInterval()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

Coordinate-independent snapshot. Prefer the position-aware method below for mouse gestures.

### `rememberSelectedMeasureIntervalAt`

```cpp
Q_INVOKABLE bool rememberSelectedMeasureIntervalAt(qreal x, qreal y)
```

Saves an eligible interval only if the given position is on a measure and staff inside the selection. It does not change the live selection. An outside gesture can instead target the clicked measure. An invalidated adjacent press still claims the remembered-range path so the release can reject the stale attempt rather than apply a local edit.

[Installed use: MeasureMetaPolicy.js](../../runtime/modules/shared-ui/MeasureMetaPolicy.js)

```js
&& host.storedSettings().useSelectedMeasures !== false
&& host.rememberSelectedMeasureIntervalAt(x, y);
if (!(id && context === "clef")) return false;
```

### `hitMarkExactly`

```cpp
Q_INVOKABLE bool hitMarkExactly(qreal x, qreal y, const QStringList& types)
```

During a pointer press, checks whether the top visible, selectable hit matches the supplied marking types and its actual hit shape contains the pointer. A nearby snap candidate or bounding box alone does not count. It does not select or edit the mark. An extension can decline the gesture on a match so the view keeps its native editing.

### Measure-surface selection

```cpp
Q_INVOKABLE bool rememberMeasureSurfaceSelectionAt(qreal x, qreal y)
Q_INVOKABLE bool selectMeasureSurfaceAt(qreal pressX, qreal pressY, qreal x, qreal y,
                                      bool roundPartialRange, bool stackWholeMeasure)
```

The press method records the existing range only for a valid measure surface and does not capture the gesture or change the selection. Call before delegating the ordinary click. The release method accepts only matching measure and staff at both positions, rejects stale snapshots, and selects the clicked measure on the clicked staff by default. Opt into rounding an old partial range to complete measures on the same staves, or selecting the vertical stack when the click is outside the old range, there was no old range, or the old range is exactly one complete measure. These calls act on the currently displayed score or part and do not write notation or create an Undo entry.

### `selectRememberedMeasureInterval`

```cpp
Q_INVOKABLE bool selectRememberedMeasureInterval()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: MeasureMetaPolicy.js line 147](../../runtime/modules/shared-ui/MeasureMetaPolicy.js)

```js
if (!click.doublePress) return undefined;
const selected = range ? host.selectRememberedMeasureInterval() : host.selectCapturedRhythm();
return selected ? "edit-selection" : undefined;
```

### `rememberCompleteMeasureSpanAt`

```cpp
Q_INVOKABLE bool rememberCompleteMeasureSpanAt(qreal x, qreal y)
```

Opt-in pre-press snapshot for a complete one-or-more-measure interval on its original staves. It distinguishes a claimed but unsupported selection from an ordinary click: a true result means an explicit range was claimed, not that restoring it is guaranteed. An adjacent ordinary press generated by the same native double-click gesture reuses only the preceding snapshot, never a new range selected by that first click. Use with `selectRememberedMeasureIntervalWithStaffExtent()` and refuse rather than substitute an anchor when restoration fails.

### `selectRememberedMeasureIntervalWithStaffExtent`

```cpp
Q_INVOKABLE bool selectRememberedMeasureIntervalWithStaffExtent()
```

Opt-in variant of `selectRememberedMeasureInterval()`: restores the remembered complete measure extent on exactly its original staff span, rather than only the clicked staff. The click must be inside the snapshot; revision, gesture and selection verification remain identical. It never adds staves to a partial staff selection and consumes the snapshot once. No notation edit or Undo entry is created.

### `sampleTarget`

```cpp
Q_INVOKABLE QVariantMap sampleTarget(qreal x, qreal y, qreal radiusInViewPixels, bool includeRests)
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: gesture.js line 64](../../runtime/modules/smart-slur/gesture.js)

```js
}
snapped = validTarget(host.sampleTarget(x, y, snapped ? heldSnapRadius : snapRadius, !isNoteLine(shape)), shape);
if (snapped || shape === "slur") {
```

### `showSpanPreview`

```cpp
Q_INVOKABLE bool showSpanPreview(const QString& kind, qreal x, qreal y, bool useSampledTarget)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: gesture.js line 66](../../runtime/modules/smart-slur/gesture.js)

```js
if (snapped || shape === "slur") {
host.showSpanPreview(shape, x, y, snapped);
} else {
```

### `storedSettings`

```cpp
Q_INVOKABLE QVariantMap storedSettings() const
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: gesture.js line 12](../../runtime/modules/metatools/gesture.js)

```js
function key(phase, logicalKey, plain, keypad, repeat, host) {
const value = host.storedSettings();
return hold.key({ phase, key: logicalKey, plain, keypad, repeat },
```

### `applyMarkAt`

```cpp
Q_INVOKABLE bool applyMarkAt(qreal x, qreal y, const QString& kind, const QString& code)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: policy.js line 219](../../runtime/modules/metatools/policy.js)

```js
// rejects stale/foreign score anchors. Plugin chooses only what to apply.
host.applyMarkAt(event.x, event.y, mark.kind, mark.code);
return true; // Keep invalid targets from turning into a native selection.
```

### `clearPreview`

```cpp
Q_INVOKABLE void clearPreview()
```

No return value; do not use as an edit receipt.

[Installed use: gesture.js line 68](../../runtime/modules/smart-slur/gesture.js)

```js
} else {
host.clearPreview();
}
```

### `commitSpan`

```cpp
Q_INVOKABLE bool commitSpan(const QString& kind)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

For the generic span kinds `glissando` and `wavy-glissando`, supply two valid pitched-note anchors in temporal order on the same track. The requested straight or wavy form is an explicit unstyled property, preserved through style refresh, Undo/Redo and score save/reload; native staff restrictions still apply. The call does not support a free-floating graphical glissando.

[Installed use: gesture.js line 79](../../runtime/modules/smart-slur/gesture.js)

```js
if (validTarget(target, selectedShape)) {
host.commitSpan(selectedShape);
}
```

### `sampleOnset`

```cpp
Q_INVOKABLE QVariantMap sampleOnset(qreal x, qreal y)
```

A read-only candidate for audition/play. The transient candidate includes `onset` (tick identifier), `staff` (staff index), and `sameStaff` (relative to the captured origin). Another call can replace the sampled target. Use these values only to distinguish positions during a gesture; do not retain them as project identity.

[Installed use: play-from-point.js line 10](../../runtime/modules/metatools/play-from-point.js)

```js
if (doublePress || (option !== "all" && option !== "staff")) return false;
const onset = host.sampleOnset(x, y);
if (!onset || !onset.onset) return false;
```

### `auditionSampledOnset`

```cpp
Q_INVOKABLE bool auditionSampledOnset(bool selectedStaffOnly, int milliseconds)
```

Plays a one-shot preview for 40-400 ms at the sampled onset, including sounding notes from earlier onsets and written tie continuations. All eligible native instrument tracks are temporarily admitted to idle audio processing before their off-stream events are sent. The scope expires after the event and a bounded release grace period. Does not move the playback cursor or change mixer settings.

### `holdSampledOnset`

```cpp
Q_INVOKABLE bool holdSampledOnset(bool selectedStaffOnly)
```

Consumes a sampled onset in the active move phase, releases the previous held preview, and starts the new onset using the native instrument. The single-staff request is scoped to the gesture’s captured staff; a hover gesture can start a fresh sample on another staff. A silent or ineligible position releases the previous preview. Deduplicate visits by onset, and include staff identity when the policy allows moving between staves. The off-stream track scope is retained while this gesture is active, including independent instrument tracks beyond the native two-track idle optimization. It is not a mixer setting or a transport operation. This is an audition, not a cursor or score edit.

### `stopHeldAudition`

```cpp
Q_INVOKABLE void stopHeldAudition()
```

Releases the notes started by the held preview. Safe if no preview is active. It does not stop score playback or flush other sounds. Release the preview when a key gesture ends or the pointer leaves a valid target; the host also clears it as the gesture or view is reset. See [the integrated keyboard audition](../../runtime/modules/product-info/finale-pointer.js) and [the pointer audition tool](../../runtime/modules/metatools/scrub-audition.js).

### `playFromSampledOnset`

```cpp
Q_INVOKABLE bool playFromSampledOnset(bool selectedStaffOnly)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: play-from-point.js line 21](../../runtime/modules/metatools/play-from-point.js)

```js
move(host, x, y);
if (position && !drag) host.playFromSampledOnset(staffOnly);
position = null;
```

### `enterNoteInputAtCapturedPosition`

```cpp
Q_INVOKABLE bool enterNoteInputAtCapturedPosition(bool byDuration = false)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: computer-keyboard.js line 192](../../runtime/modules/speed-entry/computer-keyboard.js)

```js
move(host, x, y);
if (startingPoint && !startDrag && host.enterNoteInputAtCapturedPosition(startWithMidi)) {
policy.setPointerStep(host.displayedStepAt(y));
```

### `displayedStepAt`

```cpp
Q_INVOKABLE QVariant displayedStepAt(qreal viewY) const
```

Optional value: an unresolved view-space pitch is not MIDI pitch zero.

[Installed use: computer-keyboard.js line 193](../../runtime/modules/speed-entry/computer-keyboard.js)

```js
if (startingPoint && !startDrag && host.enterNoteInputAtCapturedPosition(startWithMidi)) {
policy.setPointerStep(host.displayedStepAt(y));
}
```

## [staffnotationedits.h](../../bridge/staffnotationedits.h)

The injected selection editor; do not retain it outside the offer. Use the same selection/score until Apply; an empty scope is not a blank authorization.

### `stockPaletteIcon`

```cpp
Q_INVOKABLE QVariantMap stockPaletteIcon(const QString& palette, const QString& item, const QVariantMap& appearance) const
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: Picker.qml line 421](../../runtime/modules/clef-picker/Picker.qml)

```js
icon: root.scoreEdits && typeof root.scoreEdits.stockPaletteIcon === "function"
? root.scoreEdits.stockPaletteIcon("clefs", tile.entry.id, tile.appearance).icon : undefined
}
```

### `setScoreKeySignature`

```cpp
Q_INVOKABLE bool setScoreKeySignature(int fifths)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `clefMeasureCount`

```cpp
Q_INVOKABLE int clefMeasureCount() const
```

Integer result: an amount/availability or status specific to this operation, not a retained score handle.

[Installed use: Picker.qml line 284](../../runtime/modules/clef-picker/Picker.qml)

```js
readonly property bool bundleDialogResizable: false
readonly property int measureCount: scoreEdits?.clefMeasureCount() ?? 0
property int selected: 0
```

### `clefContext`

```cpp
Q_INVOKABLE QVariantMap clefContext() const
```

Returns staffGroup and currentClef strings, or an empty map. A real code on one staff does not imply support on percussion/TAB.

[Installed use: Picker.qml line 277](../../runtime/modules/clef-picker/Picker.qml)

```js
readPalette()
clefContext = typeof scoreEdits?.clefContext === "function" ? scoreEdits.clefContext() || ({}) : ({})
selected = choiceIndex(clefContext.currentClef ?? "G")
```

### `changeSelectedClef`

```cpp
Q_INVOKABLE QString changeSelectedClef(const QString& code)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 49](../../runtime/modules/clef-picker/Picker.qml)

```js
if (!canSelect(clef)) return false
const outcome = scoreEdits?.changeSelectedClef(clef.id) ?? "stale"
if (outcome !== "applied") {
```

### `keyMeasureCount`

```cpp
Q_INVOKABLE int keyMeasureCount() const
```

Integer result: an amount/availability or status specific to this operation, not a retained score handle.

[Installed use: Picker.qml line 26](../../runtime/modules/key-picker/Picker.qml)

```js
property string status: ""
readonly property int measureCount: scoreEdits?.keyMeasureCount() ?? 0
readonly property bool fullTransposeAvailable: measureCount > 0 && (scoreEdits?.canTransposeSelectedKey() ?? false)
```

### `canTransposeSelectedKey`

```cpp
Q_INVOKABLE bool canTransposeSelectedKey() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 27](../../runtime/modules/key-picker/Picker.qml)

```js
readonly property int measureCount: scoreEdits?.keyMeasureCount() ?? 0
readonly property bool fullTransposeAvailable: measureCount > 0 && (scoreEdits?.canTransposeSelectedKey() ?? false)
readonly property var choices: [1, 2, 3, 4, 5, 6, 7, -7, -6, -5, -4, -3, -2, -1, 0]
```

### `selectedKeyTransposeContext`

```cpp
Q_INVOKABLE QVariantMap selectedKeyTransposeContext() const
```

Read-only snapshot of the validated key-transposition operation. Returns `available`, `bounded`, `measureCount` and `reason` (empty map if the editor lease is invalid). The reason is a stable code: `available`, `requires-all-staves`, `selection-filter`, `linked-parts`, `boundary-tie`, `unsupported-span` or `unavailable`. Structural preflight can also return `invalid-span`, `linked-staff`, `missing-instrument`, `instrument-at-start`, `instrument-inside`, `instrument-at-end`, `multi-measure-rest`, `percussion-change`, `unsupported-key`, `internal-key-change`, `derived-restore`, `no-pitched-staves` or `independent-active-key`. These detailed reason codes do not relax the operation's validation or change its selected scope. A bounded operation covers only the selected complete measures; an anchored operation runs to the next existing key change or score end. The operation must revalidate before writing.

### `selectedKeyTransposeContextWithPolicy`

```cpp
Q_INVOKABLE QVariantMap selectedKeyTransposeContextWithPolicy(bool allowExplicitBoundaryInstrumentChange, bool preserveIndependentSilentKeys) const
```

Additive read-only opt-in for the same validated selection. `allowExplicitBoundaryInstrumentChange` permits an instrument change exactly at an exclusive end measure boundary only if an existing independent, ordinary key event there prevents any restoration write. Interior/start instrument changes, missing or derived boundary keys, linked parts, cross-boundary ties and incomplete scopes remain guarded. `preserveIndependentSilentKeys` preserves the entire local signature timeline of any independently keyed staff containing no chord or grace onset in the interval; every sounding pitched staff must share the native reference concert key. If the first pitched staff is silent and has a different key from sounding staves, the operation refuses rather than selecting a different interval. The result also reports `preservedKeyStaffCount`. Both options default to false in the original API.

### `changeSelectedConcertKey`

```cpp
Q_INVOKABLE QString changeSelectedConcertKey(int fifths, bool transposeNotes)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 240](../../runtime/modules/key-picker/Picker.qml)

```js
value?.doubleBarline !== false)
: edits?.changeSelectedConcertKey(root.choices[root.selected], transposeNotes) ?? "stale"
if (status === "applied")
```

### `changeSelectedConcertKeyWithAppearance`

```cpp
Q_INVOKABLE QString changeSelectedConcertKeyWithAppearance(int fifths, bool transposeNotes, bool naturals, bool doubleBarline)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 237](../../runtime/modules/key-picker/Picker.qml)

```js
: typeof edits?.changeSelectedConcertKeyWithAppearance === "function"
? edits.changeSelectedConcertKeyWithAppearance(root.choices[root.selected], transposeNotes,
value?.cancellationNaturals !== false,
value?.doubleBarline !== false)
: edits?.changeSelectedConcertKey(root.choices[root.selected], transposeNotes) ?? "stale"
```

### `changeSelectedConcertKeyWithPolicy`

```cpp
Q_INVOKABLE QString changeSelectedConcertKeyWithPolicy(int fifths, bool transposeNotes, bool naturals, bool doubleBarline, bool allowExplicitBoundaryInstrumentChange, bool preserveIndependentSilentKeys)
```

Transposes with the options from `selectedKeyTransposeContextWithPolicy`, which the caller must use consistently for preview and apply. The generic operation revalidates the scope and each restriction immediately before its single undo transaction. The options affect transposition only; key-only and atonal editing retain their original semantics. Returns `applied`, `stale`, `unsupported`, `transpose-unavailable`, `boundary-tie` or `failed`.

### `changeSelectedAtonalKey`

```cpp
Q_INVOKABLE QString changeSelectedAtonalKey(bool naturals, bool doubleBarline)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 234](../../runtime/modules/key-picker/Picker.qml)

```js
const status = root.atonal
? edits?.changeSelectedAtonalKey(value?.cancellationNaturals !== false,
value?.doubleBarline !== false) ?? "stale"
: typeof edits?.changeSelectedConcertKeyWithAppearance === "function"
? edits.changeSelectedConcertKeyWithAppearance(root.choices[root.selected], transposeNotes,
```

### `canApplySelectedMark`

```cpp
Q_INVOKABLE bool canApplySelectedMark() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: ArticulationsPicker.qml line 783](../../runtime/modules/metatools/ArticulationsPicker.qml)

```js
accentButton: true
enabled: root.selected !== null && root.permitted(root.selected) && (root.scoreEdits?.canApplySelectedMark() ?? false)
onClicked: {
```

### `hasMarkRange`

```cpp
Q_INVOKABLE bool hasMarkRange() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: ArticulationsPicker.qml line 40](../../runtime/modules/metatools/ArticulationsPicker.qml)

```js
readonly property string bundleDialogTitle: textFor("Articulations", "Articolazioni")
readonly property bool range: (scoreEdits?.hasMarkRange() ?? false)
property var selected: null
```

### `auditionSelectedOnset`

```cpp
Q_INVOKABLE bool auditionSelectedOnset(bool selectedStaffOnly, int milliseconds)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Audition.qml line 33](../../runtime/modules/metatools/Audition.qml)

```js
attempted = true
played = scoreEdits.auditionSelectedOnset(staffOnly, 160)
}
```

### `tempoBpmLimits`

```cpp
Q_INVOKABLE QVariantMap tempoBpmLimits(const QString& beat) const
```

Returns minimum and maximum in the requested beat unit, not an unrestricted BPM range.

[Installed use: ExpressionsPicker.qml line 91](../../runtime/modules/metatools/ExpressionsPicker.qml)

```js
readonly property bool needsBpm: !relativeTempo && !restoresTempo
readonly property var tempoLimits: tempoState.selected ? tempoState : (scoreEdits?.tempoBpmLimits(tempoChoice.beat) ?? ({}))
readonly property string bpmDraft: bpm.currentText.trim()
```

### `insertSelectedTempo`

```cpp
Q_INVOKABLE bool insertSelectedTempo(const QString& beat, double bpm, const QString& caption, const QString& rightBeat)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: ExpressionsPicker.qml line 735](../../runtime/modules/metatools/ExpressionsPicker.qml)

```js
: root.tempoRequested ? (root.restoresTempo ? root.scoreEdits.insertSelectedTempoRestoration(choice.restore, choice.caption)
: root.scoreEdits.insertSelectedTempo(choice.beat,
root.relativeTempo ? 0 : root.enteredBpm, choice.caption, choice.right))
: root.scoreEdits.applySelectedMark(root.chosenKind, root.chosen)
if (applied)
```

### `insertSelectedTempoRestoration`

```cpp
Q_INVOKABLE bool insertSelectedTempoRestoration(const QString& restore, const QString& caption)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: ExpressionsPicker.qml line 734](../../runtime/modules/metatools/ExpressionsPicker.qml)

```js
const applied = root.tempoState.selected ? (root.bpmDraft === root.initialBpmDraft || root.scoreEdits.changeSelectedTempo(root.enteredBpm))
: root.tempoRequested ? (root.restoresTempo ? root.scoreEdits.insertSelectedTempoRestoration(choice.restore, choice.caption)
: root.scoreEdits.insertSelectedTempo(choice.beat,
```

### `selectedTempoInfo`

```cpp
Q_INVOKABLE QVariantMap selectedTempoInfo() const
```

Returns empty, selected:true/editable:false, or editable BPM data. Do not convert a display-only metronome relationship as if it were editable numeric tempo.

[Installed use: ExpressionsPicker.qml line 113](../../runtime/modules/metatools/ExpressionsPicker.qml)

```js
readPaletteOrder()
tempoState = scoreEdits?.selectedTempoInfo() ?? ({})
if (tempoState.editable) {
```

### `changeSelectedTempo`

```cpp
Q_INVOKABLE bool changeSelectedTempo(double bpm)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: ExpressionsPicker.qml line 733](../../runtime/modules/metatools/ExpressionsPicker.qml)

```js
const choice = root.tempoChoice
const applied = root.tempoState.selected ? (root.bpmDraft === root.initialBpmDraft || root.scoreEdits.changeSelectedTempo(root.enteredBpm))
: root.tempoRequested ? (root.restoresTempo ? root.scoreEdits.insertSelectedTempoRestoration(choice.restore, choice.caption)
```

### `applySelectedMark`

```cpp
Q_INVOKABLE bool applySelectedMark(const QString& kind, const QString& code)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: ArticulationsPicker.qml line 785](../../runtime/modules/metatools/ArticulationsPicker.qml)

```js
onClicked: {
if (root.scoreEdits?.applySelectedMark(root.selected[0], root.selected[1])) root.finished(true)
else root.failed = true
```

### `canSetSelectedRepeatBoundaries`

```cpp
Q_INVOKABLE bool canSetSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter) const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 510](../../runtime/modules/volta-picker/Picker.qml)

```js
if (!editingEnding && scoreEdits.canSetSelectedRepeatBoundaries)
availableBoundaries = boundaries.filter(choice => scoreEdits.canSetSelectedRepeatBoundaries(choice.before, choice.end, choice.after))
if (!editingEnding) {
```

### `setSelectedRepeatBoundaries`

```cpp
Q_INVOKABLE bool setSelectedRepeatBoundaries(bool startBefore, bool endAfter, bool startAfter)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `selectedWholeMeasureNumbers`

```cpp
Q_INVOKABLE QVariantMap selectedWholeMeasureNumbers() const
```

Do not infer a whole-bar scope from a note: use the returned measure interval from the whole-measure offer.

[Installed use: Picker.qml line 31](../../runtime/modules/volta-picker/Picker.qml)

```js
readonly property var targetSpan: typeof scoreEdits?.selectedWholeMeasureNumbers === "function"
? scoreEdits.selectedWholeMeasureNumbers() : ({})
property string navigationResult: ""
```

### `selectedRepeatPlayCount`

```cpp
Q_INVOKABLE int selectedRepeatPlayCount() const
```

Integer result: an amount/availability or status specific to this operation, not a retained score handle.

[Installed use: Picker.qml line 512](../../runtime/modules/volta-picker/Picker.qml)

```js
if (!editingEnding) {
const count = scoreEdits.selectedRepeatPlayCount()
if (count >= 2 && count <= 99) repeatPlayCount = count
```

### `setSelectedRepeatBoundariesWithCount`

```cpp
Q_INVOKABLE bool setSelectedRepeatBoundariesWithCount(bool startBefore, bool endAfter, bool startAfter, int playCount)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 777](../../runtime/modules/volta-picker/Picker.qml)

```js
? root.scoreEdits.setRepeatEnding(selected.pass, selected.open, selected.label)
: root.scoreEdits.setSelectedRepeatBoundariesWithCount(selected.before, selected.end, selected.after,
selected.end ? root.repeatPlayCount : 0)
if (applied)
root.finished(true)
```

### `repeatEndingState`

```cpp
Q_INVOKABLE QVariantMap repeatEndingState() const
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: Picker.qml line 503](../../runtime/modules/volta-picker/Picker.qml)

```js
Component.onCompleted: {
const state = scoreEdits.repeatEndingState()
editingEnding = Boolean(state && state.passes)
```

### `selectedVoltaPlacement`

```cpp
Q_INVOKABLE QString selectedVoltaPlacement() const
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 507](../../runtime/modules/volta-picker/Picker.qml)

```js
measureCount = scoreEdits.meterMeasureCount()
placement = scoreEdits.selectedVoltaPlacement()
}
```

### `canCreatePairedEndings`

```cpp
Q_INVOKABLE bool canCreatePairedEndings() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 37](../../runtime/modules/volta-picker/Picker.qml)

```js
? scoreEdits.navigationMarkAvailability(navigationChoice.kind, navigationChoice.id) : ""
readonly property bool canPair: typeof scoreEdits?.canCreatePairedEndings === "function" && scoreEdits.canCreatePairedEndings()
readonly property bool canCommit: placingNavigation ? navigationAvailability === "available"
```

### `createPairedEndings`

```cpp
Q_INVOKABLE bool createPairedEndings()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 702](../../runtime/modules/volta-picker/Picker.qml)

```js
onClicked: {
if (root.scoreEdits.createPairedEndings()) root.finished(true)
else root.failed = true
```

### `navigationMarkAvailability`

```cpp
Q_INVOKABLE QString navigationMarkAvailability(const QString& kind, const QString& preset) const
```

Use the native availability result before offering the mark; insertion can still be refused if the scope has changed.

[Installed use: Picker.qml line 36](../../runtime/modules/volta-picker/Picker.qml)

```js
readonly property string navigationAvailability: placingNavigation && navigationChoice
? scoreEdits.navigationMarkAvailability(navigationChoice.kind, navigationChoice.id) : ""
readonly property bool canPair: typeof scoreEdits?.canCreatePairedEndings === "function" && scoreEdits.canCreatePairedEndings()
```

### `insertSelectedNavigationMark`

```cpp
Q_INVOKABLE QString insertSelectedNavigationMark(const QString& kind, const QString& preset)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 743](../../runtime/modules/volta-picker/Picker.qml)

```js
const option = root.navigationChoice
const result = root.scoreEdits.insertSelectedNavigationMark(option.kind, option.id)
if (result === "available")
```

### `insertSelectedVolta`

```cpp
Q_INVOKABLE bool insertSelectedVolta(const QVariantList& passes, bool open, const QString& label)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 210](../../runtime/modules/volta-picker/Picker.qml)

```js
const label = passes.map(pass => pass + ".").join(", ")
return scoreEdits.insertSelectedVolta(passes, form.openEnd, label)
}
```

### `setRepeatEnding`

```cpp
Q_INVOKABLE bool setRepeatEnding(int pass, bool open, const QString& label)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Picker.qml line 776](../../runtime/modules/volta-picker/Picker.qml)

```js
const applied = root.editingEnding
? root.scoreEdits.setRepeatEnding(selected.pass, selected.open, selected.label)
: root.scoreEdits.setSelectedRepeatBoundariesWithCount(selected.before, selected.end, selected.after,
```

### `selectedRangeCopyLimits`

```cpp
Q_INVOKABLE QVariantMap selectedRangeCopyLimits() const
```

Returns integer following and below maxima. Zero is not permission to append new bars/staves.

[Installed use: Range.qml line 15](../../runtime/modules/mark-copy/Range.qml)

```js
readonly property bool bundleDialogResizable: false
readonly property var limits: scoreEdits.selectedRangeCopyLimits()
readonly property bool down: direction.currentIndex === 1
```

### `copySelectedRange`

```cpp
Q_INVOKABLE QString copySelectedRange(const QString& direction, int count)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Range.qml line 70](../../runtime/modules/mark-copy/Range.qml)

```js
onClicked: {
root.status = root.scoreEdits.copySelectedRange(root.down ? "below" : "following", count.value)
if (root.status === "applied") root.finished(true)
```

### `previewSelectedDurationReflow`

```cpp
Q_INVOKABLE QVariantMap previewSelectedDurationReflow(int numerator, int denominator, int dots) const
```

Return map is a proposal, not a transaction token; no mutation. Do not promise unsafe clipping or handle transfers yourself.

[Installed use: DurationReflow.qml line 16](../../runtime/modules/speed-entry/DurationReflow.qml)

```js
readonly property int denominator: Math.pow(2, duration.currentIndex)
readonly property var plan: scoreEdits.previewSelectedDurationReflow(1, denominator, dotted.checked ? 1 : 0)
property string status: ""
```

### `applySelectedDurationReflow`

```cpp
Q_INVOKABLE QString applySelectedDurationReflow(int numerator, int denominator, int dots)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: DurationReflow.qml line 61](../../runtime/modules/speed-entry/DurationReflow.qml)

```js
onClicked: {
root.status = root.scoreEdits.applySelectedDurationReflow(1, root.denominator, dotted.checked ? 1 : 0)
if (root.status === "applied") root.finished(true)
```

### `meterMeasureCount`

```cpp
Q_INVOKABLE int meterMeasureCount() const
```

Integer result: an amount/availability or status specific to this operation, not a retained score handle.

[Installed use: Picker.qml line 170](../../runtime/modules/meter-picker/Picker.qml)

```js
}
readonly property int measureCount: scoreEdits?.meterMeasureCount() ?? 0
readonly property var allPrimary: defaultMeters.concat(extraPresets(paletteSnapshot.value?.pinnedMeters))
```

### `changeSelectedMeter`

```cpp
Q_INVOKABLE QString changeSelectedMeter(int numerator, int denominator)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 157](../../runtime/modules/meter-picker/Picker.qml)

```js
outcome = appearance === "numeric"
? scoreEdits?.changeSelectedMeter(numerator, denominator) ?? "stale"
: scoreEdits?.changeSelectedMeterWithAppearance(numerator, denominator, appearance) ?? "stale"
```

### `changeSelectedMeterWithAppearance`

```cpp
Q_INVOKABLE QString changeSelectedMeterWithAppearance(int numerator, int denominator, const QString& appearance)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 158](../../runtime/modules/meter-picker/Picker.qml)

```js
? scoreEdits?.changeSelectedMeter(numerator, denominator) ?? "stale"
: scoreEdits?.changeSelectedMeterWithAppearance(numerator, denominator, appearance) ?? "stale"
}
```

### `requestTimeSignature`

```cpp
Q_INVOKABLE QVariantMap requestTimeSignature()
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: Picker.qml line 47](../../runtime/modules/meter-picker/Picker.qml)

```js
function createMeter() {
const captured = scoreEdits?.requestTimeSignature() ?? {}
if (!validMeter(captured)) return
```

### `changeSelectedMeterWithDetails`

```cpp
Q_INVOKABLE QString changeSelectedMeterWithDetails(int numerator, int denominator, const QString& appearance, const QString& top, const QString& bottom, const QVariantList& groups)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 153](../../runtime/modules/meter-picker/Picker.qml)

```js
} else if (activeMeter.top || activeMeter.bottom || activeMeter.groups?.length) {
outcome = scoreEdits?.changeSelectedMeterWithDetails(numerator, denominator, appearance,
activeMeter.top ?? "", activeMeter.bottom ?? "", activeMeter.groups ?? []) ?? "stale"
} else {
outcome = appearance === "numeric"
```

### `changeMeterFromSelection`

```cpp
Q_INVOKABLE QString changeMeterFromSelection(int numerator, int denominator, const QString& appearance, const QString& top, const QString& bottom, const QVariantList& groups)
```

String result. Preserve the exact status branch from the installed caller; do not treat it as a Boolean (a nonempty error message is also truthy).

[Installed use: Picker.qml line 150](../../runtime/modules/meter-picker/Picker.qml)

```js
if (measureCount === 1 && typeof scoreEdits?.changeMeterFromSelection === "function") {
outcome = scoreEdits.changeMeterFromSelection(numerator, denominator, appearance,
activeMeter.top ?? "", activeMeter.bottom ?? "", activeMeter.groups ?? [])
} else if (activeMeter.top || activeMeter.bottom || activeMeter.groups?.length) {
outcome = scoreEdits?.changeSelectedMeterWithDetails(numerator, denominator, appearance,
```

### `setMeasureTimeSignature`

```cpp
Q_INVOKABLE bool setMeasureTimeSignature(int numerator, int denominator)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

No direct JS/QML call site matched in the bundled source. This may be a host seam or a compatibility overload; do not expose it as a new standalone API without review.

### `apply`

```cpp
Q_INVOKABLE bool apply(const QString& kind, const QString& value)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: Assignments.qml line 40](../../runtime/modules/metatools/Assignments.qml)

```js
if (externalContext) {
if (!session.apply()) { conflict = true; return; }
reloadAssignments(false);
```

## [stockpaletteicons.h](../../bridge/stockpaletteicons.h)

The installed QML stock palette port; use actual stable catalog IDs from the bundle. This is read-only and does not apply the returned palette item.

### `icon`

```cpp
Q_INVOKABLE QVariantMap icon(const QString& palette, const QString& item, const QVariantMap& appearance) const
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: InlineCatalog.qml line 472](../../runtime/modules/smart-slur/InlineCatalog.qml)

```js
readonly property var stockIcon: stockRequest.length && root.stockPalettes
? root.stockPalettes.icon(stockRequest[0], stockRequest[1],
cell.shapeId === "precipitando"
? { _paintRevision: root.stockPaintRevision, scale: Math.max(0.5, Math.min(1.3, cell.width / 110)) }
: { _paintRevision: root.stockPaintRevision }).icon
```

## [scopedinputarticulation.h](../../bridge/scopedinputarticulation.h)

Injected callback port and one-use modal choice; neither can be imported. See the lease notes in the signature index.

### `settings`

```cpp
Q_INVOKABLE QVariantMap settings(const QString& module) const
```

JS object / QML var. Treat missing fields as unavailable and inspect the source implementation for the current keys; an empty result never permits a write.

[Installed use: sticky-articulation-routing.js line 13](../../runtime/modules/product-info/sticky-articulation-routing.js)

```js
if (!port) return null;
const overrides = meta.assignmentOverrides(port.settings("metatools"));
return meta.usesAssignedKeys("A", overrides) ? meta.marking("A", key, overrides) : null;
```

### `active`

```cpp
Q_INVOKABLE bool active() const
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: sticky-articulation-policy.js line 11](../../runtime/modules/product-info/sticky-articulation-policy.js)

```js
pending = null;
if (host.active()) host.release();
}
```

### `acquire`

```cpp
Q_INVOKABLE bool acquire(const QString& symbol)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: sticky-articulation-policy.js line 46](../../runtime/modules/product-info/sticky-articulation-policy.js)

```js
const mark = host.assignment(input.key);  // current MetaTool preferences
if (mark && mark.kind === "articulation" && host.acquire(mark.code)) pending = null;
}
```

### `release`

```cpp
Q_INVOKABLE bool release()
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: sticky-articulation-policy.js line 11](../../runtime/modules/product-info/sticky-articulation-policy.js)

```js
pending = null;
if (host.active()) host.release();
}
```

### `openChooser`

```cpp
Q_INVOKABLE bool openChooser(int id, const QString& file, const QString& title)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: sticky-articulation-policy.js line 39](../../runtime/modules/product-info/sticky-articulation-policy.js)

```js
pending.chooser = true;
if (!host.openChooser(id) && pending?.id === id) pending = null;
}
```

### `choose`

```cpp
Q_INVOKABLE bool choose(const QString& code)
```

Boolean request/operation result. False means not handled or not available; for an action opener, true is not evidence that the score changed.

[Installed use: StickyArticulationPicker.qml line 22](../../runtime/modules/product-info/StickyArticulationPicker.qml)

```js
function word(en, it) { return italian ? it : en }
function select(code) { if (scoreEdits.choose(code)) finished(true) }

```

