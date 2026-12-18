# Time signature: complete measures and numeric custom meters

With the existing Meter Picker extension enabled, use the Time signature
toolbar/menu command after selecting one note or rest, or after
range-selecting at least two complete measures in the main score. A range
may come from a single staff: the meter change is score-wide. The dialog
says how many complete measures are affected. Its toolbar action, manifest
URI and trust are unchanged.

Pick a standard meter or **Custom time signature**. The numerator is 1–128
and the denominator is a power of two from 1 through 64. The custom meter
is used once; it is not added to a persistent grid. It must fit the selected
duration exactly. Reprise asks the native MuseScore meter operation to
rewrite the rhythm, restores the following meter without changing its
tick, and groups the entire edit into one Undo. The code does not perform
rebar, pitch transposition or notation placement in JavaScript. An identical
effective signature does not add a redundant time signature or Undo step.

The current scope requires 2–128 complete measures for a range, with
unchanged score, Undo revision, selection boundaries and staff limits
through confirmation. It refuses excerpt editing, ranges in masters with
linked parts, partial measures, multi-measure rests, pickups, local
meters, existing internal time changes and section/frame boundaries it
cannot rewrite without changing the selected extent. It leaves Clef and
Key behavior unchanged, and does not add per-staff meter, additive grouping,
custom display text, persistent grid organization or the old double-click
route. Use the existing MuseScore palette and editing workflow for those.

## Integrated acceptance

1. In a disposable, part-free score in 4/4, select all of bars 2 and 3.
   Open Time signature and choose 2/4. Verify four complete 2/4 bars occupy
   the same ticks, other staves follow, bar 4's original music/meter and the
   end of score are at the same ticks. Undo once and redo once.
2. With the same original selection choose custom 5/8; the total duration
   is not divisible, so the specific message appears and score and Undo
   stay unchanged. Choose custom 1/8, confirm and check ordinary rebar.
   The same existing meter should do nothing. Cancel should not edit.
3. Try a partial range, a pickup, internal meter, local meter, frame/section
   break and a range in a score with a linked part; verify no side effects.
4. Switch to Italian, restart and repeat the custom-meter form. Validate
   high DPI: the Cancel/OK row is outside the scrollable content.
