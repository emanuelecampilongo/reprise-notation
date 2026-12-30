# Preferences

[User guide contents](README.md) · [Previous: Metatools](metatools.md) · [Next: Import a Finale score](finale-import.md)

## Customize Reprise

Open **Edit > Preferences > Reprise Notation**. The four tabs stay at the top. An orange underline marks the active tab; the heading below names the page you are viewing. Choosing another tab replaces the whole page beneath the line, not just one group. **Tools** is the first page. All four tabs share the same Preferences draft: switch freely, then use **OK** to save or **Cancel** to discard changes in the main dialog. If the sidebar entry is absent, check the plugin under **Extensions**.

![The Tools tab in Reprise preferences.](images/12-preferences-tools.png)

| Tab | What you can change |
| --- | --- |
| **Tools** | Reprise toolbar and its visible buttons, Speed Entry, and the Repeats context menu. |
| **Keyboard** | Finale 27 laptop and tablature options, the link to native Shortcuts, and separate dialogs for **Reprise Shortcuts** and **Configure Metatools**. |
| **Editing and mouse** | Selection and navigation, entry and editing, copy and playback gestures, and options for clef, meter and key changes. |
| **Appearance and files** | Score display colors, built-in palettes and individual symbols, Finale import and the Windows desktop shortcut when available. |

| Setting | Scope |
| --- | --- |
| **Show the Reprise toolbar / Visible buttons** | Hide the entire Reprise bar or select its buttons. Hiding the bar keeps individual visibility choices. Assigned shortcuts are not changed. |
| **Speed Entry / Use held MIDI notes to enter pitches** | Changes the Speed Entry pitch workflow, not the global MIDI device setup. |
| **Score changes** | Set when clef, meter and key tools use a selected range instead of the clicked measure. |
| **Palettes** | Hide an entire built-in palette or certain duplicate symbols without changing score contents or custom palettes. |
| **Repeats** | Enable the quick Repeats context menu. |

**Help > Restore Reprise Notation to factory settings** schedules Reprise defaults for the next startup. You can cancel the schedule from that command before restarting. The Reprise reset can restore the Welcome screen, layout and Reprise tool settings; it does not delete scores or custom palette files. This is separate from the native MuseScore reset. Close or save all scores before restarting.

## Reprise preferences: complete option reference

