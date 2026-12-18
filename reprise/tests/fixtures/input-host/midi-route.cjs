// SPDX-License-Identifier: GPL-3.0-only
"use strict";

// Unwired reference model. One physical port epoch, one serial UI dispatcher.
function createMidiRoute(stock, nativeIsIdle) {
    const notes = new Map();
    let lease = null;
    let stockHeld = 0;
    let blockedPort = false;

    function reset(owner, reason) {
        try {
            owner?.onInputReset?.(reason);
        } catch {
            // Callback failures never replace native delivery.
        }
    }

    function revoke(reason) {
        const previous = lease;
        lease = null;
        reset(previous?.owner, reason);
    }

    function acquire(owner) {
        if (!owner || typeof owner.onMidi !== "function" || blockedPort || lease || stockHeld || !nativeIsIdle()) return false;
        lease = { owner };
        return true;
    }

    function offer(record, event) {
        try {
            return record.owner.onMidi(event) === true;
        } catch {
            revoke("callback-error");
            return false;
        }
    }

    function route(raw, event) {
        const normalized = event && Number.isInteger(event.channel)
            && event.channel >= 0 && event.channel <= 15;
        if (!normalized) return stock(raw);

        // Stock must still see controllers (pedal, remote panic etc.).
        // Don't erase held ownership on CC: a physical NoteOff may still arrive.
        if (event.kind === "control-change") {
            if (event.controller === 120 || event.controller === 123) {
                reset(lease?.owner, "all-notes-off");
            }
            return stock(raw);
        }

        const on = event.kind === "note-on" && Number.isInteger(event.velocity)
            && event.velocity > 0 && event.velocity <= 127;
        const off = event.kind === "note-off" || (event.kind === "note-on" && event.velocity === 0);
        if ((!on && !off) || !Number.isInteger(event.pitch) || event.pitch < 0 || event.pitch > 127) {
            return stock(raw);
        }

        const key = event.channel * 128 + event.pitch;
        const prior = notes.get(key);
        if (prior) {
            if (off) {
                notes.delete(key);
                if (!prior.owner) --stockHeld;
            }
            if (!prior.owner) return stock(raw);
            if (prior.owner === lease && !offer(prior.owner, event) && on) {
                reset(lease?.owner, "native-fallback");
            }
            return "captured"; // A paired release must not create/stop a native note.
        }

        // Without tracked ownership, an off is always native (tool can start mid-stream).
        if (off) return stock(raw);

        const owner = lease;
        if (owner && !stockHeld && nativeIsIdle() && offer(owner, event)) {
            notes.set(key, { owner });
            return "captured";
        }

        // Returning to stock cancels any timed batch before native can change the target.
        if (lease) reset(lease?.owner, "native-fallback");
        notes.set(key, { owner: null });
        ++stockHeld;
        return stock(raw);
    }

    // Only the adapter may attest that stock flushed queued/sounding notes and the
    // old physical source provably cannot deliver anything into the new epoch.
    function replacePort(epochEndedAndStockDrained) {
        revoke("port-change");
        blockedPort = epochEndedAndStockDrained !== true;
        if (blockedPort) return false;
        notes.clear();
        stockHeld = 0;
        return true;
    }

    return { acquire, revoke, route, replacePort };
}

module.exports = { createMidiRoute };
