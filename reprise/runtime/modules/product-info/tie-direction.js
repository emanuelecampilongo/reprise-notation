// SPDX-License-Identifier: GPL-3.0-only
// Finale Simple/Speedy addresses the outgoing tie on the first note.
// Selecting the tie itself is also supported, like Finale's Tie Tool.
function editTieDirection(engraving, target = null, action = "flip", dryRun = false) {
    const score = engraving?.curScore;
    const type = engraving?.Element;
    const direction = engraving?.Direction;
    if (!score || !type || !direction || !["flip", "automatic"].includes(action)) return false;
    if (!target) {
        const selection = score.selection;
        if (!selection || selection.isRange || selection.elements?.length !== 1) return false;
        target = selection.elements[0];
    }
    const tie = target?.type === type.NOTE ? target.tieForward
              : target?.type === type.TIE_SEGMENT ? target.spanner
              : target;
    if (!tie || tie.type !== type.TIE
        || tie.startElement?.type !== type.NOTE || tie.endElement?.type !== type.NOTE) return false;
    if (target.type === type.NOTE && !tie.startElement.is(target)) return false;

    const current = tie.slurDirection;
    if (![direction.AUTO, direction.UP, direction.DOWN].includes(current)) return false;
    if (action === "flip" && current === direction.AUTO && typeof tie.up !== "boolean") return false;

    // Read the native laid-out side for an automatic tie. For a manually set
    // side use the property itself, which is current even before relayout.
    const up = current === direction.UP || (current === direction.AUTO && tie.up);
    const next = action === "automatic" ? direction.AUTO : (up ? direction.DOWN : direction.UP);
    if (dryRun || current === next) return true;

    let changed = false;
    score.startCmd(action === "automatic" ? "Restore automatic tie direction" : "Flip tie");
    try {
        tie.slurDirection = next;
        changed = tie.slurDirection === next;
        return changed;
    } finally {
        score.endCmd(!changed);
    }
}

exports = {editTieDirection};
