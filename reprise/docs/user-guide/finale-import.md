# Import a Finale score

[User guide contents](README.md) · [Previous: Preferences](preferences.md) · [Next: Practice and troubleshooting](practice.md)

## Bring in a score from Finale

Use MusicXML to transfer a score from Finale. In Finale, export the score to MusicXML. Then open the .musicxml or .mxl file in Reprise using **File > Open** and save a new score. This uses MuseScore's normal [file management and export workflow](https://handbook.musescore.org/file-management). Keep the original and compare the imported score against it before distributing parts. Check key signatures on transposing staves, repeats, playback and page layout.

## Open a .musx file (experimental)


In a build that includes the reader, open **Edit > Preferences > Reprise Notation > Appearance and files**, then look under **Finale import**. Enable **Allow opening Finale scores (.musx)** and confirm with **OK**. Choose **File > Open**, select the Finale file type if needed and open a copy of the .musx. Drag-and-drop is also available while the option is enabled. Reprise reads the original without writing back to it. Use **File > Save As** to save an editable .mscz, then close and reopen that file to check the result. Turning the option off hides the filter and disables .musx drag-and-drop.

Imported notes and supported markings are converted. Compare the final barline, multi-staff instrument groups, explicitly separated beams, lyrics, articulations and dynamics with the original. The converter handles the document's final-barline flag, clearly identified two-staff piano groups, supported explicit beams and available title/subtitle metadata; other staff groups and instrument names can still appear differently. Standard octave lines, hairpins, common dynamics, trills, simple metronome marks, rehearsal labels and conventional first and second endings are supported. Exact spacing, custom voltas and jumps, pedal lines, arbitrary page text, linked parts and pagination are not guaranteed. For supported single-staff instruments with a fixed transposition, such as B-flat clarinet and horn in F, the converter preserves written notes and key signatures without changing the sounding pitches. If a transposition cannot be preserved safely, the staff is imported at concert pitch and the import notice reports that limitation. Supported standard B-flat clarinet and F horn sounds are restored from verified Finale instrument or MIDI routing data. Custom samples, per-layer routing and instrument changes are not transferred by that mapping. Check both written and concert pitch and the playback sound before distributing parts.

![La Danza.musx in Finale 27 (left) and the converted excerpt in Reprise Notation 1.3.242, using its default Finale-style score colors (right).](images/11-finale-comparison-242.png)

After importing, inspect the score and its parts against the Finale original before putting them into use. The importer enforces size and complexity limits; especially dense scores can exceed them. If a native opening is declined or misses material you need, try Finale's MusicXML export, or transfer smaller sections and reassemble them in a separate Reprise score.

For a step-by-step score comparison, see the [migration exercise](practice.md#lesson-6--migrate-a-finale-file-with-a-comparison-sheet).
