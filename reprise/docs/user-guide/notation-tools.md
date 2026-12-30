# Notation tools

[User guide contents](README.md) · [Previous: Quick start](quick-start.md) · [Next: Note entry and shortcuts](note-entry.md)

## Switch tools from Selection

With the **Finale 27** profile, double-click a notehead (including a note in a chord) to enter **Simple Entry** at that note without inserting anything. Double-click an existing articulation, expression or supported Smart Shape to select it and switch to its tool. On empty space inside a staff's measure or on a full-measure rest, double-click to select the clicked measure across all staves if there is no passage selected or the click is outside it. If you double-click within an existing partial passage selection, the selection expands to complete measures on the same staves. If a single measure is already selected in full, double-click it to select that measure across all staves. Clicking in the blank space outside the music clears the selection. With a selection in the score, **Shift+Home** or **Shift+End** extends it to the beginning or end of the score. Add **Ctrl** to target the system boundary instead.

In **Selection**, press **Enter** on one selected note or chord to open **Simple Entry** without inserting a note. With one supported marking selected, Enter switches to the corresponding tool as double-click does. Enter does not extend a passage selection. Text editing, note entry, other profiles and conflicting custom shortcuts keep their own Enter behavior. Turn off this activation and the double-click rules together in **Preferences > Reprise Notation > Editing and mouse** without disabling copy gestures.

## Change clef, meter or key

Choose the relevant tool, then double-click the score at the target. For a bounded edit, select all the complete measures you want first and enable the corresponding selected-measures option in **Preferences > Reprise Notation > Editing and mouse**. Verify the selection covers the full range before opening the picker. Changing a clef is a staff operation; meter and key signature changes apply under the normal score-wide notation rules, not as arbitrary local signatures.

| Tool | A useful first exercise | What to check |
| --- | --- | --- |
| **Clef** | On a cello staff, double-click the start of a passage and choose treble clef. | Only the intended staff changes. Use a valid single-staff range if the previous clef should return at its end. |
| **Meter** | On a disposable score, select two complete 4/4 measures and change the region to 2/4. | The duration must fit the new measures exactly. Read any warning rather than repeating **OK**. Pickups, local meter or existing changes can prevent a bounded rewrite. |
| **Key** | Change a passage from C major to G major. | A key-signature change is not by itself a transposition. Turn on the transposition option only when pitches should change as well; check the first measure after a bounded edit. |

**If the score has linked parts:** Some Reprise changes, such as a bounded key change, filtered passage copy or a custom repeat ending, can be unavailable even in the full score. The tool refuses the change rather than risk changing the wrong region or leaving the part inconsistent. Use the equivalent native workflow for those cases and verify the full score and affected parts.

In **Clef** or **Meter**, use **More** for additional entries. **Add to grid** changes the picker; using a choice changes the score. **Create time signature** lets you define a meter by numerator and denominator. Common time and cut time are notation choices, not just alternate labels for numbered meters.

A picker can refuse a range if it cannot apply the change safely. An instrument change elsewhere in the score does not by itself block a key-signature change or transposition. The key picker keeps the selected staff range and reports a partial staff selection before transposing. For a clicked note or rest, the transposition applies to all pitched staves from that measure until the next key change or score end; the dialog displays this scope. An instrument change at the exclusive end is supported for transposition if an ordinary key signature is already present there, so no restoration write is needed. A silent staff with an independent key signature retains that signature unchanged; independently keyed sounding staves remain unsupported. The picker can still refuse an interior instrument change or a restoration that would affect a later instrument-derived key signature. For a whole-score rewrite or an unusual local signature, use the standard MuseScore tools described in the handbook. Work on a copy when experimenting with a long passage.

![Choosing a clef.](images/07-clef.png)

![Choosing a time signature.](images/08-meter.png)

![Choosing a key signature.](images/09-key.png)

## Draw a Smart Shape

With the **Finale 27** profile, **S** is the slur MetaTool when **Smart Shape** is active; it does not create a slur from **Selection**. Hold S in Smart Shape and draw the slur from its starting note to its ending note. The native MuseScore shortcut profile keeps its own S binding.

1. Select **Smart Shape** and choose a line or shape in the panel.
2. Double-click at the start, **keeping the second press held**. With filtered selection enabled, a double-click directly on an existing Smart Shape does not draw another shape. To draw from a nearby note, aim at the note rather than the existing shape. To adjust a shape, select it and use its native editing handles.
3. Drag to the end and release. A valid gesture creates an editable score element.
4. Return to **Selection** to adjust the line using normal MuseScore editing. **Ctrl+Z** removes the insertion when you need to try again.

