// SPDX-License-Identifier: GPL-3.0-only
const createAlphabeticPitchPolicy = require("./alphakey-policy.js").createAlphabeticPitchPolicy;
const { createTransientEntryPolicy, dotEditRequest, accidentalEditRequest } = require("./transient-entry-policy.js");
const navigation = require("./measure-navigation.js");
const policy = createTransientEntryPolicy(createAlphabeticPitchPolicy());
let midiLatch = null;
let midiGroups = [];

// A checked preference is the default. The script session captures its own
// setting before Qt asks whether this tool intercepts native pointer input.
function prefersCursorOnlyPointer() {
    try {
        const tools = require("MuseApi.NotationGestures");
        if (tools && typeof tools.scopedToolPreferences === "function")
            return tools.scopedToolPreferences("computer-keyboard.js")?.cursorOnlyPointer !== false;
    } catch (error) {
        // Keep the installed default when the optional host API is unavailable.
    }
    return true;
}
const cursorOnlyPointer = prefersCursorOnlyPointer();

function cursorEditKey(phase, key, plain, keypad, repeat, eligible, token, snapshot) {
    if (!eligible || !snapshot || snapshot.windows !== true || snapshot.alternateModifier
        || (phase !== "override" && phase !== "press")) return false;
    // MIDI entry uses the same scoped engraving operation. It targets the
    // written entry, independent of any currently held key or MIDI latch.
    if (snapshot.heldMidiMode === true && snapshot.entryIsChord === true) {
        const accidental = accidentalEditRequest({phase, key, plain, keypad, repeat,
            ctrl:snapshot.ctrl, shift:snapshot.shift}, {token});
        if (accidental) return accidental;
    }
    let edit;
    let kind = "set-entry-appearance";
    // In computer step-time, H and T belong to different pitch registers.
    const pitchRegister = snapshot.capsLock && !snapshot.heldMidiMode;
    if (key === "*" && !snapshot.ctrl && snapshot.canResetRestOffset === true) {
        edit = {resetRestOffset:true};
    } else if (keypad) {
        return false;
    } else if (plain && ((key === "R" && !pitchRegister) || (snapshot.heldMidiMode && key === "Backspace"))) {
        kind = "replace-cursor-chord-with-rest";
        if (snapshot.entryIsChord === true) edit = {mode:key === "R" ? "entire-chord" : "singleton-chord"};
    } else if (key === "9" && snapshot.ctrl === true && !snapshot.shift
               && snapshot.nativeRhythmicOverride === "Ctrl+9") {
        // Only displace the live stock nonuplet in this lease. An unsupported
        // cursor is a no-op, never an unrelated rhythm edit.
        kind = "cycle-aligned-note-spelling";
        const displayedStep = policy.pitchStep();
        if (snapshot.entryCanCycleSpelling === true && Number.isInteger(displayedStep)) edit = {displayedStep};
    } else if (plain && key === "9") {
        kind = "cycle-note-spelling";
        if (snapshot.entryCanCycleSpelling === true) edit = {both:false};
    } else if ((key === "=" && (plain || (snapshot.shift && !snapshot.ctrl))) || (plain && key === "T" && !pitchRegister)) {
        kind = "set-note-tie-next";
        if (typeof snapshot.entryTiedForward === "boolean") edit = {tied:!snapshot.entryTiedForward};
    } else if (plain && (key === "O" || (key === "H" && !pitchRegister))) {
        if (typeof snapshot.entryVisible === "boolean") edit = {visible:!snapshot.entryVisible};
    } else if (key === "L" && (plain || (snapshot.ctrl === true && !snapshot.shift))) {
        if (typeof snapshot.entryStemUp === "boolean") {
            edit = {stem:snapshot.ctrl ? "auto" : snapshot.entryStemUp ? "down" : "up"};
        }
    } else {
        return false;
    }
    // A recognized key never falls through to a different native edit
    // while Speed Entry owns it (for example Ctrl+L could lock a system).
    if (!edit || phase === "override" || repeat) return true;
    if (typeof token !== "string" || !token) return false;
    // The extension interpreter is QJSEngine; its parser does not accept object spread.
    return Object.assign({token, kind}, edit);
}

