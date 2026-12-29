# Note entry and shortcuts

[User guide contents](README.md) · [Previous: Notation tools](notation-tools.md) · [Next: Metatools](metatools.md)

## Native note-input toolbar

The default note-input toolbar groups entry modes (including Re-pitch, with Input by duration hidden by default), note values, dots, rests and tuplets, accidentals, ties, cross-staff beaming and stem direction, and voices 1–4. These are standard MuseScore controls, not Reprise-specific buttons. Use the toolbar gear to show or hide individual controls, reorder them, and add or remove separators. Native slurs and articulation buttons are hidden by default but remain available there. Existing custom toolbar layouts are preserved. The toolbar layout does not change note-entry commands, shortcuts or tuplet behavior.

## Enter notes with Simple Entry or Speed Entry

With the **Finale 27** profile, score focus, and no active note-entry mode, press **Num+1-8** with Num Lock on from **Selection** or a supported Reprise score tool to arm **Simple Entry** with that duration. This does not insert a note or change written durations. With an eligible range selected, Simple Entry starts at its first eligible note or rest. If no safe starting point is available, the shortcut leaves the score unchanged. Conflicting personalized shortcuts keep their existing bindings.

The **Finale 27** shortcut profile adds contextual controls. It does not replace the ordinary MuseScore workflow or reproduce every Finale command. Open **Preferences > Shortcuts** to check the active profile. Keep the score focused when trying the examples; a text field, another tool or a dialog can have a different key map.

### Re-pitch and dragging notes

With the Finale profile and the corresponding Reprise preference enabled, click the desired pitch in the horizontal column of an existing entry, or drag an entry up or down, in Re-pitch mode. The native Re-pitch operation replaces the pitch content of the entry (an existing chord becomes a single note) without changing its duration. The notehead-only preview snaps horizontally to the printed notehead column that the click will change, disappears when no eligible entry can be captured, and shows ledger lines above or below the nearest visible staff. No note duration is highlighted in the toolbar. Click a printed notehead column or slightly beside it; the note's original duration remains unchanged. Empty positions and ineligible targets are not edited. A changed sounding pitch is auditioned once on release using the native sound-on-edit setting, never while hovering or when the sounding pitch is unchanged. Selecting a note duration on the native toolbar or pressing a numeric keypad duration key (1–8) in Re-pitch switches immediately to Simple Entry and prepares the chosen value without changing existing notes. Other keyboard and MIDI Re-pitch commands remain native. In Simple Entry, drag an existing notehead to move that note within its chord; a different prepared duration also requests the established duration edit. Click at another pitch in Simple Entry to build a chord as before. Use Undo to restore the edit. The two pointer behaviors can be disabled independently in Reprise Preferences.

### Simple Entry: select an entry or prepare the next one

Use the ordinary MuseScore note-input controls for Simple Entry. A key can prepare the duration for what you enter next without changing a note already on the page. Outside note input, the Simple navigation commands move the score selection without entering a note. Keep the number row and the numeric keypad separate.

| Physical key | Standard Finale 27 Simple Entry | Optional laptop layer |
| --- | --- | --- |
| Numeric keypad **1–8** with Num Lock on | Prepare 64th, 32nd, 16th, eighth, quarter, half, whole and double whole, respectively. | Use the number row for duration entry in the laptop workflow. |
| Top row **0–8** | Plain digits are not the standard duration row. In note input, **Ctrl+Alt+Shift+0–8** is the dedicated duration chord, from 128th to double whole. | Plain **0–8** prepare durations, from 128th to double whole. |
| **Num+9** | Fit a triplet into the selected note or rest's existing duration. Distinct from native **Ctrl+3**. | Check the active binding in **Shortcuts**; do not assume top-row and keypad behavior are identical. |
| **Num+0** or desktop row **0** | Enter a rest of the prepared duration at the caret. | Plain row **0** prepares a 128th; use Tab or the equivalent rest command to enter a rest. |
| Top-row **7** / **Shift+7** on an Italian keyboard | With a note selected, add a seventh above/below respectively. | Top-row digits are used by the laptop duration layer instead. |

**Add octaves to a selection.** Select a chord, several notes, or a passage on standard pitched staves. In **Selection** or **Simple Entry**, the standard Finale 27 profile uses top-row **8** for an octave above and **Shift+8** for an octave below. Top-row **7** and **Shift+7** add a seventh, including on the Italian keyboard. The laptop layer uses **F8** / **Shift+F8**. These are not keypad commands; custom shortcuts can take precedence.

One **Undo** removes the batch additions. Originals stay in place. A complete tie can be copied from any selected member of the tie, including a continuation. A chain is skipped if its destination pitch already exists or it cannot be copied intact. The batch command does not apply to selections containing unsupported notes, such as grace notes or notes on percussion, tablature or shared parts.

Turn on **Laptop keys for Finale 27 Simple Entry** in Reprise preferences if you want the laptop layer. This option does not change Speed Entry or assign a new MIDI device. If a number types a fret, you are in a tablature context, not the pitched-staff example above.

**Try it:** On a disposable treble staff, enter a quarter note. Leave note input, select that note and try **Num+9**. The triplet fits within the quarter-note span: the first subdivision retains the note, and the remaining space is filled with rests. Undo before trying it on the score you intend to keep.



**Change a written duration:** With the Finale profile, enable **Change the duration of a written note or chord by clicking its notehead** in Reprise preferences. In Simple Entry, choose a different duration and click directly on a written notehead. On a chord, click any printed head to change the duration of all its notes together. Shortening places rests immediately after the chord and keeps later notes at their original beats. For example, changing a dotted quarter to an eighth leaves a quarter note’s worth of rests before the next entry. A longer value can shorten or remove following entries in the same voice, following MuseScore’s native duration edit. Undo restores the original rhythm in one step. Clicking at a different pitch still uses normal insertion.

