# Articulations, expressions, repeat endings and copying

These are source-build contracts pending the consolidated Windows test pass. The native application still owns score transactions. The plugin owns commands, naming, form layout, labels, preferences and choice of musical operation.

## Editor window sizing

A plugin editor may declare `readonly property bool bundleDialogResizable: false`
on its root QML item for a compact, fixed-size form, with suitable
`implicitWidth` and `implicitHeight`. This presentation-only option does not
grant a new capability or change how actions apply to the score. Leave it
unset for larger lists that benefit from resizing, such as Articulations
and Expressions. If the editor has more content than fits, make the content
scrollable and keep the confirmation buttons reachable.

## Selection and double-click

Activate the corresponding Articulation or Expression Metatool and double-click a supported notation item, without dragging. An assigned held MetaTool key takes precedence. The first click is left to normal score selection when no tool needs it. If needed, use the explicit **Articulations** or **Expressions** action from Extensions with a selection already present. The picker only applies when the score and its bound selection are still valid.

The Articulations picker provides common articulations, ornaments and fermata, fingering 1–5, three arpeggios and basic jazz lines. Use **More** to show the full list and **Show groups** to group it. Favorites live with the plugin and changes to Favorites are saved independently of applying a mark. Use a single compatible note for fingering, arpeggios and jazz lines. Common articulation/ornament/fermata operations can apply through the native palette to a bounded range. This is not a claim that the entire historical symbol grid or its artwork has been recreated.

## Repeat endings

From the Repeats picker, open **Add ending** and choose **Create first and second endings** when available. It puts a closed first ending on the captured measure or range, the native end-repeat at its last barline, and an open second ending in the immediately following measure. It respects an existing repeat start or the native implicit beginning. It refuses overlaps, missing following measure, repeat groups that would be split and unsupported part layouts. One Undo removes the entire paired operation. Verify both playback passes as well as the visible brackets.

## Copying

**Copy selected passage** uses at least two complete measures in the main score. Choose **Following measures** or **Staves below**, then the number of copies. Destinations begin immediately after or below the selection, and the plugin asks to **Copy and replace**. Native paste replaces any destination material. Every target must fit and accept the native staff data; a refusal rolls the whole batch back. One Undo reverses every copy. There is no system clipboard access in this path. Arbitrary destination picking and pasting from the system clipboard are outside this source revision.

The separate **Copy articulations**, **Copy dynamics** and **Copy articulations and dynamics** actions still use two clicks and leave the destination notes and rhythm unchanged.

## Batch acceptance

Check one range and one single-note mark, a refused fingering on a range, drag and Escape with no spurious chooser, and Caps Lock plus a held MetaTool key outside its own view. Verify note selection under an existing range using a real double click. For copy, test horizontal and vertical destinations with occupied and empty music, incompatible staves/time stretches, boundary failure, one Undo/Redo, and unchanged original selection on failed paste. For repeats, check native playback including the second ending and reject an overlapping ending without disturbing the score.


## Repeat playback count

A selection-scoped editor can read the existing end barline's total playback count. The first play is included; a returned zero indicates that no eligible end repeat is present.

    const existing = scoreEdits.selectedRepeatPlayCount();
    const initial = existing || 2;

For a single staff-selection target at a supported measure, add or keep an end repeat and set the total number of plays in the same native undo step:

    if (scoreEdits.canSetSelectedRepeatBoundaries(false, true, false))
        scoreEdits.setSelectedRepeatBoundariesWithCount(false, true, false, 4);

The count must be 2–99 with an ending barline. Pass zero to preserve the existing or native default count, or when adding only a start. The operation rejects stale selections, linked-part scope and unsupported barlines. Repeating an identical operation does not add another Undo step. The Reprise plugin owns the picker, translations and default control value.


## Copy a selected passage to a point

A trusted pointer script claims the press only after a read-only preview validates both the live selection and destination. The press stores no clipboard bytes.

    function begin(host, x, y, doublePress) {
        return !doublePress && host.previewRangeCopyAt(x, y);
    }

Track pointer movement in the plugin. After a successful preview, use the following only on release of the same click, not after a drag:

    function finish(host, x, y) {
        if (!dragged) host.commitRangeCopyAt(x, y);
    }

The host compares the original source and destination again; changing the score, moving to another measure or staff, and selecting a different passage invalidate the proposal. The main-score source is one or more complete measures, and the destination must fit on matching measures without overlapping it. Success replaces the matching destination passage in one undoable edit. This does not read or write the operating-system clipboard, alter the native Ctrl+click shortcut, or select a global mouse hook.

### Custom time signatures

`requestTimeSignature()` opens the native value editor for a live, whole-measure selection. It returns an empty map on cancel or a stale selection; otherwise it returns `n`, `d`, `top`, `bottom`, and an ordered `groups` array of `{position, action}`. The editor never writes the score or the native palette. The Reprise plugin saves confirmed custom meters in **More** without applying them to the score. It may move tiles between grids; only user-created meters can be deleted.

```qml
const custom = scoreEdits.requestTimeSignature()
if (custom.n && custom.d) {
    // Call only after the user confirms the new time signature.
    const args = [custom.n, custom.d, "numeric", custom.top, custom.bottom, custom.groups]
    const result = scoreEdits.meterMeasureCount() === 1
        ? scoreEdits.changeMeterFromSelection(...args)
        : scoreEdits.changeSelectedMeterWithDetails(...args)
    // "applied" means the native rewrite committed in one undo step.
}
```

The forward edit requires one selected measure; it delegates rebar to the native engine from that measure. The bounded edit instead requires an exact number of new measures in the selected span and preserves the following music. Do not retry a rejected bounded edit as a forward edit, because that would change the scope. A forward edit returns `tuplet-boundary` if the native engraver cannot split a tuplet at a new barline. The score is unchanged; choose another starting measure or time signature. The ratio is bounded to 1–128 over a power of two up to 64; display strings are plain characters (up to 32 each); beam positions are in 32nd-note units. Common and cut time do not accept custom text or beams. Unsupported selections and malformed values leave the score unchanged.