Open **Edit > Preferences > Reprise Notation** in the English Windows build. Use [MuseScore Preferences](https://handbook.musescore.org/customization/preferences) for audio/MIDI devices, themes, and native application options. Use [MuseScore keyboard shortcuts](https://handbook.musescore.org/customization/keyboard-shortcuts) for native assignments. Those are different from the three Reprise layers below: the selectable **Finale 27** profile in native Shortcuts, the **Reprise Shortcuts** table for additional context-specific commands, and **Configure Metatools** for held-key gestures in an active notation tool.

**Apply or cancel:** Accepting an inner row editor updates the Preferences draft. Closing an assignment dialog returns to the **Keyboard** tab; it does not save to disk. Press the main Preferences **OK** to save the draft, or cancel the main window to discard it. **Create desktop shortcut** is a separate Windows action rather than a staged setting.

Defaults below describe an unmodified candidate profile when the source provides a default; your existing saved choices take precedence. An optional row can be unavailable if its component is not installed. An inactive button or hidden catalog is not proof that settings have been deleted.

### Tools

| Control | Default or availability | On versus off or example | What it does not do |
| --- | --- | --- | --- |
| **Show the Reprise toolbar** | On | Hide the whole bar for ordinary editing and turn it back on later. Its per-button choices survive. | Native toolbars, assigned shortcuts, tool preferences. |
| **Visible buttons: Selection, Clef, Meter, Key, Speed Entry, Smart Shape, Articulations, Expressions, Repeats** | Listed buttons shown unless a saved Hide override applies | Uncheck **Speed Entry** if you do not use it, or recheck **Smart Shape** to restore its button; the same switch works independently for each named tool. If the bar is globally hidden, a checked button still cannot appear. | Assignment tables and native equivalents; hiding is not disabling or uninstalling a feature. |
| **Use held MIDI notes to enter pitches** | On by default; Speed Entry with compatible MIDI input | On: hold pitches on the MIDI keyboard, then choose length. Off: use the PC keyboard and cursor workflow. If no compatible input is connected, the candidate can use the computer keyboard. | Device selection, driver, playback output or other entry modes. |
| **Show Repeats commands in the context menu** | On | With Repeats active, right-click an eligible measure to see the quick menu; off removes those Reprise shortcuts from that menu. | The Repeats picker and unrelated native right-click commands. |

In **Speed Entry**, **Navigate between measures**, **Clicks move only the cursor**, and **Show the Speed Entry pitch cursor** are also independent. Close and reactivate Speed Entry if changing its mouse or cursor presentation while the tool is active. The MIDI pitch option is separate.

### Keyboard

| Control | Default and where active | On versus off or expected result | What it leaves alone |
| --- | --- | --- | --- |
| **Go to Shortcuts** | Navigation button when the native route is available | Opens native Shortcuts; select a profile there if desired. Clicking this button does not activate Finale 27. | Native profile until explicitly selected; Reprise bindings. |
| **Laptop keys for Finale 27 Simple Entry** | Off; Finale 27 Simple Entry | On: use physical number row 0–8 for durations and the laptop interval keys. Off: retain the standard contextual row and keypad layout. Try a plain 4 with the option on and verify eighth-note duration. | Numeric keypad behavior and Speed Entry. |
| **Finale 27 tablature: Ctrl + keypad for frets 10–19** | Off; supported tablature entry | On: Ctrl plus keypad digit maps to that digit plus ten; Ctrl+Num+2 is fret 12. Off: no Reprise extended-fret capture. | Standard pitched staves and the duration in the note-input toolbar. |
| **Finale 27 tablature: use the keypad for frets 0–9** | Off; applicable TAB context | On: Num+4 enters fret 4. Choose length with native note-input controls. Off: do not expect that Reprise numeric fret mapping. | The top-row pitched-staff map or the separate extended-fret option. |
| **Reprise Shortcuts** | Separate dialog in **Keyboard**, when capture/lookup actions are available | Open the table, check the row's listed context, open its sequence editor and enter the desired shortcut. Read reported conflicts before accepting. A native multi-key sequence starting with the same chord keeps precedence. | The native profile stored in MuseScore and the Metatool assignment tables. |
| **Restore default shortcuts** | Action in the Reprise Shortcuts dialog | Removes Reprise customization to recover its defaults. Use this instead of a whole-app reset for a misplaced Reprise binding. | Native assignments and Metatool maps. |

**Shortcut arbitration.** Reprise shortcuts can take precedence over identical native keys while the Finale 27 profile and the listed Reprise context are active. An identical key outside that context can still invoke its native command. Keep labels and physical keys separate: the main keyboard slash is not keypad divide, and left Alt is not AltGr. When reporting a collision, include the active tool, profile, selection, Windows layout and physical key.

#### Configure Metatools

| Control | Effect | Scope and example |
| --- | --- | --- |
| **Configure Metatools** | Opens the assignment dialog from **Keyboard** | Choose one of five tool contexts. Closing the dialog does not clear a key. |
| **Tool** | Selects Articulations, Expressions, Clef, Time signature or Key signature | The same key can be assigned independently in two contexts. |
| **Only assigned** | Filters the displayed rows; the measure editor starts with it checked | Turn it off to find a key with no current assignment. This does not disable or remove any assignment. |
| **Use assigned keys in this tool** | On unless explicitly paused in that context | Off stops that tool's held-key gesture without deleting its map or hiding its toolbar button. Turn it back on to reuse the same bindings. |
| **Show Articulation/Expression Metatools in the toolbar**, where exposed | Controls those buttons, not key maps | Use visibility controls if you want less toolbar clutter; use **Use assigned keys** to pause a gesture. |
| **Restore Metatool defaults / Restore default Metatools** | Restores assignments (current editor or integrated reset, as shown) | Close or finish an active row editor first if reset is disabled. A reset is not the same as toggling the current tool on and does not replace the MuseScore shortcut profile. |

### Editing and mouse

Open **Preferences > Reprise Notation > Editing and mouse**. Expand **Selection and navigation**, **Entry and editing**, or **Copy and playback** to show the individual controls. The groups start closed. Click the heading or focus it and press **Enter** or **Space**. Opening or closing a group does not change any options. They are on by default; switching one off does not reset your shortcuts or other preferences.

| Option | On | Off |
| --- | --- | --- |
| Select a rectangle with the left button | Drag from notes or the score background to select an area, with or without Shift. Use the middle mouse button to pan; dragging a movable marking still edits it. | Reverts ordinary drag behavior to MuseScore. |
| Select a rectangle with the right button | Drag to select in the editable score, even without a Reprise tool. A right click still opens the context menu. | The right button only runs its native behavior. |
| Open Articulations on a single click | With the Articulations tool, click a note or rest with no matching markings to choose an articulation. Requires the left rectangle and filtered selection options. | The single click only selects; a rectangle can still target entries. |
| Add a slur to the next note with a double-click | With Slur selected in Smart Shape, double-click a note to add a slur to the immediately following note in the same voice, when present. | Use the usual second-click drag. |
| Default to applying entry marks to the previous note | Reprise uses its previous-note default for accidentals, articulations and dots. An explicitly saved native note-input preference takes precedence. | Follow the native note-input preference without changing or resetting it. |
| Keep the written duration when adding a dot with the keypad | A dot uses the selected entry’s written base duration, not the value prepared in the toolbar. In Simple Entry the keypad decimal can shorten or remove an overlapping entry in that voice; Undo restores the original rhythm. | The keystroke returns to the active profile and MuseScore input behavior. |
| Change the duration of a written note or chord by clicking its notehead | In Simple Entry, click an existing notehead with a different duration prepared. A longer duration can overwrite following entries in the same voice. | MuseScore handles the click. |
| Re-pitch a written entry at the clicked or dragged pitch | Replace pitch content in Re-pitch mode without changing duration. A chord becomes a single note; empty positions are not edited. | Native Re-pitch pointer behavior. |
| Drag individual notes vertically in Simple Entry | Drag one existing notehead; other pitches of the chord stay in place. A different prepared duration requests the existing duration edit. | Native pointer behavior, except independently enabled duration changes. |
| Keep tools and note entry exclusive | Arming a Reprise notation tool leaves note entry; returning to entry releases that tool. | No automatic switch is requested. |
| Escape returns to Selection | Escape releases the active Reprise tool and clears the selection. | Escape keeps its native behavior. |
| Keep the selected measures on double-click with Expressions | Expressions can use the selected notes or region. For Articulations, drag around the entries instead. | Expressions targets an individual entry when supported. |
| Filter selection and Delete by tool | Articulations, Expressions and Smart Shape select or remove their own markings; notes and rests are protected. After a successful bulk insertion, Articulations and Expressions select the new markings, not the notes or older markings. | The native selection and Delete rules apply, including deleting selected notes. |
| Switch tools from Selection with double-click or Enter | In the Finale 27 profile, activate the corresponding tool on a notehead or supported mark. Enter requires one selected object. Double-click empty space inside a measure to expand the selection. | Double-click and Enter use their native routing; other mouse and copy options are unaffected. |
| Finale-style copy gestures | Enables the Ctrl-click gestures, including filtered copy and multiple paste. | The active profile's native commands handle those clicks. |
| Copy a partial range with Ctrl-click | Ctrl-click can copy a compatible partial range at the original beat offsets. | Ctrl-click copies complete measures only, if copy gestures are still enabled. |
| Play from a click with Space held | Hold Space (or Shift+Space for one staff) and click a score position. | The active profile handles Space normally. |
| Audition under the pointer with Ctrl+Space | Hold Ctrl+Space (or Ctrl+Shift+Space for one staff) and move the pointer without clicking. Also works in Simple Entry and Speed Entry without moving the caret or entering notes. | The native shortcut can take precedence. |

#### Score changes

| Control | Default or availability | On versus off or example | What it does not do |
| --- | --- | --- | --- |
| **Use the selected measures for clef changes** | On | With Clef active, double-click inside a supported selection to edit its range. A click outside the selection uses the clicked position, as when this setting is off. | Change a different staff's clef or make an unsupported range valid. |
| **Use the selected measures for meter changes** | On | Meter uses a supported selected range only when the target is inside it. Otherwise it starts at the clicked measure. Test 4/4 to 2/4 on compatible measures first. | Guarantee a rebar for pickups, local meter or incompatible rhythms. |
| **Use the selected measures for key changes** | On | Key uses an eligible selected range only when the target is inside it. Otherwise it starts at the clicked measure. | Transpose selected pitches by itself. |
| **Show cancellation naturals (may change the style of the entire score)** | On | On requests cancellation naturals when making a key change. Off no longer requests that preference for the operation. Inspect other transitions because score style may be affected. | Adding an accidental directly to a selected note. |
| **Insert a double barline at key signature changes** | On | On requests a double barline at applicable key changes. Off leaves that extra request disabled. | A repeal of barlines already written or a change to repeat logic. |

The custom copy, playback and Simple Entry profile gestures are available with **Finale 27** active. To change the native shortcut assignments, use **Preferences > Shortcuts**; to change Reprise-only assignments, use the Reprise shortcut table. The score colors and Finale import have their own options.

### Appearance and files

| Control | Default or availability | On versus off or example | What it does not do |
| --- | --- | --- | --- |
| **Hide the Clefs palette** | Off | On removes the built-in Clefs palette; use the Reprise Clef picker. Off restores visibility of the built-in palette. | Clefs already in the score and custom palettes. |
| **Hide the Time Signatures palette** | Off | On removes that stock palette; off shows it again. | Existing time signatures and the Reprise Meter catalog. |
| **Hide the Key Signatures palette** | Off | On removes that stock palette; off shows it again. | Score keys, key transposition and custom palettes. |
| **Hide dynamics also available in Expressions** | Off | On hides only the matching dynamic entries in the stock palette; off exposes them again. | Written dynamics and other stock entries. |
| **Hide the slur available in Smart Shape** | Off | On removes the duplicate stock slur entry without removing the entire group of lines; off restores it. | Existing slurs and availability in Smart Shape. |
| **Hide accents, staccato, tenuto and marcato available in Articulations** | Off | On suppresses matching stock symbols and supported combinations of those symbols. | Remaining palette symbols and marks already written. |
| **Hide repeat barlines available in Repeats** | Off | On suppresses matching stock repeat barline entries, not all repeats and jumps. | Written repeat routes, custom palettes and the Reprise Repeats picker. |

For the native palette's own organization and use, see [Using the palettes in MuseScore](https://handbook.musescore.org/en_gb/basics/using-the-palettes). On **Appearance and files**, find **Palettes** and expand **Entire palettes** or **Individual symbols** to show their controls. Both groups start closed. A **Hide** switch is a display filter. It cannot remove a sign from the score. Conversely, dragging something out of a plugin grid does not change the built-in palette.

**Finale display colors** are enabled by default unless you have explicitly disabled them. Disable the option to restore the normal editing-view colors. With the option on, tempo and expressions, Smart Shapes, repeats and other notation categories use the Finale-style palette. Open an individual swatch to change it, or use the reset button to restore Finale's default palette. The primary Preferences **OK** saves the changes; **Cancel** discards them. These colors are not written into the score and do not affect its printed or exported appearance.

#### Finale import and desktop shortcut

| Control | Default or availability | On versus off or example | What it does not do |
| --- | --- | --- | --- |
| **Allow opening Finale scores (.musx)** | Only when registered by the package; initial state follows that package | On exposes the experimental open filter and supports the documented file route. Off hides the filter and blocks .musx drag-and-drop. | Writing back to Finale, certifying layout conversion or replacing MusicXML. |
| **Create desktop shortcut**, if exposed in the Windows build | Windows integration only; not a score preference | Use the action in **Appearance and files > Desktop shortcut** to create or repair the Reprise desktop launcher. A matching shortcut is reused; an unrelated same-name file or shortcut with custom arguments is not overwritten. For Store installations, Reprise automatically repairs a recognized installer-created shortcut on startup; removing the shortcut does not make Reprise recreate it on subsequent launches. Check that the icon opens the intended installation. | Windows file associations, publishing or score contents. |
