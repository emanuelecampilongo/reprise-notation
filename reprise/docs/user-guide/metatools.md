# Metatools

[User guide contents](README.md) · [Previous: Note entry and shortcuts](note-entry.md) · [Next: Preferences](preferences.md)

## Configure Metatools

Metatools associate keys with marks while their Reprise tool is active. These are separate from the application shortcut profile.

1. Open **Preferences > Reprise Notation > Keyboard > Configure Metatools**.
2. Select **Articulations** or **Expressions**.
3. Select a row, or double-click to edit an assignment. Use **Only assigned** to focus on keys that already have a marking.
4. Accept to save, or cancel to keep your previous assignments.
5. Test the key in its tool on a disposable passage. An Expressions assignment is not an Articulations assignment, even when both use the same key.

![The Configure Metatools dialog with Articulations key assignments.](images/10-metatools.png)

A small badge shows an assigned Metatool on supported picker tiles: Articulations, dynamics in Expressions, Clef, Key Signature, Time Signature, and Repeats. Tiles without an assignment have no badge. In the inline Smart Shape panel the badges instead show fixed tool keys.

**Go to Shortcuts** switches to the normal application shortcut settings. Select **Finale 27** there to use that profile; switch back to your usual profile to restore its bindings. Reprise extensions do not require changing all of your existing shortcuts.

## Metatools: assign a key and perform its gesture

Open **Preferences > Reprise Notation > Keyboard > Configure Metatools** and choose a tool. A Metatool is not an ordinary keyboard shortcut: it pairs a held key with a mouse action while its tool is active. The original concept is explained under [Finale Metatools](https://usermanuals.finalemusic.com/FinaleWin/Content/Finale/ht-metatools.htm); use Reprise's table for actual assignments and scope. Smart Shape's fixed override keys are separate from these five tables.

| Tool table | Target and action after activating the matching tool | First exercise |
| --- | --- | --- |
| **Articulations** | Hold the assigned key and click an eligible score entry. Note-only marks cannot be forced on rests. | Assign staccato and click a note. Separately test a fermata on an actual rest in the picker; do not assume every marking or target is supported by the held-key path. |
| **Expressions** | Hold and click the target of an assigned marking. The full picker has additional kinds, including tempo and text presets. | Assign a supported dynamic, then compare the same letter in Articulations. For initial tempo, use the full picker on an empty first measure; do not imply that it has a default Metatool key. |
| **Clef** | Hold and **click** the target after selecting Clef. | Assign a treble clef, click the intended staff and confirm the adjacent staff is unchanged. |
| **Time signature** | Hold and **double-click** with the Meter tool active; use a compatible measure target. | Assign 2/4, apply it in a clean scratch score, inspect rhythm and undo. Use the full picker for custom options. |
| **Key signature** | Hold and **double-click** with Key active. | Assign G major, apply at the intended bar and inspect the key. Use the full picker when you need to choose pitch transposition explicitly. |

### Read and edit an assignment

- Start with **Only assigned** on. Select a row to inspect its key, function and gesture. Double-click to edit it. Turn **Only assigned** off to reveal free rows; use **Assign a key** when shown.
- Choose the marking for that key. To remove an assignment, choose the unassigned/empty option, not **Use assigned keys in this tool**. The latter pauses all assignments in that context and keeps them stored.
- In the Articulations and Expressions editor, complete the row edit, then press the inner **OK** to accept its changes into the Preferences draft. The inner **Cancel** discards that editor's unconfirmed changes. Press **OK** in the main Preferences window to persist the draft. A context switch may be blocked while a row is being edited or changes are staged; finish or cancel first.
- In the measure-sign tables, accepting the row editor updates that assignment in the Preferences draft. Cancel the row before accepting if you want no draft change. The main Preferences **OK** persists the draft; the main **Cancel** discards it.
- Restore defaults using the appropriate control shown in your editor. Then reopen the target table and verify the binding and enabled state, rather than assuming reset also unpaused it.

**Scoring check.** In a piano test score, choose a key assigned to a dynamic and arm Expressions. Hold that key and click a treble-staff note; release it after the click. Undo, switch to Articulations, and test the same key on the same note. It may now add a different mark or do nothing. Return to Selection and verify neither contextual marking is triggered. Repeat with a measure sign, observing the critical one-click/double-click difference.

**If nothing happens:** confirm the stored assignment; turn off Only assigned long enough to make sure you edited the intended key; check **Use assigned keys**; activate the matching tool; give the score focus; check physical key and modifier; choose an eligible entry; release and press the held key again after switching tools. A blank bar needs the empty-measure route in Expressions for initial tempo, not a fictional note. If a preference conflict warning appears, reopen the editor and try again. A held key does not make an invalid range target valid.
