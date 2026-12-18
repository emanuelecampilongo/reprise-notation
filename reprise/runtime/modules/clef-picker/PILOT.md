# Change clef on one staff

Use the existing **Clef** toolbar or Extensions action. With one note or
rest selected, the existing behavior is unchanged: the clef takes effect
from the start of that measure on the selected staff. Native linked staff
handling for that path is unchanged.

For a bounded change, select at least two complete measures (up to 128) on
one staff in the main score, then open the same picker. Choose a standard
clef and confirm. The native clef writer applies it at the first measure
and preserves the effective old clef immediately after the range (or keeps
the already explicit boundary clef). Before and after remain unchanged, as
do all other staves. No note pitch is changed. Both clef operations share
one Undo; Cancel or rejection writes nothing.

This is the bounded portion of the 1.2.86 workflow, not the older
double-click placement or the full native palette. The initial interval
support is limited to an unlinked, non-transposing standard staff; it
refuses excerpt/linked-part ranges, multi-staff or partial selections,
internal clef changes, instrument/staff-type changes or discordant
concert/written clefs, and section/frame or multi-measure-rest boundaries
that cannot be addressed unambiguously. A selected range is rechecked
against the original notation, measure ticks, staff bounds and Undo
revision. Percussion and tablature remain choices in the existing single
measure picker.

## Integrated acceptance

In a disposable score without linked parts, choose the upper of two
standard, non-transposing staves in treble. Range-select bars 2 and 3 of
that staff, choose Bass, and verify bar 1 and bar 4 are still in treble,
bars 2–3 are bass, and the other staff and note pitches did not change.
Undo once and redo once. Put an explicit alto clef at bar 4 and repeat
from the original state; the explicit boundary must stay alto. Use a
partial/multi-staff range or place a clef inside the selected range and
check no new Undo entry. Confirm the old one-note workflow still works,
then switch to Italian and reopen the same dialog.

**Properties** opens the same cell properties dialog as a MuseScore palette. OK saves the cell appearance in the plugin; Cancel and Esc leave it unchanged. The score and native palettes are not modified.
