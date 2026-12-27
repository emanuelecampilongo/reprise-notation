# Quick start

[User guide contents](README.md) · [Next: Notation tools](notation-tools.md)

## Quick start: the first five minutes

The bundled **Reprise Notation Plugin** is enabled on a fresh installation. If you explicitly disable it in **Home > Plugins**, Reprise remembers that choice; you can enable it again on the same page.

1. Open a copy of a score on the **Notation** page. Find the separate Reprise toolbar; keep the native note-input controls visible too.
2. Start in **Selection**. Click one note and verify that the score highlights it. Activate **Articulations**, open its picker, choose an accent, and confirm.
3. Inspect the score. If the mark is wrong, use **Ctrl+Z**. If the picker is still open and nothing has changed, cancel it instead.
4. Choose **Selection** again before switching to a normal MuseScore command. For entering a passage from the keyboard, decide between Simple Entry and Speed Entry first.
5. Check native **Preferences > Shortcuts** if your key behaves differently; check **Preferences > Reprise Notation** for Reprise behavior, assignments, and visibility. Use the tabs at the top to switch pages.

**Rule of thumb:** Check three things in this order: *target → active tool → gesture*. The last one is rarely the cause if either of the first two is wrong.

| What you intend | Start here | Check before confirming |
| --- | --- | --- |
| Change a clef, meter or key | Select the target and activate its matching tool | Staff versus score scope; whether a range should be affected |
| Mark a phrase | Select notes for articulations, or a staff/passage for expressions | Articulation at notes vs one expression at an onset |
| Set a tempo before writing | Select the first empty measure and open Expressions | Tempo unit and playback BPM |
| Enter pitches by keyboard | Decide whether to use Simple or Speed Entry | Active mode, pending duration and cursor |
| Move a catalog symbol | Use **More** or the grid's context menu | This organizes the picker; it does not edit the score |

## Get oriented

On the **Notation** page, open any score to see the Reprise toolbar. It is separate from the MuseScore note-input toolbar. Its tools include **Selection**, **Clef**, **Meter**, **Key**, **Speed Entry**, **Smart Shape**, **Articulations**, **Expressions** and **Repeats**. At a narrow window width, check the toolbar overflow for any hidden button.

1. Choose a tool to tell Reprise what you want to do in the score.
2. Point at the target, then use the tool's gesture. For example, with **Clef** active, double-click the desired measure to open its picker.
3. Return to **Selection** for ordinary score editing. You can also use **Esc** to leave the active mode.

The startup Welcome screen identifies the application and its version. **Help > About Reprise Notation** reopens it without changing whether it is shown at startup. The Reprise plugin has its own **Info** entry under **Extensions**.

![The Reprise toolbar in the notation workspace.](images/01-toolbar.png)
