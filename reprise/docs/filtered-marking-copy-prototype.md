# Filtered marking copy: bounded prototype

The former Reprise runtime used finalecopy.cpp::copySelectedMarks and
captureClipboardMarks/pasteClipboardMarks over rectangular notation ranges.
It matched relative ticks and voices without copying rhythms, skipped
duplicate articulation subtypes and replaced an existing dynamic only
when its destination was unambiguous. The new operation adopts those
rules for two existing chords in one score; it never creates or replaces a
note, chord, rest, rhythm, or spanner. It rejects grace/non-track chords,
foreign scores, dissimilar staff time stretches and active edits. It
copies only native articulations and exact-track dynamic annotations.
No source mark is removed. No change creates no Undo entry.

The opt-in bundle defines three menu actions and owns the two-click gesture
and filter policy. It requests a scoped source chord only on release of a
click, then calls the typed copy operation after a separate destination
click. Dragging never applies markings. The retained anchor is validated by
its score-view context and Undo revision, and reset on focus loss, tool
switch or cancellation. The three filters are staged as actions in the
single installed Reprise Notation Plugin; they do not add toolbar buttons.
GUI validation and the final documentation review remain pending.

No general clipboard/range, repeat count, selection UI, target preview,
or drops on rests are included. Cross-staff and linked-part behavior must
be tested before widening exposure.
