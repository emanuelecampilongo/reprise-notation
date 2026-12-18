// SPDX-License-Identifier: GPL-3.0-only

const chordWindowMs = 35;
const denominators = Object.freeze({ "1": 64, "2": 32, "3": 16, "4": 8, "5": 4, "6": 2, "7": 1 });
const shiftedDigits = Object.freeze({ "!": "1", "@": "2", "#": "3", "$": "4", "%": "5", "^": "6", "&": "7", "*": "8" });

function durationFor(key, ctrl, shift, keypad) {
    if (key === "0" && ctrl && !shift) {
        return { duration: { numerator: 1, denominator: 128, dots: 0 }, explicitRest: false };
    }
    const digit = Object.prototype.hasOwnProperty.call(shiftedDigits, key) ? shiftedDigits[key] : key;
    if (digit !== "8" && !Object.prototype.hasOwnProperty.call(denominators, digit)) {
        return null;
    }
    const explicitRest = ctrl && shift && !keypad && digit !== "8";
    if ((ctrl || shift) && !explicitRest) {
        return null;
    }
    return {
        duration: { numerator: digit === "8" ? 2 : 1, denominator: digit === "8" ? 1 : denominators[digit], dots: 0 },
        explicitRest
    };
}

function classifyBatch(byChannel, allowChromaticRest = true) {
    const pitches = new Map();
    for (const { pitch, velocity } of byChannel.values()) {
        pitches.set(pitch, Math.max(velocity, pitches.get(pitch) || 0));
    }
    const notes = Array.from(pitches, ([pitch, velocity]) => ({ pitch, velocity }));
    notes.sort((a, b) => a.pitch - b.pitch);
    if (notes.length === 0) {
        return null;
    }
    if (allowChromaticRest && notes.length === 3 && notes[2].pitch - notes[0].pitch === 2) {
        return { kind: "rest", notes: [] };
    }
    return { kind: notes.length === 1 ? "single-note" : "chord", notes };
}

function canUseFixedMidi(context) {
    return context && context.windows === true && context.finaleProfile === true
        && context.capsLock === true && context.midiOptIn === true && context.midiInputEnabled === true;
}

function hasTarget(context) {
    return context && typeof context.entryToken === "string" && context.entryToken.length > 0;
}

// A fresh instance is single-use and belongs to one host-owned notation input lease.
// The host, not this script, owns native input routing, timer delivery and score mutation.
function createSession(host) {
    let scope = null;
    let fixedDuration = null;
    let pending = null;
    let closed = false;

    function clearPending() {
        const batch = pending;
        pending = null;
        if (batch && batch.timer != null) {
            host.cancelTimer(batch.timer);
        }
    }

    function reset() {
        clearPending();
        fixedDuration = null;
        scope = null;
    }

    function contextNow() {
        if (closed) {
            return null;
        }
        const current = host.inputContext();
        if (!current || current.active !== true || current.eligible !== true
            || typeof current.scope !== "string" || !current.scope) {
            reset();
            return null;
        }
        if (scope !== current.scope) {
            reset();
            scope = current.scope;
        }
        if (!canUseFixedMidi(current)) {
            fixedDuration = null;
            clearPending();
        }
        if (pending && (pending.entryToken !== current.entryToken || current.insertionMode === true)) {
            clearPending();
        }
        return current;
    }

    function write(current, duration, entry) {
        if (!hasTarget(current)) {
            return;
        }
        // A rejected transaction must not replay the key or MIDI input natively.
        host.requestEntry(current.entryToken, {
            duration: { numerator: duration.numerator, denominator: duration.denominator, dots: duration.dots },
            kind: entry.kind,
            notes: entry.notes
        });
    }

    function flush(batch) {
        if (pending !== batch) {
            return; // A cancelled or superseded timer callback can still be queued.
        }
        const current = contextNow();
        if (pending !== batch) {
            return;
        }
        pending = null;
        if (!current || !fixedDuration || !canUseFixedMidi(current)
            || current.insertionMode === true || current.entryToken !== batch.entryToken) {
            return;
        }
        const entry = classifyBatch(batch.channels);
        if (entry) {
            write(current, fixedDuration, entry);
        }
    }

    function onKey(event) {
        const current = contextNow();
        if (!current || !event || (event.phase !== "shortcut-override" && event.phase !== "down")) {
            return false;
        }
        if (event.phase === "down") {
            clearPending();
        }
        if (typeof event.key !== "string" || event.alt || event.meta || event.altGraph || !hasTarget(current)
            || current.insertionMode === true) {
            return false;
        }
        const action = durationFor(event.key, Boolean(event.ctrl), Boolean(event.shift), Boolean(event.keypad));
        if (!action || (!action.explicitRest && !canUseFixedMidi(current))) {
            return false;
        }
        if (event.phase === "down" && !event.repeat) {
            if (action.explicitRest) {
                write(current, action.duration, { kind: "rest", notes: [] });
            } else {
                fixedDuration = action.duration; // Selecting a duration is not a score edit.
            }
        }
        return true;
    }

    function onMidi(event) {
        const current = contextNow();
        if (!current || !event || !fixedDuration || !canUseFixedMidi(current)
            || !hasTarget(current) || current.insertionMode === true
            || !Number.isInteger(event.channel) || event.channel < 0 || event.channel > 15) {
            return false;
        }
        if (event.kind === "control-change" && (event.controller === 120 || event.controller === 123)) {
            clearPending();
            return true;
        }
        if ((event.kind !== "note-on" && event.kind !== "note-off")
            || !Number.isInteger(event.pitch) || event.pitch < 0 || event.pitch > 127) {
            return false;
        }
        if (event.kind === "note-off" || event.velocity === 0) {
            return true; // Releases never add or remove pitches from the captured onset batch.
        }
        if (!Number.isInteger(event.velocity) || event.velocity < 1 || event.velocity > 127) {
            return false;
        }
        if (!pending) {
            const batch = { entryToken: current.entryToken, channels: new Map(), timer: null };
            pending = batch;
            batch.timer = host.armTimer(chordWindowMs, () => flush(batch));
            if (batch.timer == null) {
                pending = null;
                return false; // No timer lease: this event remains native.
            }
        }
        pending.channels.set(event.channel * 128 + event.pitch, { pitch: event.pitch, velocity: event.velocity });
        return true;
    }

    function onInputReset(reason) {
        if (reason === "pointer" || reason === "port-change" || reason === "entry-moved"
            || reason === "native-fallback" || reason === "all-notes-off") {
            clearPending(); // Target rerouting or port changes do not erase the selected duration.
        } else {
            reset(); // Focus, Escape, profile change, and score/view/lease end.
        }
    }

    function close() {
        closed = true;
        reset();
    }

    return Object.freeze({ onKey, onMidi, onInputReset, close });
}

exports = { createSession, durationFor, classifyBatch, chordWindowMs };
