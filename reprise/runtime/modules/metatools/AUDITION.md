# Audition the selected onset

Enable the existing Reprise Metatools extension. In the main score select one
note or one rest, then open **Extensions > Audition onset**. Choose **Selected
staff** to hear notes beginning at that position on the selected staff, or
**All visible staves** to hear the onset across the score. A staff that has
only rests at that onset is silent. The selected staff is the staff to which
the chosen voice belongs, not a visual cross-staff beam destination.

This is a bounded form of 1.2.86's scrub audition, not continuous playback
from a staff. It groups notes by native instrument track but filters the
staff before grouping, so two piano staves can use the same instrument
without sounding the other staff in selected-staff mode. Chords sounding at the
sampled tick include sustained notes from earlier onsets and written tie
continuations; later attacks are not added. The plugin chooses 160 ms, and the typed host accepts
only durations from 40 to 400 ms.

The host keeps the original selection/notation/Undo scope and requires the
master score and an idle, initialized player. It reads effective master and
track mute state, including native solo resolution, and requires a registered
instrument track. This preview does not use or change the preference for
hearing notes while editing: it is an explicit user action. The existing
native off-stream event path uses its normal instrument routing, and
receives false for flushSound. An explicit, context-local idle-processing
scope retains all eligible tracks while auditioning; overlapping scopes
are independent and release after a bounded grace period. The default
idle optimization remains unchanged without a scope. The plugin does not change mixer or solo/mute
settings, start, seek, stop, or pause score playback, and does not flush
unrelated previews when the dialog closes. Events end on their own. Excerpt
playback, drag scrub and continuous single-staff transport are outside this
slice. The continuous historical audition cannot isolate sibling staves on
a shared track via the current transport API and is not emulated with mixer
changes.

## Integrated acceptance

1. Open a main score with a piano grand staff and another instrument,
   placing distinct pitches at one onset. Choose Selected staff on each
   piano staff and verify only that staff's attack. All visible staves should
   play the whole onset. Verify the cursor, selection, Undo and current
   tempo are unchanged, then close during/after audition.
2. Repeat with the piano track muted and with another track soloed. Verify
   no bypass of native mute/solo and no mixer changes. If one staff rests at
   the onset, selecting its rest and choosing Selected staff is silent.
3. Start native playback separately. The preview should be refused, with
   no stop, seek, flush or mixer changes. Close it and verify native playback
   continues. Verify an excerpt and stale selections are refused.

The Qt Quick test exercises both actions and finite arguments. The native
fixture uses an upstream shared-piano score and checks actual staff
partitioning, effective mute filtering and non-flushing off-stream dispatch.
Physical audio and the full host entry point require integrated acceptance.

## Drag audition (scrub)

Use **Extensions > Scrub audition (all visible staves)** or
**Extensions > Scrub audition (selected staff)**, then press and drag across
the notation. The initial click sets the staff for the selected-staff mode;
moving onto a different staff does not retarget that drag. The other mode
uses all visible staves at each onset. These are explicit toggle commands:
select the same command again to leave the tool, or activate another tool.
The pointer gesture ends on release or cancellation. No Space/Ctrl shortcuts
are reassigned. Ordinary native clicks are untouched while this tool is off,
when a press does not hit a supported measure, or when native playback is
already running.

This reproduces the finite note-onset branch of 1.2.86's scrub. The native
hit resolver snaps to the nearest onset in the measure under the pointer;
a held pointer at the same onset does not retrigger, and a silent/rest
position may be traversed to reach later notes. Native effective mute and
solo still apply. The selected-staff gesture forms its event groups from
that staff only, even when a piano uses one shared instrument track. No
sustained audio is started, no mixer state is changed, and mouse release
does not flush or stop an unrelated preview.

The 1.2.86 Space+click path for continuous playback was deliberately not
recreated by composing a silent seek and native play: the current controller
does not return a scoped start/stop lease, can reposition implicitly during
a loop, and starts asynchronously. Its continuous routing identifies an
instrument track, not an individual staff on a shared track. Stock Play
from selection remains available for full-score transport.

### Integrated scrub acceptance

Use a main score with a two-staff piano and a second instrument. Put
different notes on each staff at adjacent onsets. Drag across several
bars with all-staff scrub; hear each finite attack, without moving the
playback position or score selection. In staff-only mode, start on the
upper piano staff, cross the lower one and return to the upper; only upper
notes should preview. Stop moving at one onset and confirm it does not
retrigger. Test a silent onset then a following note, leave the score and
return, and try tool toggle, Esc, mouse release and switching score/view
during a drag. Confirm native playback and the mixer are untouched:
while the score is playing, attempting to scrub should not start a preview
or stop the transport. Verify Ctrl/Space shortcuts remain as before.
