// SPDX-License-Identifier: GPL-3.0-only
// The host samples only its current dispatched event.
const durations = { "1":64, "2":32, "3":16, "4":8, "5":4, "6":2, "7":1, "8":1 };
const accidentals = { X:"double-sharp", S:"sharp", N:"natural", F:"flat", V:"double-flat" };
const shifted = { "!":"1", "@":"2", "#":"3", "$":"4", "%":"5", "^":"6", "&":"7", "*":"8" };
function accidentalEditRequest(e, c) {
    if (e.ctrl || e.alt || e.altGraph || e.meta) return false;
    let accidental = "";
    if ((e.key === "+" || e.key === "-") && (e.plain || e.shift || e.keypad))
        accidental = e.key === "+" ? "raise-half-step" : "lower-half-step";
    else if (e.shift && !e.keypad && (e.key === "S" || e.key === "F"))
        accidental = e.key === "S" ? "raise-half-step" : "lower-half-step";
    else if (e.plain && !e.keypad && !e.shift && Object.prototype.hasOwnProperty.call(accidentals, e.key))
        accidental = accidentals[e.key];
    if (!accidental) return false;
    if (e.phase === "override" || e.repeat) return true;
    if (typeof c.token !== "string" || !c.token) return false;
    const request = {token:c.token, kind:"set-accidental", accidental};
    if (accidental === "natural") request.omitRedundantNatural = true;
    if (Number.isInteger(c.displayedStep)) request.displayedStep = c.displayedStep;
    return request;
}
function dotEditRequest(e, c) {
    if (e.key !== "." || (!e.plain && !e.keypad) || e.ctrl || e.shift || e.alt || e.altGraph || e.meta
        || (e.phase !== "override" && e.phase !== "press")) return false;
    if (e.phase === "override" || e.repeat) return true;
    // A recognized dot without a valid timed entry is a no-op, not a
    // native pending-duration toggle. Simple Entry retains its own policy.
    if (!Number.isInteger(c.entryDots) || c.entryDots < 0
        || !Number.isInteger(c.baseNumerator) || c.baseNumerator <= 0
        || !Number.isInteger(c.baseDenominator) || c.baseDenominator <= 0) return true;
    if (typeof c.token !== "string" || !c.token) return false;
    // Speed Entry adds one dot each time; the native typed duration API
    // admits up to three. A further key is consumed, not replayed natively.
    if (c.entryDots >= 3 || c.entryHasTuplet) return true;
    return {token:c.token, kind:"lengthen-entry-over-rests",
        duration:{numerator:c.baseNumerator, denominator:c.baseDenominator, dots:c.entryDots + 1}};
}
function createTransientEntryPolicy(alpha) {
    let scope = "", generation = "", step = null, pending = "", pointerStep = null, insertMode = false;
    function reset(preservePointer) {
        scope = ""; generation = ""; step = null; pending = "";
        if (preservePointer !== true) { pointerStep = null; insertMode = false; }
        alpha.reset();
    }
    function insertToggleKey(e) {
        if (!e || e.alt || e.altGraph || e.meta || e.ctrl || (e.phase !== "override" && e.phase !== "press")
            || !((!e.keypad && e.plain && e.key === "Insert") || (e.keypad && e.shift && e.key === "0"))) return false;
        if (e.phase === "press" && !e.repeat) insertMode = !insertMode;
        return true;
    }
    function insertionActive() { return insertMode; }
    function setPointerStep(value) { pointerStep = Number.isInteger(value) ? value : null; step = pointerStep; }
    function pitchStep() { return step === null ? pointerStep : step; }
    function entryResult(token, before, after) {
        if (!pending || token !== pending || before !== generation) return;
        pending = "";
        if (typeof after !== "string" || !after) { reset(); return; }
        generation = after;
    }
    function onKey(e, c) {
        if (!c || c.active !== true || c.windows !== true || c.finaleProfile !== true || c.midiMode !== false
            || typeof c.scope !== "string" || !c.scope || typeof c.generation !== "string" || !c.generation) {
            reset();
            return false;
        }
        if (scope !== c.scope || generation !== c.generation) {
            reset(true); scope = c.scope; generation = c.generation; step = pointerStep;
        }
        if (!e || (e.phase !== "override" && e.phase !== "press")) return false;
        if (insertToggleKey(e)) return true;
        // A receipt can acknowledge only the request returned by this callback.
        pending = "";
        if (step !== null && e.plain && !e.keypad && (e.key === "Up" || e.key === "Down")) {
            // Moving the crossbar does not edit the score. Honor repeat here
            // without repeating any of the rhythmic writes below.
            if (e.phase === "press") step = Math.min(39, Math.max(-35, step + (e.key === "Up" ? 1 : -1)));
            return true;
        }
        const operator = alpha.onKey(e, c);
        if (operator) {
            if (operator.kind === "select-displayed-diatonic-step") step = operator.offset;
            return true;
        }

        if (e.alt || e.altGraph || e.meta) return false;
        const dot = dotEditRequest(e, c);
        if (dot) return dot;
        if (e.plain && !e.keypad && !e.ctrl && !e.shift
            && (e.key === "Backspace" || e.key === "Return" || e.key === "Enter")) {
            if (e.phase === "override" || e.repeat) return true;
            if (typeof c.token !== "string" || !c.token) return false;
            if (e.key === "Backspace") {
                if (!c.entryIsChord) return true;
                return step === null
                    ? {token:c.token, kind:"replace-cursor-chord-with-rest", mode:"singleton-chord"}
                    : {token:c.token, kind:"edit-cursor-chord-pitch", mode:"remove", displayedStep:step};
            }
            if (step === null) return true;
            if (c.entryIsChord) return {token:c.token, kind:"edit-cursor-chord-pitch", mode:"add", displayedStep:step};
            if (c.entryIsRest && Number.isInteger(c.baseNumerator) && c.baseNumerator > 0
                && Number.isInteger(c.baseDenominator) && c.baseDenominator > 0 && Number.isInteger(c.entryDots)) {
                return {token:c.token, kind:"single-note", duration:{numerator:c.baseNumerator,
                    denominator:c.baseDenominator, dots:c.entryDots}, notes:[{displayedStep:step, velocity:0}], advance:"stay"};
            }
            return true;
        }
        // The historical letter picker gets first refusal (Caps Lock on).
        // Without a staged degree the host may resolve only a singleton chord.
        const accidental = accidentalEditRequest(e, {token:c.token, displayedStep:step});
        if (accidental) return accidental;
        // The verified Italian aliases refer to the same physical duration.
        // Insert mode decides whether they move existing entries.
        const wholeAtCrossbar = !e.keypad && !e.ctrl && e.rowDigit === "7" && e.shiftedSlashRowDigit === "7"
            && ((e.plain && e.key === "7") || (e.shift && (e.key === "/" || e.key === "7")));
        const digit = wholeAtCrossbar ? "7" : e.shift && e.ctrl && !e.keypad ? (e.rowDigit || shifted[e.key] || e.key) : e.key;
        const shortest = digit === "0" && e.ctrl === true && !e.shift;
        const rest = e.ctrl === true && e.shift === true && !e.keypad && digit !== "8";
        if (!shortest && !Object.prototype.hasOwnProperty.call(durations, digit)) return false;
        if (!wholeAtCrossbar && !shortest && !rest && (e.ctrl || e.shift || (!e.plain && !e.keypad))) return false;
        // No guessed pitch when the native cursor invalidated our transient selection.
        // A staged pitch still fills a rest; a duration key alone edits the
        // existing rest. Full-measure rests never appear as timed entries.
        const hasBase = Number.isInteger(c.baseNumerator) && c.baseNumerator > 0
            && Number.isInteger(c.baseDenominator) && c.baseDenominator > 0;
        const occupied = c.entryIsChord === true || c.entryIsRest === true;
        if (insertMode && occupied) {
            if (e.phase === "override" || e.repeat || !c.token || (!rest && step === null)) return true;
            const duration = {numerator:digit === "8" ? 2 : 1, denominator:shortest ? 128 : durations[digit], dots:0};
            // No silent fallback when this bounded native operation cannot preserve the music.
            if (duration.numerator !== 1 || duration.denominator > 64) return true;
            return {kind:"offer-rhythmic-insertion", file:"InsertRhythm.qml", title:"Insert rhythmic entry",
                entry:{token:c.token, kind:rest ? "rest" : "single-note", duration,
                    notes:rest ? [] : [{displayedStep:step, velocity:0}], advance:"end"}};
        }
        const retime = !rest && hasBase && (c.entryIsChord === true || (c.entryIsRest === true && step === null));
        if (!rest && !retime && step === null) return wholeAtCrossbar;
        if (e.phase === "override" || e.repeat) return true;
        if (typeof c.token !== "string" || !c.token) return false;
        if (retime) {
            const n = digit === "8" ? 2 : 1, d = shortest ? 128 : durations[digit];
            const factor = 2 ** (c.entryDots || 0);
            const longer = n * c.baseDenominator * factor > c.baseNumerator * d * (2 * factor - 1);
            return {token:c.token, kind:longer ? "lengthen-entry-over-rests" : "shorten-entry",
                duration:{numerator:n, denominator:d, dots:0}};
        }
        pending = c.token;

        return {
            token: c.token, kind: rest ? "rest" : "single-note",
            duration: { numerator: digit === "8" ? 2 : 1, denominator: shortest ? 128 : durations[digit], dots: 0 },
            notes: rest ? [] : [{ displayedStep: step, velocity: 0 }], advance: "end"
        };
    }
    return Object.freeze({onKey,reset,entryResult,setPointerStep,pitchStep,insertToggleKey,insertionActive});
}
exports = {createTransientEntryPolicy, dotEditRequest, accidentalEditRequest};
