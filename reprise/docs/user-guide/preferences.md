# Preferences

[User guide contents](README.md) · [Previous: Metatools](metatools.md) · [Next: Import a Finale score](finale-import.md)

## Customize Reprise

Open **Preferences > Reprise** to change the toolbar, score targets and palette visibility. If the page is absent, check the plugin under **Extensions**.

| Setting | Scope |
| --- | --- |
| **Show the Reprise toolbar / Visible buttons** | Hide the entire Reprise bar or select its buttons. Hiding the bar keeps individual visibility choices. Assigned shortcuts are not changed. |
| **Tool settings / Use held MIDI notes to enter pitches** | Changes the Speed Entry pitch workflow, not the global MIDI device setup. |
| **Score changes** | Set when clef, meter and key tools use a selected range instead of the clicked measure. |
| **Palettes** | Hide an entire built-in palette or certain duplicate symbols without changing score contents or custom palettes. |
| **Repeats** | Enable the quick Repeats context menu. |

**Help > Restore Reprise Notation to factory settings** schedules Reprise defaults for the next startup. You can cancel the schedule from that command before restarting. The Reprise reset can restore the Welcome screen, layout and Reprise tool settings; it does not delete scores or custom palette files. This is separate from the native MuseScore reset. Close or save all scores before restarting.

## Reprise preferences: complete option reference