function rhythmKey(phase, key, plain, keypad, repeat, eligible, token, settings, layoutBracket, snapshot) {
    const measureMove = key === "[" || key === "]"
        ? navigation.bracketRequest(phase, key, plain, keypad, repeat, eligible, token, settings, layoutBracket)
        : navigation.cursorArrowRequest(phase, key, plain, keypad, repeat, eligible, token, settings, layoutBracket, snapshot);
    if (measureMove) {
        if (typeof measureMove === "object") {
            // Even a boundary no-op clears a staged degree or queued pitch
            // from before the explicit navigation.
            policy.reset(true);
            midiLatch = null;
            midiGroups = [];
        }
        return measureMove;
    }
    const cursorEdit = !layoutBracket && cursorEditKey(phase, key, plain, keypad, repeat, eligible, token, snapshot);
    if (cursorEdit) {
        if (typeof cursorEdit === "object") {
            midiLatch = null;
            midiGroups = [];
        }
        return cursorEdit;
    }
    if (snapshot && snapshot.heldMidiMode === true) {
        if (eligible && snapshot.windows === true && !layoutBracket && !snapshot.alternateModifier
            && snapshot.capsLock === false && Array.isArray(snapshot.heldMidiPitches)
            && policy.insertToggleKey({phase, key, plain, keypad, repeat, ctrl:snapshot.ctrl, shift:snapshot.shift})) {
            if (phase === "press" && !repeat) {
                midiLatch = null;
                midiGroups = [];
            }
            return true;
        }
        // Editing the current duration needs no MIDI key held. Discard a
        // pending MIDI batch on a committed retime, just as the host does.
        if (eligible && snapshot.windows === true && !layoutBracket && !snapshot.alternateModifier
            && (phase === "override" || phase === "press")) {
            const dot = dotEditRequest({phase, key, plain, keypad, repeat, ctrl:snapshot.ctrl, shift:snapshot.shift},
                {token, entryDots:snapshot.entryDots, baseNumerator:snapshot.entryBaseNumerator,
                    baseDenominator:snapshot.entryBaseDenominator});
            if (dot) {
                if (typeof dot === "object") {
                    midiLatch = null;
                    midiGroups = [];
                }
                return dot;
            }
        }
        return heldMidiKey(phase, key, plain, keypad, repeat, eligible, token, snapshot);
    }
    if (!snapshot || snapshot.windows !== true) { policy.reset(); return false; }
    // Arming this specific menu action opts into just the historical computer workflow.
    return policy.onKey({phase, key, plain, keypad, repeat, ctrl:snapshot.ctrl === true, shift:snapshot.shift === true,
        alt:snapshot.alternateModifier === true, rowDigit:snapshot.rowDigit, shiftedSlashRowDigit:snapshot.shiftedSlashRowDigit}, {
        active:eligible, windows:true, capsLock:snapshot.capsLock === true,
        finaleProfile:true, midiMode:false, scope:"armed-view", generation:snapshot.generation, token,
        entryIsChord:snapshot.entryIsChord === true, entryIsRest:snapshot.entryIsRest === true,
        entryDots:snapshot.entryDots,
        baseNumerator:snapshot.entryBaseNumerator, baseDenominator:snapshot.entryBaseDenominator
    });
}
const heldDurations = {"1":64,"2":32,"3":16,"4":8,"5":4,"6":2,"7":1,"8":1};
const shiftDigits = {"!":"1","@":"2","#":"3","$":"4","%":"5","^":"6","&":"7","*":"8"};
function heldMidiKey(phase, key, plain, keypad, repeat, eligible, token, snapshot) {
    if (!eligible || snapshot.alternateModifier || (phase !== "override" && phase !== "press")) return false;
    if (keypad && (snapshot.ctrl || snapshot.shift)) return false;
    const restModifier = snapshot.ctrl === true && snapshot.shift === true;
    const shortest = key === "0" && snapshot.ctrl === true && !snapshot.shift;
    const italianWhole = !keypad && !snapshot.ctrl && snapshot.shift && snapshot.rowDigit === "7"
        && snapshot.shiftedSlashRowDigit === "7" && (key === "/" || key === "7");
    const digit = italianWhole ? "7" : restModifier ? (snapshot.rowDigit || shiftDigits[key] || key) : key;
    if (restModifier && digit === "8") return false;
    if (!shortest && !Object.prototype.hasOwnProperty.call(heldDurations, digit)) return false;
    if (!italianWhole && !shortest && !restModifier && ((!plain && !keypad) || snapshot.ctrl || snapshot.shift)) return false;
    if (phase === "override" || repeat) return true;
    const snapshotNotes = snapshot.heldMidiPitches;
    if (!token || !snapshotNotes || !Number.isInteger(snapshotNotes.length) || snapshotNotes.length > 128) return true;
    const duration = {numerator:digit === "8" ? 2 : 1, denominator:shortest ? 128 : heldDurations[digit], dots:0};
    midiLatch = null;
    midiGroups = [];
    if (!restModifier && snapshot.capsLock === true) {
        midiLatch = duration;
        return {token, kind:"latch-midi-duration"};
    }
    const pitches = restModifier ? [] : Array.from(snapshotNotes, note => ({pitch:note.pitch, velocity:note.velocity}));
    const entry = midiEntryRequest(token, duration, pitches);
    if (snapshot.capsLock === false && policy.insertionActive() && (snapshot.entryIsChord || snapshot.entryIsRest)) {
        // Classical held MIDI uses the held notes, or a rest with no held
        // notes. Fixed/Caps Lock batches do not enter this workflow.
        if (restModifier || duration.numerator !== 1 || duration.denominator > 64) return true;
        return {kind:"offer-rhythmic-insertion", file:"InsertRhythm.qml", title:"Insert rhythmic entry", entry};
    }
    return entry;
}
function midiEntryRequest(token, duration, notes) {
    return {token, kind:notes.length === 0 ? "rest" : notes.length === 1 ? "single-note" : "chord",
        duration, notes, advance:"end"};
}
const MIDI_GROUP_MS = 35;
function fixedMidiBatch(presses, now, token) {
    if (!midiLatch || !token) return false;
    for (const press of Array.from(presses)) {
        const previous = midiGroups[midiGroups.length - 1];
        const fromStart = previous ? (press.tick - previous.tick) >>> 0 : MIDI_GROUP_MS + 1;
        if (previous && fromStart <= MIDI_GROUP_MS) {
            previous.notes.set(press.pitch, Math.max(previous.notes.get(press.pitch) || 0, press.velocity));
        } else {
            // Complete native onsets only. Key releases do not change this
            // group. Driver timestamps define which notes belong together.
            midiGroups.push({tick:press.tick, firstPoll:now, notes:new Map([[press.pitch, press.velocity]])});
        }
    }
    if (!midiGroups.length) return false;
    if (midiGroups.length === 1 && now - midiGroups[0].firstPoll < MIDI_GROUP_MS) return true;
    const notes = Array.from(midiGroups.shift().notes, ([pitch, velocity]) => ({pitch, velocity})).sort((a, b) => a.pitch - b.pitch);
    // In fixed mode exactly three contiguous MIDI pitches mean an explicit
    // rest. Held mode and ordinary triads do not use that rule.
    const rest = notes.length === 3 && notes[1].pitch === notes[0].pitch + 1 && notes[2].pitch === notes[0].pitch + 2;
    return midiEntryRequest(token, midiLatch, rest ? [] : notes);
}
let startingPoint = null;
let startDrag = false;
let startWithMidi = false;
function begin(host, x, y, doublePress, option) {
    startWithMidi = option === "held-midi";
    startingPoint = null;
    startDrag = false;
    if (doublePress) return false;
    const capture = typeof host.captureInputPosition === "function" ? host.captureInputPosition(x, y)
        : typeof host.captureStaffMeasureRhythm === "function" && host.captureStaffMeasureRhythm(x, y);
    if (!capture && !host.captureStart(x, y, 7, true)) return false;
    startingPoint = {x, y};
    return true;
}
function move(host, x, y) {
    if (startingPoint && Math.abs(x - startingPoint.x) + Math.abs(y - startingPoint.y) >= host.platformDragDistance())
        startDrag = true;
}
function finish(host, x, y) {
    move(host, x, y);
    if (startingPoint && !startDrag && host.enterNoteInputAtCapturedPosition(startWithMidi)) {
        policy.setPointerStep(host.displayedStepAt(y));
    }
    startingPoint = null;
}

