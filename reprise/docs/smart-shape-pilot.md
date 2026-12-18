# Smart Shape pilot: Slur, Crescendo and Diminuendo

Enable the existing opt-in Reprise extension in a separate review profile. Use the **Smart Slur**, **Smart Crescendo**, or **Smart Diminuendo** action in the notation toolbar (also available from Extensions). Click a note or an ordinary rest, then double-click as usual and hold the second press. Drag to a later note or rest on the same staff and release. A regular first click still goes to MuseScore. Selecting a different tool switches it immediately; selecting that same tool again switches it off. Escape cancels a held gesture without editing the score.

The plugin chooses the second press, the platform's drag distance and 9/14 px snap hysteresis, acceptable musical endpoints and the selected span. The host scopes hit-test handles to the current view/score/undo generation, draws an overlay, and inserts the chosen type through native editing/undo. The bridge does not change standard palettes, playback, note entry or native snap preferences.

This step does not implement the full Smart Shape catalog or Favorites/More dock. The two tools support note, chord and ordinary-rest anchors; they do not choose an empty rhythmic segment or open the legacy dynamics picker after a hairpin. The overlay is an approximate visual guide, including a split cue across systems; the final span uses native engraving. Keep the executable and its opt-in plugin bundle from the same build.

Manual review: try two notes, a rest, two systems and a second voice on the same staff; try a different staff or reverse direction; verify one Undo/Redo, Escape, switch view/score, ungrab and disable. With the plugin off there should be no preview and selection/drag/double-click should remain native.
