// SPDX-License-Identifier: GPL-3.0-only
"use strict";

// Unwired reference model. The adapter owns every token and score reference.
function createEntryGateway(adapter) {
    const denied = reason => ({ applied: false, reason });
    const boundedInt = (n, low, high) => Number.isInteger(n) && n >= low && n <= high;

    function requestEntry(token, request) {
        if (typeof token !== "string" || token.length === 0 || !request) return denied("invalid-request");
        const { duration, kind, notes } = request;
        if (!duration || !Array.isArray(notes)) return denied("invalid-request");
        const { numerator, denominator, dots } = duration;
        const binary = [1, 2, 4, 8, 16, 32, 64, 128].includes(denominator);
        if ((!binary || numerator !== 1) && (numerator !== 2 || denominator !== 1)) return denied("invalid-duration");
        if (!boundedInt(dots, 0, 3)) return denied("invalid-duration");
        if ((kind === "rest" && notes.length !== 0)
            || (kind === "single-note" && notes.length !== 1)
            || (kind === "chord" && (notes.length < 2 || notes.length > 128))
            || !["rest", "single-note", "chord"].includes(kind)) return denied("invalid-kind");

        const pitches = new Set();
        const checked = [];
        for (const note of notes) {
            if (!note || !boundedInt(note.pitch, 0, 127) || !boundedInt(note.velocity, 1, 127)
                || pitches.has(note.pitch)) return denied("invalid-note");
            pitches.add(note.pitch);
            checked.push(Object.freeze({ pitch: note.pitch, velocity: note.velocity }));
        }

        // One synchronous boundary: verify token/revision AND all placement constraints
        // inside the same call as publication of the atomic native Undo operation.
        return adapter.applyAtomically(token, Object.freeze({
            kind, duration: Object.freeze({ numerator, denominator, dots }), notes: Object.freeze(checked)
        }));
    }

    return { requestEntry };
}

module.exports = { createEntryGateway };
