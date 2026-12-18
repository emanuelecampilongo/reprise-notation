# Import a Finale score

[User guide contents](README.md) · [Previous: Preferences](preferences.md) · [Next: Practice and troubleshooting](practice.md)

## Bring in a score from Finale

Use MusicXML to transfer a score from Finale. In Finale, export the score to MusicXML. Then open the .musicxml or .mxl file in Reprise using **File > Open** and save a new score. This uses MuseScore's normal [file management and export workflow](https://handbook.musescore.org/file-management). Keep the original and compare the imported score against it before distributing parts. Check key signatures on transposing staves, repeats, playback and page layout.

## Open a .musx file (experimental)


If your build provides **Preferences > Reprise > Finale import**, the optional **Allow opening Finale scores (.musx)** setting enables the experimental Finale file filter. When enabled, start with **File > Open** and a disposable copy of a .musx. Treat the result as a new score and use **Save As** for your working file. Reprise reads the original; it does not save edits back into the Finale file. Turning the option off hides the filter and disables .musx drag-and-drop.

Imported notes and supported markings are converted. The saved Reprise copy of La Danza reopened in 1.3.174 with lyrics, articulations and dynamics visible; however, the displayed final barline differs from Finale in this example. The source Finale file was not changed. Standard repeats and breaks passed converter fixture tests; that is evidence for those fixtures, not a guarantee for other scores. In this example, the Staff 3 label, final barline and last-system spacing remain known discrepancies or review items. Compare them against the Finale original before relying on the result. Exact spacing, custom voltas and jumps, page text, linked parts and pagination are not guaranteed. Instrument names can be generic, and detailed markings or lyrics may differ. Playback fidelity was not verified in this comparison.

After importing, inspect the score and its parts against the Finale original before putting them into use. Use MusicXML if the native opening fails or misses material you need; save that result as a separate Reprise score as well.

For a step-by-step score comparison, see the [migration exercise](practice.md#lesson-6--migrate-a-finale-file-with-a-comparison-sheet).
