// SPDX-License-Identifier: GPL-3.0-only

// Staged policy only. No app callback registers this yet. The input capability
// must supply the physical Caps Lock toggle for the owning Windows view, not
// infer it from letter case, Shift, text, or the generic numeric demo map.
function createAlphabeticPitchPolicy() {
    const rows = ["ZXCVBNM", "ASDFGHJ", "QWERTYU"];
    let register = 0;

    function reset() { register = 0; }

    function onKey(event, context) {
        if (!event || !context || context.active !== true || context.windows !== true
            || context.finaleProfile !== true || context.capsLock !== true || context.midiMode !== false
            || event.plain !== true || event.keypad || (event.phase !== "override" && event.phase !== "press")
            || typeof event.key !== "string" || event.key.length !== 1) return false;

        if (event.key === "I" || event.key === "K" || event.key === ",") {
            if (event.phase === "press" && !event.repeat) {
                register = event.key === "I" ? -1 : event.key === "," ? 1 : 0;
            }
            return true; // Register selects an octave, not a score operation.
        }
        for (let row = 0; row < rows.length; ++row) {
            const degree = rows[row].indexOf(event.key);
            if (degree >= 0) {
                if (event.phase === "override" || event.repeat) return true;
                return { kind: "select-displayed-diatonic-step", offset: (row - 1 + register) * 7 + degree };
            }
        }
        return false;
    }

    return Object.freeze({ onKey, reset });
}

exports = { createAlphabeticPitchPolicy };
