# Practice and troubleshooting

[User guide contents](README.md) · [Previous: Import a Finale score](finale-import.md)

## Copy and play from the score

The Finale-style pointer gestures depend on the enabled Reprise plugin, the **Finale 27** shortcut profile and focus in the score. Exit text editing and other active entry modes before trying them. Use a copy of the score for the first exercise.

- Select a complete measure or a compatible partial range, then **Ctrl+click** the destination measure. The copy keeps the original beat positions. For example, a range on beats 2–3 still lands on beats 2–3 even if you click near beat 4. Click the destination measure and staff; no notehead is needed under the pointer. Multi-measure and multi-staff ranges can overlap their destination: the original passage is captured before replacing the destination. Native paste preserves existing destination voices where the corresponding source measure contains no entries in those voices. The passage must fit and follow native paste rules. Because copying may replace destination material, use a disposable score.
- **Ctrl+Shift+click** opens filtered copy for compatible source and destination measures. Select the marks you mean to transfer. This is the option to try when you want to keep the target pitches and rhythm.
- **Ctrl+left Alt+click** opens the multiple-copy options. Choose the number and direction with care. Right Alt/AltGr is not the same gesture.
- With playback stopped, hold **Space** and click a score position to start there, or hold **Shift+Space** for the clicked staff. Hold **Ctrl+Space** over a beat to hear its attacks and notes still held from earlier beats, including written tie continuations. No click is needed. Move the pointer horizontally to hear the score at your own pace. Hold **Ctrl+Shift+Space** to hear only the staff under the pointer. The Ctrl-based audition also works during note entry. With a sustaining instrument, the preview stops when you leave a valid note, move to a new onset, or release the shortcut. Ordinary playback is separate from this audition. In a score with several independent instruments, Ctrl+Space includes every eligible sounding instrument track; use Ctrl+Shift+Space to isolate the staff under the pointer. The preview respects the native mute and solo state and does not change mixer settings.

**Example:** Put different notes into two compatible measures. Add an articulation to the first, then use filtered copy to transfer the articulation to the second. Inspect the notes, then use Undo to confirm the copy was one operation. If the filter is unavailable for the selection, use standard MuseScore copy and paste rather than assuming any averted gesture made an edit.

## Troubleshooting

| Symptom | First check |
| --- | --- |
| The toolbar is missing. | Open a score in Notation, check the toolbar overflow, then check **Preferences > Reprise Notation > Tools** and whether the extension is enabled. |
| Double-click opens the wrong editor. | Return to **Selection**, activate the intended Reprise tool, and double-click the correct note, measure or marking. |
| **More** is empty or unavailable. | Check the group and current selection. A catalog action only changes the catalog; confirm in the picker to change a score. |
| A range edit is refused. | Select complete measures, avoid an unsupported mixed selection, and read the reason in the picker. Try a short region first. |
| A key or mouse shortcut does nothing. | Verify the active profile and score focus. Leave text editing or note entry, as appropriate, and retry. |
| MIDI notes do not enter. | Verify the input device in the normal app preferences and try ordinary note input before changing Reprise settings. |
| An imported score differs from Finale. | Keep the original, save a new score, and compare the notation, transposition, parts and playback. Use MusicXML as a fallback. |
| MuseScore reports that the score was saved in a newer version. | Keep the original .mscz. In Reprise, use **File > Export** to make a separate MusicXML (.musicxml or .mxl) copy. Open it in the target application and verify notes, parts and layout before editing or sharing; export a PDF as a layout reference. |

Reprise currently saves native format 5.00. MuseScore Studio 4.7.8 rejects this native format. A MusicXML round trip has been verified on a simple test score; complex layout and linked parts may require manual checks. The future 4.8 uses a different format in its current development code; native interoperability in either direction has not been validated. Avoid overwriting original scores when testing compatibility.

## Worked exercises and reference

These exercises use a disposable score. Save a copy before testing changes to rhythm, playback or transposition. **Select** means highlight an existing item or region; **activate** means press a tool button. The two are independent: for example, you can select two measures, activate Clef, then double-click the desired staff. An enabled **OK** applies the displayed operation; a catalog command in **More** only changes what is offered next time.

### Read the workspace before editing

1. Start with a two-staff score and at least four measures. Open **Notation**. Locate the native note-input bar and the separate Reprise toolbar.
2. Activate **Selection** before choosing a region. When a tool is active, its button remains highlighted. If the Reprise bar is hidden, check **Preferences > Reprise Notation > Tools** and its per-button list before concluding that a tool has been removed. The overflow can hide a button at small window widths.
3. Before testing any key combination, make sure focus is in the score and no score text, search bar, or picker is editing. Then verify **Finale 27** in native **Shortcuts**. Compare the same gesture with the plugin tool active and inactive if you suspect a collision.
4. Try **Cancel** after selecting a picker tile. Reopen the picker and check that the score did not change. Picker grid reordering is a separate preference operation.