In **Simple Entry**, press the **keypad decimal** on a selected entry to add or remove a single dot on the written note, even if the input cursor has moved ahead or the toolbar shows a different duration. The normal MuseScore duration edit shortens or removes an overlapping next note in that voice. Press **Undo** to restore both. **Ctrl+keypad decimal** still changes the pending dot for the next entry. The Simple Entry main-keyboard period retains its existing behavior. In Speed Entry, pressing the main-keyboard period or keypad decimal repeatedly adds augmentation dots, up to three, only where the following unoccupied rests safely accommodate the longer value. A fourth press leaves the entry unchanged. Press the original duration key to remove all dots. This bounded native-duration implementation does not match the ten-dot limit in Finale and does not retime existing tuplets; select the native notation tools for complex cases.

Selecting an ordinary Reprise tool such as **Meter** while entering notes leaves note input and activates that tool. Now double-click a measure to edit it without entering another note.

### Speed Entry: use the cursor to choose where to write

Activate **Speed Entry** on the Reprise toolbar and click the entry position on a pitched staff. The click positions the cursor; it does not enter a note. In the computer-keyboard workflow, **A S D F G H J** select C through B in the diatonic pitch rows, with neighboring rows supplying adjacent registers. Use the keyboard's Caps Lock state as indicated by the tool. Then choose a duration. Check the first written pitch before continuing on a transposing staff.

| Speed Entry control | Result |
| --- | --- |
| **1–8** on the number row or keypad | 64th, 32nd, 16th, eighth, quarter, half, whole and double whole. |
| **Ctrl+Shift+1–7** on the number row | Enter an explicit rest of the corresponding duration in Speed Entry. |
| **Shift+Num+0** | Switch Speed Entry insert mode on or off. |
| **Ctrl+2-8** (row or keypad) | Prepare an ordinary tuplet, using the next duration as its subdivision. Start on an eligible plain rest. |
| **+** and **-**, or **Shift+S** and **Shift+F** | Raise or lower the note at the aligned crossbar by one half-step, within supported accidentals. |
| **Up** and **Down** | Move the active pitch crossbar by one staff step in computer-keyboard entry. Hold an arrow to keep moving; this does not write notes. |
| **Left** and **Right** | Move the insertion caret and selection together to the previous or next written entry in the same voice, including an adjacent eligible measure. No score edit or Undo step is created. |
| **Ctrl+9** on the number row | In computer-keyboard Speed Entry, align the pitch crossbar with a single written note to cycle its enharmonic spelling without changing its sounding pitch, duration or surrounding notes. This does not change **Num+9**. |
| **[** and **]** | Move to the adjacent measure. This is not a command to move just beyond the final entry while remaining in the same measure. |

The bounded Speed Entry tuplet workflow fills a simple group in voice 1 on an unlinked, pitched staff. It creates the group and its first entry in one Undo transaction, then writes into exact subdivision rests; a rest already present can be advanced without an extra Undo. Nested groups, mixed subdivisions, occupied spans, groups crossing a barline, and fixed-duration MIDI batches are refused or kept on native workflows. Use the native tuplet tools for those cases. A relative accidental edit preserves the written diatonic line; unsupported spellings or ambiguous pitches are refused. An edit that would displace existing material or pass a barline may be refused or require a confirmation. Read the indicated outcome before accepting; cancel if it is not what you intend. Use **Esc** to leave the tool and **Ctrl+Z** to undo.

![The Speed Entry cursor in a score.](images/02-speed-entry.png)

### Use held MIDI with Speed Entry

1. In native MuseScore preferences, choose the MIDI input device and check that ordinary MIDI input receives notes.
2. In Reprise preferences, enable **Use held MIDI notes to enter pitches** for Speed Entry.
3. Activate **Speed Entry**, position the cursor, hold a note or chord on the controller, and press the duration. Inspect the result in a short scratch score. Turn off the held-MIDI option when you want to practice the computer-keyboard workflow instead.

The device selection belongs to the normal app preferences; the Reprise setting controls how Speed Entry interprets held pitches. Do not rely on a software-only setup to verify physical MIDI hardware. If a key does not respond, check the device, the tool mode and score focus separately.

## Choose the right control before pressing a key

| Zone | What to identify | Typical failure |
| --- | --- | --- |
| Main number row | Standard or laptop Simple layer; context-sensitive modifiers | A 7 adds a seventh in the standard layer, not a duration. |
| Numeric keypad | Num Lock, active tool and whether tablature keypad input is enabled | The same digit may mean a duration, fret number, triplet command, or another native shortcut. |
| Modifier keys | Physical left Alt vs AltGr; score focus | AltGr is not the multiple-copy or Italian sharp modifier. |
| Existing score selection | Note, rest, chord, staff range, or no selection | A selected-entry command is not interchangeable with changing a pending value. |
| Playback and pointer | Transport stopped, valid score position and compatible sound | The absence of audio is not evidence that a score marking failed to insert. |

**Diagnostic flow:** No result? Close an editor or cancel the dialog → confirm the score has focus → select an eligible target → check which tool remains active → distinguish number row from keypad → compare against the native shortcut page and then the Reprise-specific table.

**Warning about defaults:** If you only need one tool or shortcut restored, use that specific preference. The program-wide Reprise factory reset is broader and takes effect at the next startup. Save and close scores first; ordinary layout and application controls not documented here follow the MuseScore handbook.