Open **Edit > Preferences > Reprise** in the English Windows build. Use [MuseScore Preferences](https://handbook.musescore.org/customization/preferences) for audio/MIDI devices, themes, and native application options. Use [MuseScore keyboard shortcuts](https://handbook.musescore.org/customization/keyboard-shortcuts) for native assignments. Those are different from the three Reprise layers below: the selectable **Finale 27** profile in native Shortcuts, the **Reprise Shortcuts** table for additional context-specific commands, and **Configure Metatools** for held-key gestures in an active notation tool.

**Apply or cancel:** In the integrated Preferences window, accepting an inner row editor or pressing its OK updates the Preferences draft. Press the main Preferences **OK** to save those changes, or cancel the main window to discard the draft. **Create desktop shortcut** is a separate Windows action rather than a staged setting.

Defaults below describe an unmodified candidate profile when the source provides a default; your existing saved choices take precedence. An optional row can be unavailable if its component is not installed. An inactive button or hidden catalog is not proof that settings have been deleted.

### Shortcut and entry settings

| Control | Default and where active | On versus off or expected result | What it leaves alone |
| --- | --- | --- | --- |
| **Go to Shortcuts** | Navigation button when the native route is available | Opens native Shortcuts; select a profile there if desired. Clicking this button does not activate Finale 27. | Native profile until explicitly selected; Reprise bindings. |
| **Laptop keys for Finale 27 Simple Entry** | Off; Finale 27 Simple Entry | On: use physical number row 0–8 for durations and the laptop interval keys. Off: retain the standard contextual row and keypad layout. Try a plain 4 with the option on and verify eighth-note duration. | Numeric keypad behavior and Speed Entry. |
| **Finale 27 tablature: Ctrl + keypad for frets 10–19** | Off; supported tablature entry | On: Ctrl plus keypad digit maps to that digit plus ten; Ctrl+Num+2 is fret 12. Off: no Reprise extended-fret capture. | Standard pitched staves and the duration in the note-input toolbar. |
| **Finale 27 tablature: use the keypad for frets 0–9** | Off; applicable TAB context | On: Num+4 enters fret 4. Choose length with native note-input controls. Off: do not expect that Reprise numeric fret mapping. | The top-row pitched-staff map or the separate extended-fret option. |
| **Reprise Shortcuts** | Collapsible; present when capture/lookup actions are available | Open the table, check the row's listed context, open its sequence editor and enter the desired shortcut. Read reported conflicts before accepting. A native multi-key sequence starting with the same chord keeps precedence. | The native profile stored in MuseScore and the Metatool assignment tables. |
| **Restore default shortcuts** | Action in the Reprise Shortcuts section | Removes Reprise customization to recover its defaults. Use this instead of a whole-app reset for a misplaced Reprise binding. | Native assignments and Metatool maps. |
| **Use held MIDI notes to enter pitches** | On by default; Speed Entry with compatible MIDI input | On: hold pitches on the MIDI keyboard, then choose length. Off: use the PC keyboard and cursor workflow. If no compatible input is connected, the candidate can use the computer keyboard. | Device selection, driver, playback output or other entry modes. |

**Shortcut arbitration.** Reprise shortcuts can take precedence over identical native keys while the Finale 27 profile and the listed Reprise context are active. An identical key outside that context can still invoke its native command. Keep labels and physical keys separate: the main keyboard slash is not keypad divide, and left Alt is not AltGr. When reporting a collision, include the active tool, profile, selection, Windows layout and physical key.

### Appearance and toolbar settings

| Control | Default | Example on versus off | Not affected |
| --- | --- | --- | --- |
| **Show the Reprise toolbar** | On | Hide the whole bar for ordinary editing and turn it back on later. Its per-button choices survive. | Native toolbars, assigned shortcuts, tool preferences. |
| **Visible buttons: Selection, Clef, Meter, Key, Speed Entry, Smart Shape, Articulations, Expressions, Repeats** | Listed buttons shown unless a saved Hide override applies | Uncheck **Speed Entry** if you do not use it, or recheck **Smart Shape** to restore its button; the same switch works independently for each named tool. If the bar is globally hidden, a checked button still cannot appear. | Assignment tables and native equivalents; hiding is not disabling or uninstalling a feature. |
| **Hide the Clefs palette** | Off | On removes the built-in Clefs palette; use the Reprise Clef picker. Off restores visibility of the built-in palette. | Clefs already in the score and custom palettes. |
| **Hide the Time Signatures palette** | Off | On removes that stock palette; off shows it again. | Existing time signatures and the Reprise Meter catalog. |
| **Hide the Key Signatures palette** | Off | On removes that stock palette; off shows it again. | Score keys, key transposition and custom palettes. |
| **Hide dynamics also available in Expressions** | Off | On hides only the matching dynamic entries in the stock palette; off exposes them again. | Written dynamics and other stock entries. |
| **Hide the slur available in Smart Shape** | Off | On removes the duplicate stock slur entry without removing the entire group of lines; off restores it. | Existing slurs and availability in Smart Shape. |
| **Hide accents, staccato, tenuto and marcato available in Articulations** | Off | On suppresses matching stock symbols and supported combinations of those symbols. | Remaining palette symbols and marks already written. |
| **Hide repeat barlines available in Repeats** | Off | On suppresses matching stock repeat barline entries, not all repeats and jumps. | Written repeat routes, custom palettes and the Reprise Repeats picker. |

For the native palette's own organization and use, see [Using the palettes in MuseScore](https://handbook.musescore.org/en_gb/basics/using-the-palettes). A **Hide** switch is a display filter. It cannot remove a sign from the score. Conversely, dragging something out of a plugin grid does not change the built-in palette.

### Score changes, import and commands

| Control | Default or availability | On versus off or example | What it does not do |
| --- | --- | --- | --- |
| **Use the selected measures for clef changes** | On | With a supported selection and Clef active, double-click in the selection to edit its range. Off starts the change at the clicked position. | Change a different staff's clef or make an unsupported range valid. |
| **Use the selected measures for meter changes** | On | On lets Meter use a supported selected range. Off starts at the clicked measure. Test 4/4 to 2/4 on compatible measures first. | Guarantee a rebar for pickups, local meter or incompatible rhythms. |
| **Use the selected measures for key changes** | On | On applies within an eligible selection; off starts at the clicked measure. | Transpose selected pitches by itself. |
| **Show cancellation naturals (may change the style of the entire score)** | On | On requests cancellation naturals when making a key change. Off no longer requests that preference for the operation. Inspect other transitions because score style may be affected. | Adding an accidental directly to a selected note. |
| **Insert a double barline at key signature changes** | On | On requests a double barline at applicable key changes. Off leaves that extra request disabled. | A repeal of barlines already written or a change to repeat logic. |
| **Allow opening Finale scores (.musx)** | Only when registered by the package; initial state follows that package | On exposes the experimental open filter and supports the documented file route. Off hides the filter and blocks .musx drag-and-drop. | Writing back to Finale, certifying layout conversion or replacing MusicXML. |
| **Show Repeats commands in the context menu** | On | With Repeats active, right-click an eligible measure to see the quick menu; off removes those Reprise shortcuts from that menu. | The Repeats picker and unrelated native right-click commands. |
| **Create desktop shortcut**, if exposed in the Windows build | Windows integration only; not a score preference | Use the action when you want a launcher on the desktop, then check it opens the intended installation. | Build/version migration, publishing or score contents. |

### Metatool preferences

| Control | Effect | Scope and example |
| --- | --- | --- |
| **Configure Metatools** | Expands/collapses the editor | Choose one of five tool contexts. Closing the section is not the same as clearing a key. |
| **Tool** | Selects Articulations, Expressions, Clef, Time signature or Key signature | The same key can be assigned independently in two contexts. |
| **Only assigned** | Filters the displayed rows; the measure editor starts with it checked | Turn it off to find a key with no current assignment. This does not disable or remove any assignment. |
| **Use assigned keys in this tool** | On unless explicitly paused in that context | Off stops that tool's held-key gesture without deleting its map or hiding its toolbar button. Turn it back on to reuse the same bindings. |
| **Show Articulation/Expression Metatools in the toolbar**, where exposed | Controls those buttons, not key maps | Use visibility controls if you want less toolbar clutter; use **Use assigned keys** to pause a gesture. |
| **Restore Metatool defaults / Restore default Metatools** | Restores assignments (current editor or integrated reset, as shown) | Close or finish an active row editor first if reset is disabled. A reset is not the same as toggling the current tool on and does not replace the MuseScore shortcut profile. |