### Clef, meter and key: exercise a boundary

**Clef.** Add notes in bass clef, then select a short region on that staff. Enable the selected-measure behavior for Clef and open its picker with the Clef tool. Choose treble clef. Check that the selected staff alone changed at the intended starting point and that the following passage has the expected clef. Try **More** to find an alternative: adding an item to the grid does not itself write a clef. To write it, choose it and use the explicit apply action. Compare the adjacent staff and undo.

**Meter.** Select two complete, ordinary 4/4 measures on a scratch score and open Meter. Try an exactly fitting replacement such as 2/4. Verify the total duration, measure boundaries and signature after the region. Use **More** to add a custom signature: if you create 7/4 it should appear as a meter tile, not as score text. Apply it only where the result makes rhythmic sense. A default signature can be moved out of the main grid; this is not the same as permanently deleting an individually created signature. For a pickup or a selection the tool refuses, use native Meter functions or simplify the region.

**Key.** Choose G major in a C-major passage without enabling transposition first. The signature changes; this is not a request to transpose pitches. Undo. Repeat with the transposition option only if you intend notes to change, then inspect pitches, key signatures, and the first measure after the region. Keep non-pitched staves out of the exercise when comparing pitches. Use native transposition for workflows outside the picker's supported scope.



### Smart Shape and catalogs: distinguish three kinds of drag

| Gesture | Where to do it | What changes |
| --- | --- | --- |
| Double-click, hold the second press, then drag | On the score, with a Smart Shape chosen | Creates the selected line if both endpoints are valid. |
| Drag a tile to a new slot | Within a reorderable picker grid | Changes its catalog order, not the score. |
| Drag between **More** and the main grid | In catalogs that expose placement editing | Changes where the tile is offered later. |

**Slur exercise.** Select Slur, point to the first note of a phrase, and keep the second click held while dragging to the last note. Release on that note. If no line is inserted, first verify the end point was eligible and you did not release the second click too soon. Try a short phrase on one staff. Once inserted, return to **Selection** and use MuseScore's ordinary line editing. Try an octave line separately instead of assuming it follows exactly the same attachment rules.

**Organize a catalog.** Open **More** in a group and move one item into the main grid; reopen the picker and locate it again. Right-click a main-grid tile to look for a move-to-More action. Not every catalog offers every operation: Repeats is not a user-reorderable favorites grid. Avoid interpreting the context menu as a way to delete a marking from the score.



### Articulations, expressions and tempo: choose the correct range

1. For a note-specific marking, select one note and open Articulations. Try an accent first, then a different kind of tile. A disabled tile is a restriction on the current selection, not a missing symbol.
2. Select a passage with several notes across two staves and try a common articulation such as staccato. Confirm its placement on notes and undo. For a fermata on silence, select the actual rest and apply the fermata. A staccato does not turn the rest into a note.
3. Select two measures across the two staves and apply **cantabile** under Expressions. Check for one staff-local direction at the first eligible onset of each staff, not one on every adjacent note. For discrete selections, compare selected staff/onset positions. Try **mf** the same way.
4. Use a separate blank score to try the initial tempo. Select the first empty measure, open Expressions, choose a quarter-note tempo and enter **96**. The first measure remains empty of notes; check the initial playback speed with a connected output. A score-wide tempo or Swing is not repeated independently for every staff.
5. For a correction, select an existing editable tempo before opening Expressions. Check whether a BPM field is offered. A relative metric modulation or restoration is a different kind of marking; do not overwrite it by guessing at an equivalent BPM.



### Repeats: write and verify the playback route

Build a four-measure test with recognizable notes in each measure. Set a start repeat before the phrase and an end repeat after it, then use first/second endings on separate destinations. For a **Custom ending**, choose the intended pass numbers; cancel to return to the Repeats picker or confirm to write the ending. Inspect printed brackets and pass labels before listening. For a jump, make sure the matching destination marker exists and playback starts before the jump. A wrong route can be a missing destination or the wrong ending span, not an audio fault.



### Keyboard reference: add to an entry, or prepare the next entry?

