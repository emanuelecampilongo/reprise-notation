# Smart Shape Favorites order

Open the Smart Shape picker. Drag a favorite by its up/down handle onto another
favorite to move it to that position. The target is highlighted during the
drag; dropping outside Favorites does not change order. You can also select a
favorite and use **Move earlier**
and **Move later** shift that item by one position in reading order. Both
buttons are reachable with Tab and activate with Space. The current position
is shown next to the buttons; when the current button becomes disabled at an
edge, keyboard focus moves to the other direction. Items under More must be
added to Favorites before they can be reordered.

The order is a draft while the picker is open. **Use shape** saves it with the
selected shape and then arms that shape, exactly as the regular picker did;
**Cancel** or closing the dialog writes nothing. The same scoped
compare-and-set saves the order without overwriting newer changes from
another window. This does not change the order of More or infer a new
default shape from the first Favorite.

The 1.2.86 dock had drag handles, visual drop targets and section movement.
This picker supports pointer and keyboard reordering within Favorites. It does
not yet recreate the old dock or move whole sections.

Integrated acceptance: move the first item down twice with Space, move it
back one position, choose Use shape, and reopen to verify both order and
active shape. Stage another order and Cancel, then reopen to make sure it
was discarded. Repeat with a shape from More and verify the More button
remains visible and opens/closes its separate list.

## Language

The picker uses the effective application locale and supplies Italian help,
shape names, reorder controls, button captions, accessibility descriptions,
and conflict feedback from its own bundle. Smart Shape remains the feature
name, and symbolic labels such as 8va and 15mb are unchanged. Locale changes
follow the application's normal restart. Other locales fall back to English;
the menu command is still the static API2 manifest title. After selecting
Italian, restart and verify the localized modal title, More toggle,
Favorites order controls, and a conflicting save. English manuals and
manifest IDs are unchanged.
