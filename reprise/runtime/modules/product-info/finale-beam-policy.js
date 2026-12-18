// SPDX-License-Identifier: GPL-3.0-only
// Finale policy over the generic engraving wrappers. The caller must own
// score-key eligibility (focused score, outside text edit and playback).
function same(a, b) { return !!(a && b && typeof a.is === "function" && a.is(b)); }

function eligible(engraving, chord) {
    if (!chord || chord.type !== engraving.Element.CHORD
        || chord.noteType !== engraving.NoteType.NORMAL
        || chord.staffMove !== 0 || !Number.isInteger(chord.track) || chord.track < 0)
        return false;
    const type = chord.durationTypeWithDots?.type;
    return Number.isInteger(type) && type >= engraving.DurationType.V_EIGHTH
        && type <= engraving.DurationType.V_1024TH;
}

function contiguous(previousSegment, previous, currentSegment) {
    // Summing rounded MIDI ticks is wrong for some irregular tuplets.
    const left = previousSegment.fraction?.real, length = previous.actualDuration?.real,
        right = currentSegment.fraction?.real;
    if (![left, length, right].every(Number.isFinite) || length <= 0) return false;
    return Math.abs((left + length) - right) <= 8 * Number.EPSILON * Math.max(1, Math.abs(left), Math.abs(right));
}

function previousInVoice(engraving, chord) {
    const current = chord.parent;
    if (!current || current.segmentType !== engraving.Segment.ChordRest) return null;
    for (let segment = current.prevInMeasure; segment; segment = segment.prevInMeasure) {
        if (segment.segmentType !== engraving.Segment.ChordRest) continue;
        const previous = segment.elementAt(chord.track);
        if (!previous) continue;
        if (!eligible(engraving, previous) || previous.track !== chord.track
            || !contiguous(segment, previous, current))
            return null;
        return previous;
    }
    return null;
}

function plan(engraving, chord, action = "toggle") {
    if (!engraving || !eligible(engraving, chord)) return null;
    const mode = engraving.Beam;
    if (action === "automatic")
        return chord.beamMode === mode.AUTO ? null : [[chord, "beamMode", mode.AUTO]];
    if (action === "flatten" || action === "toggle-flatten") {
        const beam = chord.beam;
        if (!beam || beam.isCrossStaff || beam.isFullCrossStaff || typeof beam.beamNoSlope !== "boolean")
            return null;
        if (!beam.beamNoSlope) return [[beam, "beamNoSlope", true]];
        // undefined invokes the Qt RESET accessor and restores the score style.
        // Do not set false explicitly: the default may itself be horizontal.
        return action === "toggle-flatten" ? [[beam, "beamNoSlope", undefined]] : null;
    }
    if (action !== "toggle") return null;
    const previous = previousInVoice(engraving, chord);
    if (!previous || (!!previous.tuplet !== !!chord.tuplet)
        || (chord.tuplet && !same(previous.tuplet, chord.tuplet))) return null;

    const beam = engraving.Beam;
    if (same(chord.beam, previous.beam)) return [[chord, "beamMode", beam.BEGIN]];

    const edits = [];
    // NONE suppresses a beam; END closes one before our MID can join it.
    if (previous.beamMode === beam.NONE) edits.push([previous, "beamMode", beam.BEGIN]);
    else if (previous.beamMode === beam.END) edits.push([previous, "beamMode", beam.MID]);
    if (chord.beamMode !== beam.MID) edits.push([chord, "beamMode", beam.MID]);
    return edits.length ? edits : null;
}

function selectedChord(engraving, score) {
    const selection = score?.selection;
    if (!selection || selection.isRange || !selection.elements || selection.elements.length !== 1)
        return null;
    const elem = selection.elements[0];
    return elem?.type === engraving.Element.NOTE ? elem.parent : elem;
}

function canApply(engraving, score, action, chord) {
    return !!(engraving && score && plan(engraving,
        chord === undefined ? selectedChord(engraving, score) : chord, action));
}

function apply(engraving, score, action, chord) {
    if (!engraving || !score || typeof score.startCmd !== "function" || typeof score.endCmd !== "function")
        return false;
    const edits = plan(engraving, chord === undefined ? selectedChord(engraving, score) : chord, action);
    if (!edits) return false;
    score.startCmd();
    let rollback = true;
    try {
        for (const [item, property, value] of edits) {
            item[property] = value;
            if (value === undefined ? typeof item[property] !== "boolean" : item[property] !== value) return false;
        }
        rollback = false;
        return true;
    } finally {
        score.endCmd(rollback);
    }
}

exports = { plan, canApply, apply };
