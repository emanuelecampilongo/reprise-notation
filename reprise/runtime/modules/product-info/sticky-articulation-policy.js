// SPDX-License-Identifier: GPL-3.0-only
// Finale's toggle/choose behavior, isolated from the engraving implementation.
// Host owns the generic native-input lease and must revoke it when its
// notation, mode or active profile changes.
function createStickyArticulation(host) {
    let pending = null;
    let counter = 0;

    function reset() {
        pending = null;
        if (host.active()) host.release();
    }

    function key(input) {
        if (!input.eligible) return false; // reset() is driven by actual exit, not dry-run.
        const commit = input.phase === "press" && !input.repeat;
        if (input.phase !== "override" && input.phase !== "press") return false;
        // The adapter derives isTrigger from an exact logical/physical chord
        // and focus checks. It must not synthesize keypad events.
        if (input.isTrigger) {
            if (commit) {
                if (host.active()) {
                    reset();
                } else if (pending === null) {
                    pending = { id: ++counter, chooser: false };
                }
            }
            return true;
        }
        if (!pending || pending.chooser || !input.plain) return false;
        if (input.key === "Escape") {
            if (commit) pending = null;
            return true;
        }
        if (input.key === "Return" || input.key === "Enter") {
            if (commit) {
                const id = pending.id;
                pending.chooser = true;
                if (!host.openChooser(id) && pending?.id === id) pending = null;
            }
            return true;
        }
        if (input.keypad || !/^[A-Z0-9]$/.test(input.key)) return false;
        if (commit) {
            const mark = host.assignment(input.key);  // current MetaTool preferences
            if (mark && mark.kind === "articulation" && host.acquire(mark.code)) pending = null;
        }
        // While awaiting a MetaTool letter, invalid keys must not write notes.
        return true;
    }

    function acceptChooser(id, code) {
        if (!pending || pending.id !== id || !pending.chooser) return false;
        pending = null;
        return typeof code === "string" && code !== "" && host.acquire(code);
    }

    function cancelChooser(id) {
        if (pending?.id === id && pending.chooser) pending = null;
    }

    return { key, reset, acceptChooser, cancelChooser };
}

exports = { createStickyArticulation };