**Example:** Choose a slur in the panel and draw from the first to the last note of a phrase. Try a short phrase first so both endpoints are easy to see. Use a hairpin, octave line or pedal line when that is the notation you intend; not every line has the same anchoring requirements.

**Favorites** brings frequent choices to the top. Group headers open and close their sections; **More** opens an additional grid without replacing the main panel. Click any shape in **More** to arm it directly. Adding it to Favorites is optional. Changing the catalog or dismissing **More** is not a score edit.

![Smart Shape tools alongside the score.](images/03-smart-shape.png)

## Add articulations and expressions

**Articulations** covers notation such as accents, staccato, ornaments, fingering and arpeggios. Activate it and double-click the note or eligible selection. Choose the marking, then confirm. Eligible marks can be applied to a selection of notes or chords, including arpeggios, single-chord tremolos, fingerings and jazz chord lines. Arpeggios and single-chord tremolos apply once per chord. A fermata can be placed on a rest; select the rest itself if you want to mark only that entry.

**Pointer cue.** A small plus beside the arrow marks an eligible note or rest for adding a marking. With Articulations, this cue follows the single-click preference and appears on unmarked entries; Expressions still uses a double-click. It does not replace the native cursor on existing markings.

**After a bulk insertion.** Articulations and Expressions select all and only the newly inserted markings. The notes and any pre-existing signs are not selected. If there are no new markings, the command does not create a new selection.

**Select and remove markings.** With **Articulations**, **Expressions** or **Smart Shape** active, click an empty spot inside a measure to select that tool's markings, or drag a box around them with the left button, with or without Shift. Only the matching signs are highlighted, with accent-colored corners and a translucent background. Press **Delete** to remove those signs without deleting notes, rests or ties. With **Articulations**, click an unmarked entry to open the picker, or drag around several entries. If the box contains articulations, those signs take precedence. Hold a configured MetaTool key (for example **S** for staccato) while dragging to apply it directly instead. Shift-click compatible markings to add them to the selection, without selecting nearby notes. With **Expressions**, an unmodified box around entries opens the picker if it does not enclose existing markings. A held MetaTool adds a staff-local marking once per affected staff; Shift keeps the gesture in selection mode. With **Smart Shape**, hold the assigned key and drag on the second click to create the shape, or double-click the first of two consecutive notes with Slur selected. In the editable score, you can also right-drag to make an ordinary score selection, right-click for the context menu or middle-drag to pan. Change these options under **Score editing and mouse gestures**.
**Linked parts.** Filtered marking selection works in both the full score and individual linked parts. The selection applies to the active score view. Mark edits use the native score-and-part synchronization rules; the restrictions on bounded structural changes above still apply.

**Example:** Select one note, open **Articulations**, and choose **Accent**. Then try staccato on a short selected range. A gray tile indicates a marking that cannot be used with the current selection. Use **Show groups** to control which groups appear and **More** within a group for the extra symbols.

**Expressions** includes dynamics, text directions, tempo and playback markings. Open it on a note, rest or selected passage. In a continuous selection, staff directions and dynamics are placed at the first eligible onset of each staff. Tempo and Swing are applied once at the first eligible onset. For individually selected entries, staff directions follow distinct staff/onset positions. Try a tempo on the first empty measure before writing notes. The expression groups start open in a fresh profile and remember your folds. Articulation groups also remember their folds. All written tempo choices are on the main Tempo grid; its **More** contains Swing and Straight only. Choose **rall.**, **rit.** or similar agogic indications for text without a line or an automatic playback change.

- Choose **mf** or **sfz** for a dynamic; choose **cantabile** for a written expression.
- For an absolute tempo, choose a unit and enter **Playback tempo (BPM)**. A quarter-note setting of 96 means 96 quarter notes per minute. Relative metric-modulation presets and tempo restorations are not absolute BPM settings.
- **Swing** and **Straight** change rhythmic playback, rather than inserting decorative text. Playing techniques such as distortion, overdrive and jazz tone are real playback markings; what you hear also depends on the selected sound.

![The Articulations picker.](images/04-articulations.png)

![The Expressions picker.](images/05-expressions.png)

## Write repeats and endings