| Context | Key | Result and limit |
| --- | --- | --- |
| Selection, Finale 27 profile | **Num+1–8** | Start Simple Entry with the selected duration without writing a note. |
| Standard Simple Entry, note input | **Num+.** | Toggle a dot on the written entry. A longer value can trim overlapping notes in the same voice; Undo restores them. |
| Standard Simple Entry, note input | **Ctrl+Num+1–8** | Prepare a rest and its duration; this is not a Speed Entry shortcut. |
| Standard Simple Entry, note input | **Ctrl+Num+.** or **Shift+.** | Toggle a dot on the pending entry, not on earlier score material. |
| Simple Entry, note input | **Alt+R** | Toggle the pending rest state. |
| Simple Entry, eligible selected entry | **Alt+1–8** or **Alt+Num+1–8** | Try changing the selected entry's duration. Check that surrounding rhythm permits the change. |
| Simple Entry, selected note | **R** | Replace the selected chord with a rest in the applicable context. |
| Standard Simple Entry, Italian layout | Main keyboard left **Alt** and **+** | Prepare a sharp. Do not substitute **AltGr** or keypad addition. |
| Standard Simple Entry, eligible note on Italian layout | Main keyboard backslash | Change enharmonic spelling; verify the keyboard layout and mode if it is not recognized. |
| Simple Entry, laptop layer | **F2–F8**, or **Shift+F2–F9** | Add intervals above or below as appropriate; not the ordinary number-row controls. |
| Finale 27 profile | Numeric keypad divide | Tie to the next eligible note; distinct from the main keyboard slash. |
| Tablature with optional keypad layer enabled | Numeric keypad **0–9** | Enter a fret, not a duration; select the duration in the native note-input bar. |
| Tablature with optional extended-fret setting enabled | **Ctrl+Num+0–9** | Enter frets 10–19. The score must be in an applicable tablature context. |

**Accidental and duration exercise.** In a scratch treble staff, note the selected entry and where the pending caret sits. Prepare a sharp or a duration, then enter a note at the caret. Compare against selecting an existing entry and using the selected-entry operation. If the wrong thing changes, undo and identify the active tool and selected entry before retrying.



### Choose the right preferences page

| You want to… | Go to… | It does not change… |
| --- | --- | --- |
| Choose Finale 27 or change a native application binding | **Preferences > Shortcuts** | The plugin-specific Reprise shortcut table. |
| Change a Reprise-only shortcut | **Preferences > Reprise Notation > Keyboard > Reprise Shortcuts** | Native bindings in the active profile. Reprise wins only in its listed context while Finale 27 is active. |
| Assign a marking to a tool key | **Preferences > Reprise Notation > Keyboard > Configure Metatools** | The matching key assignment in the other marking tool. |
| Select a MIDI device | Native MIDI device preferences | Whether Speed Entry interprets held notes. |
| Show or hide a Reprise tool | **Preferences > Reprise Notation > Tools > Visible buttons** | Which shortcuts are assigned. |
| Hide duplicates in stock palettes | **Preferences > Reprise Notation > Appearance and files > Palettes** | Score elements and custom palettes. |

**Metatool exercise.** Open Configure Metatools and choose Articulations. Double-click an assigned row and choose a different assignment, then cancel. Reopen the section and confirm the old key is unchanged. Repeat and accept, then press **OK** in the main Preferences window; test on a short passage by holding the assigned key with the corresponding tool active and clicking the note. Test the same key with Expressions active and compare its independent assignment. If it does nothing, check whether assigned keys are enabled for that tool before editing the native profile.

**Configure Metatools** opens a separate dialog. The **Keyboard** preferences tab remains available when you close it.

### Diagnose pointer gestures without altering the source score

For copy tests, write different pitches in compatible measures, then select the complete source. First use filtered copy so you can verify that the destination notes did not change. Test direct copy on a different disposable measure. For playback, begin with normal playback and verify that the selected output and a sound are available. Stop the transport, then hold the modifier key and click a sustain-capable note. Scrub separately; do not judge staff audition from a single piano chord shared by two staves. If a gesture is declined, inspect score focus, active tool, selection bounds, and the Finale 27 profile instead of repeatedly clicking.

For native `.musx` opening and MusicXML fallback, see [Import a Finale score](finale-import.md).

## Report a crash or recurring problem

After restarting Reprise, open **Help > MuseScore > Save diagnostic files**. Confirm and save the ZIP file when prompted. It contains diagnostic logs from available sessions and may include plugin files, workspaces, keyboard and MIDI mappings, and audio-plugin information. Review the archive before sharing it; logs can contain local paths. Include the Reprise version, the steps immediately before the crash, and the approximate time it happened. Share a score only if you have permission to do so.

## Practice lab: learn the tools on one score

Create a scratch score called **Reprise Practice**. Use Piano to obtain two staves, 4/4, C major, and six measures. Keep measures 1 and 6 empty. In the upper staff, write four quarter notes C–D–E–F in measure 2 and G–F–E–D in measure 3; in the lower staff, write four quarter notes C–G–C–G in each of those two measures. Leave measures 4 and 5 available for experiments. Save a clean copy before lesson 1. This is a practice fixture, not a required score template.

### Lesson 1 · Selection, cursor and editing state

