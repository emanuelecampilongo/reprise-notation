# Repeats pilot

Enable the existing Reprise Repeats extension and choose **Repeats** from its
toolbar or Extensions menu. This is the same optional bundle and action ID.

- Select one note or one rest: the barline choices remain available where
  the native operation accepts them. The **Add ending** tab creates a volta
  in that measure without changing any barline.
- Select a range of at least two complete measures in the master score:
  **Add ending** opens directly. Enter distinct playback passes 1–99 (up to
  32 comma-separated numbers), and optionally check **Open end hook**.
  The closed end is the default. The native line spans the start of the first
  measure to the end of the last, independently of the staff selected.
- Select an existing ending line: the same command opens the edit picker
  without inserting another line. Existing first/second open/closed presets
  still preselect on an exact match; custom state remains untouched until an
  explicit replacement is chosen.

The native writer refuses an overlapping volta, a selection changed since
opening, read-only score, partial or multi-measure rests, linked parts and
ranges interrupted by frames or section breaks. Adjacent endings may share
a boundary. No jump, Segno/Coda, paired-endings macro or automatic repeat
barline/count is created. The written label is separate from the playback
pass list. The one Undo removes only the newly inserted line.

## Test drawing and playback separately

**Drawing and scope**: In a disposable, unlinked score, select two complete
bars, choose Repeats, enter 1,3, choose open and confirm. Verify the line runs
from the first bar's left boundary through the last bar's right boundary,
the numbers are shown sorted, the right hook is absent, and a single Undo
removes the line without changing barlines or repeat count. Repeat with a
closed end. Confirm a second overlapping insertion is refused, while a
neighboring interval beginning at the same end tick is allowed. Cancel
should leave no line. Verify the standard single-bar barline tool and
the existing-volta editor still use their original Undo paths.

**Playback**: Use a separate score of at least six audible, distinguishable
measures. With playback repeats enabled, use the existing barline commands
to start a repeat before bar 2 and end it after bar 4. Create a first ending
over bars 3–4 and a second ending at bar 5. Confirm the native engine plays
bars 2→3→4 on the first pass, then 2→5 on the second, and continues. Check
that opening/closing the hook does not change pass numbers. A volta drawn
without valid surrounding repeat barlines is not evidence that the whole
repeat playback form has been set up.

The focused C++ fixture inspects native spanner boundaries, flags and Undo
on a disposable score without audio. Qt checks the editor and plugin
action entry. The integrated app must still confirm rendering and native
playback behavior above.

## Markers and jumps

Select one note or one rest in the destination measure, then open
**Repeats > Markers and jumps**. Ranges still use the existing ending mode;
moving the selection after opening invalidates this editor.

The base native presets are Segno, Coda, Fine, To Coda and To Coda (symbol);
D.C., D.S., D.C. al Fine, D.S. al Fine, D.C. al Coda and D.S. al Coda. The
plugin supplies only chooser text. The native Marker/Jump type supplies its
printed text, playback label or references, and alignment. In particular
**To Coda** is the forward instruction at the end of a measure, with the
native playback label coda; **Coda** is the destination at the beginning
of a measure, with the distinct native label codab. To Coda's two
display variants share one label and therefore cannot be added twice.

For jumps, use a single-section master score with no other jump. A target
Segno must precede the jump. A required Fine or To Coda must be after the
return target and before the jump, on a distinct measure. For a Coda jump
the native Coda destination must lie after the jump. Matching labels must
be unique and the marker must have the proper native type; the picker does
not silently add, rename or substitute any reference. Additional jumps,
double variants, custom reference chains, linked-part scores and
multi-measure rests remain outside the pilot. Use the native palette for
such workflows. Undo removes only the requested item.

### Integrated navigation checks

- **Drawing**: In a plain four-bar main score, add a Segno in bar 1, To Coda
  (symbol) in bar 2, and Coda in bar 4. Check left, right and left placements
  respectively; reject adding To Coda text anywhere while its symbol
  variant exists. Add D.S. al Coda in bar 3. Check printed tokens and
  round-trip save/reopen, then verify reversing the last edit removes only
  the jump. Confirm a missing, duplicated or out-of-order marker leaves
  the score unchanged.
- **Playback**: With native repeat playback enabled in the same score,
  give each measure a different audible rhythm. The native playback order
  should be 1→2→3→1→2→4. Verify separately D.C. al Fine with a Fine placed
  before the jump. A printed symbol or a successful write is not evidence
  for a playback route. The C++ fixture asserts the stock RepeatList
  sequence separately from the written type and post-Undo state; audio and
  GUI behavior are part of the integrated pass.

### Opening an editor on a complete measure

A trusted installed macro can open a bundle-local QML editor on a selected
note or rest, or on a complete measure span, including a single measure
selected by a context click.

```js
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools || !tools.openSelectedWholeMeasureEditor("Picker.qml", "Edit measures")) {
        api.interactive.info("Edit measures", "Select a note, a rest or complete measures.");
    }
}
```

The return value indicates whether the editor was opened, not whether the
user applied an edit. Partial ranges, closed scores, unsupported linked
parts and multi-measure rests remain excluded. The QML editor receives a
selection-scoped lease; it must treat stale or failed operations as such and
leave the score unchanged. Operations that target exactly one measure
remain unavailable on multi-measure ranges.

The installed plugin's measure-menu contribution names a hidden macro and
the local gesture script that must be active. Reprise supplies both paths
and the localized captions; the host checks the active script and only
dispatches the registered command. Turning off the checkbox in Reprise
preferences leaves the native context menu and toolbar behavior unchanged.