1. Activate **Repeats** and double-click the intended measure or repeat element.
2. Choose a repeat barline, ending, marker or jump.
3. Confirm the change, then start playback before the passage to check the route.

**Example:** Put a start repeat at the beginning of a two-measure phrase and an end repeat after its last measure. To notate different first and second passes, mark the ending ranges and use the endings controls. **Custom ending** opens a separate dialog for the pass numbers and ending shape. Canceling the custom dialog returns you to the picker without applying an ending. A jump and its destination are separate marks; make sure both exist.

If you enable **Show Repeats commands in the context menu** under Reprise preferences, right-click a measure with **Repeats** active to reach the quick menu.

![The Repeats picker.](images/06-repeats.png)

## Smart Shape: choose, draw and organize

**Purpose.** Smart Shape inserts an editable span between two score positions, using a chooser and a draw gesture. Reprise supplies the gesture, catalog organization and contextual overrides. See the [Finale Smart Shape Tool reference](https://usermanuals.finalemusic.com/FinaleWin/Content/Finale/tool-smart-shape.htm) for the original workflow and [MuseScore palette use](https://handbook.musescore.org/en_gb/basics/using-the-palettes) for native palette operations. Reprise does not reproduce every Finale shape or editing rule.

**Open and target.** Activate **Smart Shape** on the Reprise toolbar. The dock has **Favorites**, collapsible groups and group-specific **More** where additional items exist. Choose the shape and identify the first and later eligible musical positions. A shape drawn left-to-right in time uses one staff. A later system does not justify switching staff or voice: start with a single system, and attempt a system crossing only if both endpoints are visible, on the same permitted staff, and the end preview is valid. Do not rely on automatic scrolling; if you cannot target both ends reliably, zoom out or use native editing.

| Anchor family | Included catalog families | What to aim at |
| --- | --- | --- |
| Exact pitched-note endpoints | Straight and wavy glissando | Two notes at different times on the same staff and track/voice. A rest, empty position, other voice or reversed time fails the gesture. |
| Same-staff timed endpoints | Slur; crescendo/diminuendo wedges and textual lines; 8va/8vb, 15ma/15mb, 22ma/22mb; trills and prall variants; pedal forms; guitar vibrato and sawtooth variations; let ring, palm mute and barré; staff/system/plain/arrow lines; tempo gradual-change family | Aim at later note or eligible rest positions on the same staff. The creation routine can impose a narrower rule for a particular symbol: a preview is a targeting aid, not proof that the score changed. Use pitched endpoints for the slur exercise. |

Choose **Glissando** (straight line) or **Wavy glissando** to insert the requested line form between the two notes; the score's default glissando style does not replace your explicit choice. For a graphical direction without a second note (for example a Mark Tree sweep), use a native glissando-direction symbol or a diagonal line instead.

The full catalog has 46 choices, including the tempo gradual changes (accelerando, allargando, rallentando, ritardando, calando, lentando, morendo, precipitando, smorzando, sostenuto and stringendo). Some symbols are shown in more than one group. Their organization can differ by group; it is not a single globally sorted palette.

### Gesture, frame by frame

| Stage | What your hand does | What to observe |
| --- | --- | --- |
| 1 · Arm | Activate Smart Shape and pick a tile. | Tool and selected shape are highlighted. |
| 2 · Anchor | At the first position, click once and release; click the same position again and **keep the second press down**. | The second press claims the start; there is no committed score object. |
| 3 · Draw | Keep holding the mouse button and drag toward a later position. | Near an eligible endpoint the preview can snap. For a slur you may see an unsnapped preview during the drag. |
| 4 · Commit | Release over the intended endpoint after an actual drag. | The preview disappears. Confirm the new score element is visible. |

**Gesture diagram (not a screenshot):** Start note → click / release → press again and hold → drag across the phrase → later note → release. A tap without enough movement, release over silence with no eligible anchor, backwards time, or a different staff may yield **no edit**. If the tool is in the wrong state, release safely and return to **Selection** or **Esc**. Undo only once a committed insertion is actually present.

**Worked slur.** Put four eighth notes on one staff. With Slur chosen, double-click the first note and keep the second press held. Drag to the fourth note and release over its head. Inspect both ends. Undo should remove the one slur, leaving notes untouched. Retry toward the second staff and verify no committed span. If both attempts behave alike, check the active tool and whether the mouse was released after the second click.

**Worked hairpin.** In a four-quarter-note phrase choose the crescendo **wedge**, not textual crescendo. Use the same gesture from beat 1 to beat 4. Confirm the shape is a widening wedge, not the written word. Undo and repeat with diminuendo to compare direction. To check a cross-system phrase, first ensure the two systems and both anchors are visible, then use a pitched position on the same staff on the next system; inspect the committed result before treating the operation as successful.

### Favorites, More and held overrides

1. Use **Show groups** to decide which group sections you see. This does not hide score objects or modify native palettes.
2. Open **More** on a group. Use supported context actions or drag between the primary grid and More to move a tile. Drag within the grid to reorder it. A moving tile and insertion preview belong to the catalog, not the score.
3. **Favorites** is separate from the thematic grids. Add a frequently used shape through the offered favorite action, reorder it there, and reopen to check the result. Removing it from Favorites does not remove its catalog entry or a placed line.
4. To temporarily override the selected tile, hold one of the Smart Shape keys while making the gesture: **1** 15ma, **8** 8va, **S** slur, **P** pedal, **T** trill, **A** accelerando, **R** ritardando, **I** textual diminuendo, **J** textual crescendo, **M** palm mute, **L** plain line. Use the main keyboard, not keypad digits. The choice is fixed at the second press; letting go of the letter during the drag does not change it. This does not change Favorites or the tile remembered for the next ordinary gesture.

## Tool-by-tool operating reference

Each chapter starts with a target, then gives a score edit and a way to verify it. Use [MuseScore note and rest entry](https://handbook.musescore.org/en_gb/basics/entering-notes-and-rests) for native note input or editing outside the Reprise scope.

### Selection: return to ordinary editing

**Target and control.** In Notation, use **Selection** to leave an active Reprise tool and clear the current selection. With **Finale 27** active and the editable score focused, the default **Ctrl+Shift+A** shortcut runs the same action. An explicit native assignment for that chord takes precedence. The shortcut does not interrupt a text editor, dialog or active drag. The toolbar button remains checked during ordinary selection, even with score objects selected, and clears its checked state when note entry or a Reprise tool is active. It does not arm a separate editing tool. It is the safe starting point before a different gesture.

**Try it.** Activate Speed Entry, click inside a measure to show the cursor, then press **Selection**. Check that the cursor/entry overlay is gone and the notes are unchanged. Select a note again with an ordinary click. The subsequent highlight is native selection, not the old Speed Entry caret.

**Recovery.** Close a picker or text-editing field first if it owns focus, then return to Selection. Esc usually steps out of the active interaction; do not assume one press clears all levels. Changing selection is not a score edit and does not need Undo. If left-button rectangle selection is enabled, start a rectangle inside the title frame or in open score space. This selects instead of resizing. To resize the frame intentionally, drag its visible resize handle.

### Clef: one staff, not every staff

**Target and control.** Activate **Clef**, then double-click the desired staff/position. Use its main grid or **More**. Apply the chosen clef with the picker confirmation or **Use clef** where offered. Reorganizing a tile does not touch the score.

**Try it.** On a bass-clef staff with music, choose treble clef at the start of a passage. Inspect the adjacent staff and confirm it is unchanged. For a bounded test, enable **Use the selected measures for clef changes**, select complete measures on a compatible single staff and open Clef within the selection. Inspect the start and the boundary after the region before moving on.

**Recovery.** Cancel closes without writing. If the range is declined, reduce it to one compatible staff or apply a clef at a single intended position. Undo the applied clef before trying a different mode. Percussion, tablature and other staff types can have different allowed clefs.

### Meter: choose a signature, create one, or use a bounded range

**Target and controls.** Activate **Meter** and double-click the intended measure. Choose an existing tile or open **More**. A numbered fraction, common-time C and cut-time sign are distinct appearances. **Create time signature** creates a catalog choice, not a written signature. Set numerator and denominator, find the resulting tile under **More**, then move it to the main grid or apply it. Use the context menu to remove a user-created meter; built-ins are not custom entries to delete permanently.

**Try it.** On a copy with two selected complete 4/4 bars, choose 2/4. Verify that every original duration still fits the new bars and that the following measure has its proper signature. Undo. Create 7/4 separately, check the tile, and try it at a compatible target rather than asserting it fits the previous region.

**Recovery.** A pickup, local meter or incompatible boundary may prevent a bounded rewrite. Abort the operation rather than forcing it, and use the native workflow if the case is outside Reprise's validated range. A failed validation should not require Undo. Inspect written and playback bar boundaries after a successful operation.

### Key: compare key-signature changes and pitch changes

**Target and controls.** Activate **Key** and double-click the target measure. Select a major/minor signature or atonal choice as appropriate. The optional **Transpose notes to the selected key (closest interval)** changes pitch on eligible music; leave it off for a signature-only edit. The explanation is relevant even when the box is unchecked. See the preferences reference for cancellation naturals and double barlines.

**Try it.** Write C–D–E–F in a measure, change to G major with the transpose option off, and inspect the pitches and new signature. Undo. Repeat with transpose on and compare the pitch change separately. For a bounded range, also inspect the first unchanged measure after the region. Avoid relying on written pitch alone on a transposing staff.

**Recovery.** Disable the transpose option if the intention was a signature edit only. On a selection that does not meet the transposition conditions, use the standard MuseScore transposition controls. The edit is not meant to transpose percussion; try a normal pitched score for the exercise.

### Speed Entry: use the cursor and decide who supplies pitch

**Open and target.** Activate **Speed Entry** and click an eligible position on a pitched staff. The click positions the cursor without writing. Before typing, choose the PC or held-MIDI workflow. The [Finale Speedy Entry topic](https://usermanuals.finalemusic.com/FinaleWin/Content/Finale/Speedy_Entry.htm) describes the source inspiration; use the Reprise tables here for the actual bindings.

**PC exercise.** Turn off the held-MIDI pitch option for a PC-only test. Click an empty measure, use the diatonic pitch rows with the cursor, and press 5 for a quarter note. Repeat with 4 for an eighth. Check the first written pitch and duration before entering the rest of the passage. Click another position and verify no note is entered by the click. Compare keypad 5 and physical row 5 in this tool, then leave Speed Entry and compare the behavior in Simple Entry.

**MIDI exercise.** First confirm native MIDI device input in ordinary note entry. With **Use held MIDI notes to enter pitches** on, hold two ordinary chord pitches and issue a duration. When trying fixed duration, check the specific armed state before striking notes. Unsupported overflow, occupied destinations or mode changes may cancel a write or request confirmation. Do not equate MIDI input, MIDI playback and a good sound font.

**Recovery.** Read any proposed overflow or insertion outcome before accepting. A canceled or declined edit should leave the notes unchanged. Use Undo after a committed rhythmic edit, or Esc to leave the tool. A physical MIDI test on the reader's system is still needed; the guide is not a claim about all devices.

### Articulations: pick one mark and select the intended rhythmic entries

**Open and target.** Activate **Articulations**, open the picker on the intended note, rest where compatible, or supported selection. Use the main groups, Favorites and **More**; **Show groups** controls visibility. Range selection is suitable for common articulations, ornaments and fermatas. Some special marks require a single note. A disabled symbol is not a missing MuseScore command.

**Try it.** Add accents to a short highlighted phrase, then undo. Select a single whole-measure rest and insert a fermata. Confirm a fermata over the rest and no added pitch. Reopen the picker and check that staccato is not a way to turn that rest into a note.

**Recovery.** Check tool, target type and range before changing your catalog. Cancel before applying if the wrong tile is chosen. After applying, use Undo and confirm all intended range marks disappear together. For native symbol use beyond this picker, see [Using the palettes](https://handbook.musescore.org/en_gb/basics/using-the-palettes).

### Expressions: distinguish per-staff directions from score-wide time

**Open and target.** Activate **Expressions**, then open the picker on a note, rest or supported range. Categories are Dynamics, Text indications and Tempo; start with the tile and label you intend. Confirm a preset to insert the chosen marking rather than entering a blank native text editor. **More** has additional choices; use **Show groups** for catalog visibility only.

**Try it.** Select two complete measures across two staves and choose mf or cantabile. Inspect the first eligible onset on each selected staff; do not expect an identical copy on every adjacent entry. Undo. On an empty first measure choose a quarter-note absolute tempo, enter 96 BPM and confirm; the measure remains empty of pitches. With a supported selected existing tempo, reopen the picker to see whether its BPM is editable. Do not substitute an absolute BPM for a metric modulation or restoration.

**Recovery.** If the selection is stale, close and reopen on a current eligible score target. Upper and lower staves can have staff-local directions, but tempo and Swing apply once globally over a selected range. A repeated matching batch insertion should not multiply the same mark. Timing and sound depend on the playback setup.

### Repeats and Volta: build a route, not just a symbol

**Open and target.** Activate **Repeats** and double-click the intended measure or eligible existing repeat/ending item. Use the appropriate group of repeat barlines, endings, markers or jumps. With the context preference on, right-click an eligible measure while Repeats is active to find quick commands. A selected group of measures for an ending is not interchangeable with selecting one note.

**Try it.** Build a short phrase with a start and end repeat. Add first and second endings to the intended passages. Pick **Custom ending**, enter the pass numbers shown in its separate dialog and cancel the first time to verify you return without writing. Reopen, confirm, then check the bracket, hook and passes. Start playback before the beginning so you hear each route. If a jump is included, inspect its destination separately.

**Recovery.** If a range is invalid, shorten it and inspect any existing ending that overlaps. Undo a committed ending or barline edit before retrying. Do not infer the number of playback passes from a decorative visual alone.

### Copy, point playback and scrub: eligible score gestures only

**Entry point.** These are contextual score gestures, not additional palette buttons. Use an enabled Reprise plugin and the **Finale 27** profile, with focus in the score and no competing edit. Use [MuseScore copy and paste](https://handbook.musescore.org/basics/copy-and-paste) for ordinary selections and workflows not covered here.

**Copy exercise.** Select a complete source measure in a disposable score. Give the candidate destination different pitches and rhythms. **Ctrl+Shift+click** to open filtered copy where compatible and choose the marks instead of pasting all material. Check the destination notes before and after. Undo the one operation. Use **Ctrl+click** for direct native passage copy: click the desired measure and staff. The paste preserves the source beat offset even when you click away from a note. The destination may overlap the selected source; the original material is copied before the destination is replaced. Native paste preserves existing destination voices where the corresponding source measure contains no entries in those voices. With **Copy a partial range with Ctrl-click** off, both ends must align to measure boundaries. Use **Ctrl+left Alt+click** to review the multiple-copy options; AltGr is not the same modifier.

**Playback exercise.** First verify normal playback and output. Stop playback. Hold **Space** and click the desired audible starting point, or **Shift+Space** for the clicked staff. Hold **Ctrl+Space** over the score to audition the notes under the pointer. Hold **Ctrl+Shift+Space** to hear only the staff under the pointer. Both shortcuts also work during Simple Entry and Speed Entry without leaving note input or moving the entry cursor. On instruments that sustain, the preview continues until you release the shortcut, leave a valid onset, or move to another onset. The outgoing preview stops before the next one starts. Try the gestures independently. For a multitrack check, use an existing score with at least three independent instrument tracks. Ctrl+Space should audition all eligible sounding tracks, including notes still sounding from earlier beats; Ctrl+Shift+Space auditions the staff under the pointer. Native mute and solo still apply. Compare the preview with ordinary playback without changing the mixer.

**Recovery.** A declined gesture is safer than an ambiguous write. Check selection compatibility, click location, physical modifier and profile; use the native workflow when needed. Playback gestures do not write notes and do not need Undo.

### Help, reset and import: keep the original score and profile safe

**Help.** Use **Help > About Reprise Notation** to check the running build and the **Info** entry under **Extensions** for plugin details. Check the source links in this guide for unchanged MuseScore workflows. Hiding a toolbar button is not a way to disable the installed plugin.

**Reset.** Use the dedicated Reprise factory-settings command only when you want the broader Reprise reset at the next startup; it is not the native MuseScore reset. Close or save all scores first, read the confirmation, and cancel a pending reset from the command before restarting if it was a mistake. For one shortcut, palette or assignment, start with the narrower preference instead.

**Migration exercise.** Keep the original .musx. Enable native opening only if that candidate provides the experimental option, open a copy, and save the converted score to a new Reprise file. Close and reopen the saved copy, then use the comparison checklist in the practice lab. No Reprise operation writes the edits back into the Finale original. File format conversion and layout fidelity are separate. If the reader says no or you cannot accept differences, use [MuseScore's MusicXML workflow](https://handbook.musescore.org/en_gb/file-management/working-with-musicxml-files), compare both outcomes, and keep the original.

**Archive routine.** Preserve three separate files when practical: the untouched Finale original, its MusicXML export, and the edited Reprise score. Use clear filenames that identify the conversion method. Keep the original and the exported parts together until you have checked transposition, repeats, lyrics, linked parts and pagination. On piano scores, check that the imported brace, instrument name and both staves match your source. Check the last barline and last-system spacing before exporting. A visual comparison does not establish playback fidelity.