Click the second note of measure 2. A score selection highlights an existing entry; it does not choose the next insertion duration. Now activate **Speed Entry** and click elsewhere in measure 2. The entry frame/cursor should move without writing a pitch. Switch back to **Selection** or press **Esc** to leave the active mode; if a field is editing, Esc may first close the field or picker. The reliable check is visual: no extra note, no active entry frame when you return to ordinary editing.

**Undo checkpoint:** Moving a cursor does not require Undo. If a new note appeared, check which tool was active or which duration key was pressed. Do not undo a legitimate earlier edit just to remove a highlight.

### Lesson 2 · Two ways to use the same material

Open **Articulations** on the first upper-staff note of measure 2. Apply an accent, confirm, then undo. Select measures 2–3 across both staves and apply a supported common marking such as staccato. Inspect both staves before undoing. A chord-level articulation is not a request for a separate graphical mark on every notehead. Some specialized symbols require a single note.

Repeat with **cantabile** under **Expressions**. This time inspect the first eligible onset of each selected staff; there should not be a new direction on every adjacent pitch. With independently selected entries, expressions follow the distinct staff/onset positions. Select the whole-measure rest in measure 1 and try a fermata; the rest should remain a rest. Undo before trying the next lesson.

### Lesson 3 · Put playback intent in the score

Select the empty first measure. In **Expressions > Tempo**, choose a quarter-note unit and enter **96**. The first pitched note should still be in measure 2. Use normal playback from the beginning with a working output to verify that the pulse changes, then use Undo and compare. A quarter-note BPM and an eighth-note BPM are not interchangeable. On a populated multi-staff range, a tempo is inserted once, unlike a dynamic which targets each staff.

Use **Repeats** for a start repeat and an end repeat around measures 2–3. Play from the preceding measure and listen for the return. When testing endings, start with different pitch patterns in the two endings so the playback path is audible. For a custom ending, cancel the first time and confirm that no bracket was written. If a jump has the wrong outcome, check the destination marker separately; moving an ending bracket does not create that marker.

### Lesson 4 · Change meter without testing two variables at once

On a fresh copy, select both complete 4/4 measures 2 and 3. Try a bounded 2/4 edit with the relevant setting enabled. Four 2/4 measures occupy the same total length as two 4/4 measures; inspect the content and the first measure after the region before proceeding. Undo and compare against the original. Do not first add a pickup or a local meter: both make it harder to diagnose a refused rewrite.

Create a custom 7/4 signature through Meter and inspect its tile under **More**. Moving it to the main grid changes the picker; applying it is a separate operation. If custom notation does not fit the selected duration, cancel and use a suitably long passage or the native workflow. Standard signatures are not user-created entries to delete permanently.

### Lesson 5 · Program a Metatool and test its boundaries

1. In **Preferences > Reprise Notation > Keyboard > Configure Metatools**, switch to **Articulations**. With **Only assigned** visible, double-click an existing row; if you need an unused key, open the free-key assignment controls instead.
2. Choose a compatible target marking and cancel. Reopen the table to verify nothing changed.
3. Repeat, confirm the editor, press the main Preferences **OK**, then activate the corresponding tool. Hold the assigned key and click one eligible note in measure 2. The assignment should act here, not in unrelated score editing. Undo.
4. Switch to **Expressions** and inspect the same key. The two tables are independent. If the key remains unavailable, check the tool's assigned-key setting and the score focus; do not overwrite a native shortcut just to make a contextual assignment.
5. To return to the original bindings, use the Metatool defaults control and confirm. Restoring those assignments is not the same as restoring the Reprise Shortcuts table or the entire application.

### Lesson 6 · Migrate a Finale file with a comparison sheet

Keep the original Finale file and a duplicate. From Finale, make a MusicXML export if possible and keep it alongside the originals. If your Reprise edition exposes the native import option, enable it, open the duplicate, and save the result under a **new** Reprise filename. Reopen that copy. If the option is not available, continue with MusicXML rather than renaming the file extension. Treat both conversions as results to proofread, not as publication masters.

| Compare with the original | How to check | If it differs |
| --- | --- | --- |
| Measure count and opening attributes | Verify the opening clef, key and meter. Check changes at their real boundaries. | Confirm against the original rather than deleting repeated signs by hand first. |
| Voices, rests, tuplets and ties | Inspect a passage with independent voices and compare bar duration. | Try MusicXML and use the better result as the working copy. |
| Staff names, transposition and parts | Check written and concert pitches, instrument labels and the extracted parts. | Rename generic instruments and review part layout separately. |
| Markings and lyrics | Inspect a passage with detailed symbols, techniques or long lyric lines. | Restore absent material from the original; don't assume unavailable symbols converted. |
| Playback and page layout | Listen through a repeat, and compare the first and last pages of each part. | Treat jump routing and pagination as separate checks. |

**Warning:** A successful open does not certify playback, engraving fidelity, Microsoft Store packaging, or linked parts. Keep the original unchanged and check the edited copy separately.
