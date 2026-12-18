# Smart 8va pilot

This adds the 8va-above preset from historical smartshapecatalog.cpp to the existing optionally trusted Smart Shape bundle. Its menu action is plugin-owned and not pinned to the toolbar. Neither bundle trust nor opt-in state changes.

The existing policy retains native first click, then captures a held second click on a note or rest, previews only a later same-staff snap, and makes at most one typed request on release. The native operation constructs the standard Ottava with OTTAVA_8VA and calls EditSpanner::addSpanner with the two live segments inside one Undo. The selected end segment is the exclusive endpoint, matching old SmartShapeGesture::commit (not the native selection-based octave command, which computes a different end tick). Preview is approximate; native layout/serialization/playback own the resulting engraving.

Test the actual plugin path with the Node gesture test, and run NativeOctaveAboveOnRhythmicAnchorsProducesOneUndoStep in the existing bridge suite on the next authorized build. Manual checks still needed: stale anchors, cross-system position, engraving/export, enabled vs disabled, no native first-click regression, and Undo. 8vb, 15ma, continuous playback validation and historical panel/palette remain outside this slice.