// All geometry and visual choices specific to this tool are owned here.
function inputOverlay(g) {
    const sp = g.staffSpace, w = g.measureWidth, l = g.measureLeft;
    const t = g.entryTop - 2 * sp, h = g.entryHeight + 4 * sp;
    const x = g.entryX, ink = 0.11 * sp;
    const marks = [[l,t,w,ink], [l,t+h-ink,w,ink], [l,t,ink,h],
        [l+w-ink,t,ink,h], [x,t,ink,h]];
    const pitch = policy.pitchStep();
    if (Number.isInteger(pitch)) {
        const y = g.referencePitchY - g.diatonicStepHeight * pitch;
        marks.push([x - 0.53 * sp, y - 0.10 * sp, 1.17 * sp, 0.20 * sp]);
    }
    return marks;
}

exports = {
    begin, move, finish, inputOverlay, pointerInNoteInput:cursorOnlyPointer,
    noteInputPointerPolicy:cursorOnlyPointer ? "cursor-only" : "native",
    usesScopedKeyboardState:true, rhythmKey,
    fixedMidiCancelKeys:["CapsLock"],
    scopedRhythmicNativeOverrides:{"Ctrl+9":"command://notation/add-nonuplet"},
    fixedMidiBatch, rhythmicEntryResult:policy.entryResult,
    inputReset:()=>{ startingPoint = null; midiLatch = null; midiGroups = []; policy.reset(); }
};
