# Reprise Notation user guide

This guide covers the tools Reprise adds. For note entry, engraving, playback, and import and export, see the [MuseScore Studio handbook](https://handbook.musescore.org/). Reprise opens the native `.mscz` and `.mscx` score formats.

## The Reprise toolbar

Open a score and look for **Change Clef**, **Change Key Signature**, **Change Time Signature**, **Smart Shape**, **Articulations**, **Expressions** and **Repeats** at the top. Click a tool to activate it. A single click on the score still selects; start the active tool with a double-click. Press Esc to leave the tool.

## Clefs, key signatures and time signatures

- **Change Clef**: Double-click the target measure on the staff, pick a clef and confirm. To limit the change to a passage, first select it and enable the Finale-style option in Reprise preferences. Check the first measure after the range; Reprise restores the previous clef there when needed.
- **Change Key Signature**: Double-click a measure and choose the new key. Use the transposition option only if you also want to move the notes. Reprise can add cancellation naturals and a double barline; it does not replace existing repeat barlines with a double barline. Review the affected staves and any linked parts.
- **Change Time Signature**: Double-click the measure and choose a meter. Use **More** for additional meters or the editor for a custom one. In Finale-style mode you can rebar a selected passage without shifting the music that follows, provided the passage can be divided into complete measures of the new meter.

Try each operation on a short selection and use Undo to compare the result. If the selection cannot be changed without breaking its boundaries, shorten it or use a regular barline as the boundary.

## Smart Shape

![Smart Shape: the slur tool and an example phrase](../images/smart-shape-slur-preview.png)

1. Select **Smart Shape** and choose a tool in its side panel.
2. Double-click at the start; keep the second click held and drag towards the musical endpoint. The tool snaps to the score. Release to place the shape.
3. For a slur, choose two notes in the phrase. For a glissando, choose the two pitched notes. Use the same gesture for spans such as hairpins, an ottava, a pedal line or a trill with a wavy line.

**Favorites** is the initial group. **Show groups** makes the other categories available. Expand or collapse a group with its heading. Drag headings or tiles within the panel to reorder them. Use the context menu on a tile to move it to **More**, or choose **Add to…** from **More** to bring it back. Dropping a tile on the score does not insert a shape; use the score gesture instead.

## Articulations

Select **Articulations** and double-click a note to open the chooser. To apply the same mark to several notes, select the range first and double-click inside it. Select a mark and confirm with **OK**. You can try this with staccato, an accent or a fermata. **Favorites**, grouped palettes and **More** provide options including fingerings and instrument-specific signs. As with Smart Shape, use the context menu and drag-and-drop to arrange tiles in the chooser, not to apply them directly to the score.

## Expressions

Select **Expressions**, double-click a note and choose a symbol or marking. The chooser organizes **Dynamics**, **Text Directions** and **Tempo** separately. For example, choose `sfz` under **Dynamics** and click **OK** to place a sforzato at the selected point. A tempo marking belongs here; a gradual tempo change that spans a passage belongs in Smart Shape.

## Repeats

Activate **Repeats** and double-click a measure, or select a range first. The chooser includes **Barlines and endings** and **Jumps and markers**. To create first and second endings together, select the first-ending measures and choose the combined item; the next measure becomes the second ending. **Custom ending** lets you configure a volta separately. Use the optional Repeats context menu for quick actions directly on measures, then verify the resulting structure on the score.

## Preferences

Open **Preferences → Reprise Notation Preferences**. You can show or hide the toolbar, toggle each tool, and hide symbols already available through Reprise from the native palettes. Palette hiding changes what appears, not the contents of the score. This is also where you choose Finale-style behavior for the appropriate tools and whether Repeats uses its contextual menu.

**Appearance** is separate from the Reprise tools. A fresh profile uses the dark theme and orange accent; you can change them. The built-in **Restore Reprise defaults** action restores the Reprise preset on confirmation, including the numeric keypad bindings for triplet (`Num+9`) and tie (`Num+/`).

## Help

See **Help → About Reprise Notation** for the repository and documentation. When reporting a problem, include the app version, a minimal example, the steps you took and what you expected. Share only the necessary material; see the [privacy policy](../privacy/PRIVACY.md).
