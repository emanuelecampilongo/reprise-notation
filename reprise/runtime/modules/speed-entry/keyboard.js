// SPDX-License-Identifier: GPL-3.0-only

// Deliberately small demo binding, not a claim of Finale key parity.
// Every mapping and the cursor decision belongs to this bundle, not the host.
const defaults = Object.freeze({
    "5": { kind: "single-note", denominator: 4, pitches: [60], advance: "end" },
    "4": { kind: "chord", denominator: 8, pitches: [60, 64, 67], advance: "end" },
    "R": { kind: "rest", denominator: 16, pitches: [], advance: "end" }
});

function rhythmKey(phase, key, plain, keypad, repeat, eligible, token, settings, layoutBracket) {
    if (!eligible || keypad || (phase !== "override" && phase !== "press")) return false;
    // Historical Speed Entry aliases: move one measure, keep staff and voice.
    if (key === "[" || key === "]") {
        if ((!plain && layoutBracket !== true) || (settings && settings.measureNavigation === false)) return false;
        if (phase === "override" || repeat) return true;
        if (typeof token !== "string" || !token) return false;
        return { token, kind: "measure-move", direction: key === "[" ? "previous" : "next" };
    }
    if (!plain || !/^[A-Z0-9]$/.test(key)) return false;
    const configured = settings && settings.rhythmicKeys;
    const bindings = configured && typeof configured === "object" && !Array.isArray(configured) ? configured : defaults;
    if (!Object.prototype.hasOwnProperty.call(bindings, key)) return false;
    const action = bindings[key];
    if (!action || (action.pitches === undefined) === (action.displayedSteps === undefined)) return false;
    const spelled = action.displayedSteps !== undefined;
    const notes = spelled ? action.displayedSteps : action.pitches;
    if (!action || !["single-note", "chord", "rest"].includes(action.kind)
        || ![1, 2, 4, 8, 16, 32, 64, 128].includes(action.denominator)
        || !Array.isArray(notes) || new Set(notes).size !== notes.length
        || notes.some(p => !Number.isInteger(p) || p < (spelled ? -128 : 0) || p > (spelled ? 128 : 127))
        || (action.kind === "single-note" && notes.length !== 1)
        || (action.kind === "rest" && notes.length !== 0)
        || (action.kind === "chord" && (notes.length < 2 || notes.length > 128))
        || (action.advance !== "end" && action.advance !== "stay")) return false;
    if (phase === "override" || repeat) return true;
    if (typeof token !== "string" || !token) return false;
    return {
        token,
        kind: action.kind,
        duration: { numerator: 1, denominator: action.denominator, dots: 0 },
        notes: notes.map(value => spelled ? ({ displayedStep: value, velocity: 0 }) : ({ pitch: value, velocity: 0 })),
        advance: action.advance
    };
}

// Existing extension sessions require pointer exports; this bundle takes no pointer input.
function begin() { return false; }
function move() {}
function finish() {}
exports = { begin, move, finish, rhythmKey };
