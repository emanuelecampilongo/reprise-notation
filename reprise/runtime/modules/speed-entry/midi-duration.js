// SPDX-License-Identifier: GPL-3.0-only
// Bridge contract implementation for a verified physical note lease. This
// module is not installed until the physical/native withdrawal gates exist.
const timing = require("./session.js");

function createMidiDurationPolicy(host) {
    let source = "", lease = "", duration = null, pending = null;
    const held = new Map();

    function clearBatch() {
        const batch = pending;
        pending = null;
        if (batch) host.cancelTimer(batch.timer);
    }
    function reset() {
        clearBatch();
        held.clear();
        duration = null;
        lease = "";
        source = "";
    }
    function context() {
        const current = host.inputContext();
        if (!current || current.active !== true || current.eligible !== true
            || current.windows !== true || current.finaleProfile !== true
            || current.midiOptIn !== true || current.midiInputEnabled !== true
            || current.midiPitchMode !== "concert" // This typed writer accepts concert pitches only.
            || current.insertionMode === true || typeof current.source !== "string" || !current.source
            || typeof current.lease !== "string" || !current.lease
            || typeof current.generation !== "string" || !current.generation) {
            reset();
            return null;
        }
        if (source !== current.source || lease !== current.lease) {
            reset();
            source = current.source;
            lease = current.lease;
        }
        if (!current.capsLock) duration = null;
        if (pending && (!duration || pending.generation !== current.generation)) clearBatch();
        return current;
    }
    function write(current, length, entry) {
        if (typeof current.entryToken !== "string" || !current.entryToken) return false;
        // The narrow native writer independently validates this one-use
        // token and target. No held state or late timer conveys authority.
        return host.requestEntry(current.entryToken, {kind:entry.kind, duration:length, notes:entry.notes, advance:"end"});
    }
    function flush(batch) {
        if (pending !== batch) return;
        const current = context();
        if (!current || pending !== batch || !duration) return;
        pending = null;
        const entry = timing.classifyBatch(batch.notes);
        if (entry) write(current, duration, entry);
    }
    function onKey(event) {
        const current = context();
        if (!current || !event || (event.phase !== "shortcut-override" && event.phase !== "down")
            || event.alt || event.meta || event.altGraph) return false;
        if (event.phase === "down" && !event.repeat) clearBatch();
        const length = timing.durationFor(event.key, Boolean(event.ctrl), Boolean(event.shift), Boolean(event.keypad));
        if (!length) return false;
        if (event.phase !== "down" || event.repeat) return true;
        if (length.explicitRest) {
            write(current, length.duration, {kind:"rest", notes:[]});
        } else if (current.capsLock) {
            duration = length.duration;
        } else {
            // Held mode historically treats an empty hand as a rest and
            // never uses the tap-mode chromatic-triple rest gesture.
            write(current, length.duration, timing.classifyBatch(held, false) || {kind:"rest", notes:[]});
        }
        return true;
    }
    function onMidi(event) {
        const current = context();
        if (!current || !event || event.source !== current.source || event.lease !== current.lease
            || !Number.isInteger(event.pitch) || event.pitch < 0 || event.pitch > 127
            || !Number.isInteger(event.channel) || event.channel < 0 || event.channel > 15
            || !Number.isInteger(event.velocity) || event.velocity < 0 || event.velocity > 127) return false;
        const key = event.channel * 128 + event.pitch;
        if (!event.velocity) {
            held.delete(key);
            return true;
        }
        const note = {pitch:event.pitch, velocity:event.velocity};
        if (current.capsLock && duration) {
            if (!pending) {
                const batch = {generation:current.generation, notes:new Map(), timer:null};
                batch.timer = host.armTimer(timing.chordWindowMs, () => flush(batch));
                if (batch.timer == null) return false;
                pending = batch;
            }
            pending.notes.set(key, note);
        }
        held.set(key, note);
        return true;
    }
    // Called even if the departing view never sees another event.
    // Controllers stay native. A port, focus, remote, or fallback edge is
    // exposed only as lifecycle invalidation, not a raw MIDI event.
    return Object.freeze({onKey, onMidi, onInputReset:reset});
}

exports = {createMidiDurationPolicy};
