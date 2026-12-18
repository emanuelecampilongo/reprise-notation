# Key signature over a complete measure range

With the existing Key Picker extension enabled, choose Key signature from the
toolbar or Extensions. Selecting one note or rest retains the existing pilot:
the concert key signature changes from its measure on pitched staves, with
no pitch transposition. The picker offers conventional signatures from seven
flats to seven sharps and describes them in concert pitch even in written view.

Select two or more complete measures to limit the edit to that time range
across the score. This changes every eligible pitched staff, not just the
rigo used to select the interval. Percussion staves do not receive a key
signature or transposed notes. The native key-signature operation calculates
the written key for transposing instruments and restores the previous
effective key at the first measure after the range; an explicit boundary
key is left intact. No JS pitch or transposition is performed.

**Transpose notes to the selected key (Closest interval)** is optional and
off by default. It requires an exact complete selection across all staves,
including all voices and chord notes, and one shared concert source key.
The native engine chooses the closest interval and transposes ordinary
notes in that exact selection before setting the new key and its restore
boundary. Chord symbols and fret diagrams are unchanged. Where the app
cannot safely scope linked or dead notes, differing keys, nonstandard staff
types, a filter, or ties across a boundary, transposition is unavailable
instead of changing only part of the selection. Successful changes take
one Undo; a native failure rolls back the operation.

Ranges with linked parts or staves, linked notes in transposition, internal
key changes, instrument changes, custom/atonal keys, multi-measure rests and
partial selections are outside this pilot. The single-note path still uses
the prior linked-staff handling. The old double-click placement, overwriting
internal changes, automatic double barline and courtesy naturals are not
included. Transposing from a single note to the next key change is also not
offered; use an explicit complete selection instead.

## Integrated acceptance

1. In a disposable score without linked parts, put notes in four bars of
   concert C. Include a B-flat instrument and a percussion staff. Select bars
   2 and 3 in the full score from all staves, disable voice/note filters, open
   Key signature, choose two sharps (concert D) and check **Transpose notes**.
   Notes in bars 2 and 3 rise two semitones, the B-flat instrument displays
   the written equivalent in written pitch mode, and bar 4 returns to its
   previous key and keeps its notes. Bar 1 and percussion voices do not
   change. Undo once, then redo once. Choose a target whose closest interval
   is downward as a second check.
2. Repeat without checking transpose, starting the range selection on only
   one pitched staff. The armature still changes score-wide, but neither
   note pitches nor chord symbols change.
3. Check an existing explicit bar-4 key, a crossing tie, voice filters,
   instrument changes, a linked part and partial measures. Confirm no writes
   on rejection or Cancel. Verify selecting a single note still offers the
   old behavior without the transpose option.
