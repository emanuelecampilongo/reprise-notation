// SPDX-License-Identifier: GPL-3.0-only
// Finale shortcut policy; the native operation accepts only explicit endpoints.
function toggleBackwardTie(engraving, note = null, dryRun = false) {
    const score = engraving?.curScore;
    const type = engraving?.Element;
    if (!score || !type || typeof score.setNoteTie !== "function") return false;
    if (!note) {
        const selection = score.selection;
        if (!selection || selection.isRange || selection.elements?.length !== 1) return false;
        note = selection.elements[0];
    }
    if (note?.type !== type.NOTE || note.parent?.type !== type.CHORD) return false;
    const chord = note.parent;
    if (!Number.isInteger(chord.track) || chord.track < 0) return false;

    let previousChord = null;
    // Search only this voice. A rest or an incompatible chord stops the search.
    for (let segment = chord.parent?.prev, count = 0; segment && count < 4096; segment = segment.prev, ++count) {
        const entry = segment.elementAt(chord.track);
        if (entry?.type === type.REST) return false;
        if (entry?.type === type.CHORD) {
            previousChord = entry;
            break;
        }
    }
    if (!previousChord) return false;
    const existing = note.tieBack;
    let previous = null;
    if (existing) {
        if (!existing.startNote?.parent?.is(previousChord)) return false;
        previous = existing.startNote;
    } else {
        const matches = [];
        for (let i = 0; i < previousChord.notes.length; ++i) {
            const candidate = previousChord.notes[i];
            if (candidate.pitch === note.pitch && candidate.tpc1 === note.tpc1 && candidate.tpc2 === note.tpc2)
                matches.push(candidate);
        }
        // Unisons require an explicit choice; do not guess an endpoint.
        if (matches.length !== 1 || matches[0].tieForward) return false;
        previous = matches[0];
    }

    if (!score.setNoteTie(previous, note, !existing, true)) return false;
    if (dryRun) return true;

    let changed = false;
    score.startCmd(existing ? "Remove tie" : "Add tie");
    try {
        changed = score.setNoteTie(previous, note, !existing) === true;
        return changed;
    } finally {
        score.endCmd(!changed);
    }
}

function main() {
    return toggleBackwardTie(api.engraving);
}

exports = {toggleBackwardTie};
