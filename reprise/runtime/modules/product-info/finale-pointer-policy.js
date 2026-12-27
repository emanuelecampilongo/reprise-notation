// SPDX-License-Identifier: GPL-3.0-only
// Policy only. The native host supplies a per-view, revocable lease and
// an exact effective shortcut lookup. No key is synthesized here.
const spaceModes = {
    plain: {name:"play-all", fallback:"play"},
    shift: {name:"play-staff", fallback:"play-selection"},
    ctrl: {name:"scrub-all", fallback:"pause-and-select"},
    "ctrl-shift": {name:"scrub-staff", fallback:""}
};

// The profile admits its own physical playback key and fallback policy.
// The host validates that any requested fallback still owns the live sequence.
const profilePlaybackKeys = ["Space"];
const profileSelectionActivationKeys = ["Return", "Enter"];
const profileSelectionEntrySequences = Array.from({length:8}, (_, i) => "Num+" + (i + 1));
function profilePlaybackBinding(input) {
    if (!profilePlaybackKeys.includes(input.key)) return null;
    const spec = Object.prototype.hasOwnProperty.call(spaceModes, input.modifiers)
        ? spaceModes[input.modifiers] : null;
    if (!spec || (input.noteEntry && !spec.name.startsWith("scrub"))) return null;
    return spec.fallback;
}

const { resolveShortcut } = require("./score-shortcuts.js");
const { selectedTabEdit } = require("./selected-tab-edit.js");
const BeamPolicy = require("./finale-beam-policy.js");
const { toggleBackwardTie } = require("./backward-tie.js");
const { editTieDirection } = require("./tie-direction.js");

function behaviorEnabled(settings, id) { return settings?.finaleBehaviors?.[id] !== false; }

function selectionToolFor(type) {
    const art = ["Articulation", "Ornament", "Fermata", "Fingering", "Arpeggio", "TremoloSingleChord", "ChordLine"];
    const expression = ["Dynamic", "Tempo", "StaffText", "Expression", "PlayTechAnnotation"];
    const shape = ["SlurSegment", "HairpinSegment", "OttavaSegment", "TrillSegment", "LetRingSegment",
        "VibratoSegment", "PalmMuteSegment", "TextLineSegment", "PedalSegment", "GlissandoSegment", "GradualTempoChangeSegment"];
    return art.includes(type) ? "metatools-select-articulation-tool"
        : expression.includes(type) ? "metatools-select-expression-tool"
        : shape.includes(type) ? "smart-slur-select-tool" : "";
}

// The bridge only offers a focused, unarmed score with one selected element
// and no competing native shortcut. Plugin-specific user shortcuts also win.
function profileSelectionActivation(input) {
    if (!profileSelectionActivationKeys.includes(input.base)
        || !behaviorEnabled(input.settings, "selectionDoubleClick")
        || resolveShortcut(input.settings, input.physical, "score")
        || resolveShortcut(input.settings, input.base, "score")) return null;
    if (input.type === "Note" || input.type === "Chord") return {kind:"start-note-input"};
    const code = selectionToolFor(input.type);
    return code ? {kind:"dispatch-selection", code} : null;
}

// Selection is the named profile's unarmed pointer state. The first click,
// unrecognised elements, and native drag/copy gestures keep their own routing.
function createSelectionPointer() {
    let press = null;
    function begin(port, x, y, doublePress, modifiers) {
        press = null;
        if (modifiers !== "plain" || typeof port.selectionHitType !== "function"
            || !behaviorEnabled(port.storedSettings(), "selectionDoubleClick")) return false;
        if (!doublePress) {
            port.rememberMeasureSurfaceSelectionAt(x, y);
            return false; // Read before the view handles or collapses a range.
        }
        const type = port.selectionHitType(x, y);
        const action = selectionToolFor(type);
        if (!action && type !== "Note" && type !== "Measure") return false;
        press = {x, y, type, action, cancelled:false};
        return true;
    }
    function move(port, x, y, modifiers) {
        if (!press) return false;
        if (modifiers !== "plain" || Math.abs(press.x-x) + Math.abs(press.y-y) >= port.platformDragDistance())
            press.cancelled = true;
        return true;
    }
    function finish(port, x, y, modifiers) {
        if (!move(port, x, y, modifiers)) return false;
        const {x: pressX, y: pressY, type, action, cancelled} = press;
        press = null;
        if (cancelled || port.selectionHitType(x, y) !== type) return true;
        if (action) return port.selectHitElement(x, y, type) ? action : true;
        if (type === "Note") port.startNoteInputAtNotehead(x, y);
        if (type === "Measure") port.selectMeasureSurfaceAt(pressX, pressY, x, y, true, true);
        return true;
    }
    return {begin, move, finish, reset() { press = null; }};
}

function cursorNote(engraving, score, chord) {
    if (!chord || chord.type !== engraving.Element.CHORD) return null;
    const selection = score.selection;
    const selected = !selection?.isRange && selection?.elements?.length === 1 ? selection.elements[0] : null;
    if (selected?.type === engraving.Element.NOTE && selected.parent?.is(chord)) return selected;
    return chord.notes.length === 1 ? chord.notes[0] : null;
}


// Simple Entry bindings choose an existing editor or the host's ordinary
// interval command. Eligibility is checked against the actual score by the host.
function profileEntryCommand(input) {
    if (input.source === "note-input-toolbar" && input.inputMethod !== "repitch") return null;
    if (input.inputMethod === "repitch") {
        if (input.staffGroup !== "standard") return null;
        const values = ["","64th","32nd","16th","eighth","quarter","half","whole","breve"];
        if (input.source === "note-input-toolbar") {
            const match = /^command:\/\/notation\/set-duration\/(longa|breve|whole|half|quarter|eighth|16th|32nd|64th|128th|256th|512th|1024th)$/.exec(input.command);
            return match ? {kind:"prepare-duration-and-switch", method:"by-note-name", value:match[1]} : null;
        }
        const keypad = input.keypad && input.modifier === "plain" && /^Num[+]([1-8])$/.exec(input.physical);
        if (!keypad || resolveShortcut(input.settings, input.physical, "score")) return null;
        return {kind:"prepare-duration-and-switch", method:"by-note-name", value:values[Number(keypad[1])]};
    }
    if (input.inputMethod === "interval-selection") {
        if (input.keypad || resolveShortcut(input.settings, input.physical, "score")) return null;
        const offered = profileEntryCommand(Object.assign({}, input, {inputMethod:"by-note-name", staffGroup:"standard", isNote:true}));
        if (offered?.kind !== "interval") return null;
        const durations = ["", "64th", "32nd", "16th", "eighth", "quarter", "half", "whole", "breve"];
        const stock = input.modifier === "plain" && /^[1-8]$/.test(input.physical)
            ? "command://notation/set-duration/" + durations[Number(input.physical)] : "";
        return Object.assign({}, offered, {stock});
    }
    if (input.inputMethod === "selection-start") {
        const match = input.keypad && input.modifier === "plain" && /^Num[+]([1-8])$/.exec(input.physical);
        if (!match || resolveShortcut(input.settings, input.physical, "score")) return null;
        const durations = ["", "64th", "32nd", "16th", "eighth", "quarter", "half", "whole", "breve"];
        return {kind:"start-simple-entry", value:durations[Number(match[1])]};
    }
    if (input.inputMethod === "selection") {
        if (input.staffGroup !== "standard" || !input.hasTimedEntry) return null;
        const offered = profileEntryCommand(Object.assign({}, input, {inputMethod:"by-note-name"}));
        if (offered?.kind === "interval" || offered?.kind === "handled" || offered?.kind === "spell-note-enharmonically")
            return offered;
        return offered?.kind === "prepare-duration" && offered.rest === undefined
            && (input.keypad || input.settings?.finaleSimpleLaptop === true) ? offered : null;
    }
    if (input.inputMethod !== "by-note-name") return null;
    const sequence = input.physical;
    const onStandard = input.staffGroup === "standard";
    const onTab = input.staffGroup === "tablature";
    const toolSequence = onTab && input.modifier === "shift" && !input.keypad && input.key === "0" ? "Shift+0" : sequence;
    const tool = resolveShortcut(input.settings, toolSequence, "score");
    // A configured tool takes precedence over built-in edit keys within its
    // supported context: never delete a note in place of the chosen tool.
    if (onStandard && tool === "graceEntryTool") return {kind:"toggle-grace-entry", value:"acciaccatura"};
    if (onStandard && tool === "pointerTuplet")
        return {kind:"toggle-pointer-tuplet", value:{numerator:3, denominator:2}};
    if (onTab && input.hasTimedEntry && tool === "tabDefaultTuplet")
        return {kind:"create-selected-tuplet", value:{numerator:3, denominator:2}};
    if (onTab && input.hasTimedEntry && tool === "tabCustomTuplet")
        return {kind:"edit-selected-tuplet"};
    if ((input.staffGroup === "standard" || input.staffGroup === "tablature") &&
        ["Tab", "Alt+Return", "Alt+Enter", "Alt+Num+Enter", "Shift+Return", "Shift+Enter", "Shift+Num+Enter"].includes(sequence))
        return {kind:"insert-rest"};
    // Standard desktop 0 is an entry command, not the laptop's 128th value
    // or a tablature fret. Preserve any configured score-tool binding.
    if (onStandard && !tool && input.modifier === "plain"
        && ((input.keypad && sequence === "Num+0")
            || (!input.keypad && sequence === "0" && input.settings?.finaleSimpleLaptop !== true)))
        return {kind:"insert-rest"};
    if ((input.staffGroup === "standard" || input.staffGroup === "tablature")
        && sequence === "Shift+Backspace") return {kind:"delete-selected-entry"};
    if (onTab) {
        const selectedEdit = selectedTabEdit(input);
        if (selectedEdit) return selectedEdit.kind !== "toggle-selected-dot"
            || behaviorEnabled(input.settings, "writtenDurationDot") ? selectedEdit : null;
        const standard = input.settings?.finaleTabKeypad === true;
        const extended = input.settings?.finaleTabExtendedFrets === true;
        // These are fret-entry aliases. Editing an existing fret is a
        // different command; the stock number row remains available.
        if (input.keypad) {
            const high = extended && /^Ctrl\+Num\+([0-9])$/.exec(sequence);
            if (high) return {kind:"enter-fret", value:10 + Number(high[1])};
            const low = standard && /^Num\+([0-9])$/.exec(sequence);
            if (low) return {kind:"enter-fret", value:Number(low[1])};
        }
        if (!standard) return null;
        if (!input.keypad && input.modifier === "plain" && /^[1-9]$/.test(input.key) && sequence === input.key)
            return {kind:"set-tab-input-string", value:Number(input.key)-1};
        if (input.modifier === "plain" && ["Return", "Enter", "Num+Enter", "Num+Return"].includes(sequence))
            return {kind:"enter-fret", value:0};
        // Finale's Note Tool sets the duration for future entries.
        // Its unshifted row combination instead changes an existing fret's
        // duration and must not silently become this operation.
        const durationKey = input.keypad && input.modifier === "ctrl-alt"
            ? /^Ctrl\+Alt\+Num\+([1-8])$/.exec(sequence)
            : !input.keypad && input.modifier === "ctrl-alt-shift"
                ? /^Ctrl\+Alt\+Shift\+([1-8])$/.exec(sequence) : null;
        if (durationKey) {
            const digits = ["","64th","32nd","16th","eighth","quarter","half","whole","breve"];
            return {kind:"prepare-duration", value:digits[Number(durationKey[1])]};
        }
        if (sequence === "Ctrl+Num+." || sequence === "Shift+.") return {kind:"toggle-pending-dots"};
        if (sequence === "Alt+R") return {kind:"toggle-pending-rest"};
        if (!input.isNote) return null;
        if (sequence === "=" || sequence === "Num++") return {kind:"adjust-note-pitch", value:"chromatic-up"};
        if (sequence === "-" || sequence === "Num+-") return {kind:"adjust-note-pitch", value:"chromatic-down"};
        if (sequence === "Alt+Up") return {kind:"adjust-note-pitch", value:"string-up"};
        if (sequence === "Alt+Down") return {kind:"adjust-note-pitch", value:"string-down"};
        return null;
    }
    if (input.staffGroup !== "standard") return null;
    if (input.settings?.finaleSimpleLaptop !== true && !input.keypad) {
        if (input.modifier === "plain" && sequence === "Backspace")
            return {kind:"clear-note-entry-selection"};
        if (input.modifier === "ctrl" && (sequence === "Ctrl+Up" || sequence === "Ctrl+Down"))
            return {kind:"navigate-note-selection", value:sequence === "Ctrl+Up" ? "up" : "down"};
    }

    const values = ["128th","64th","32nd","16th","eighth","quarter","half","whole","breve"];
    if (!input.keypad && input.modifier === "plain" && input.key === "9" && sequence === "9"
        && input.hasTimedEntry)
        return {kind:"create-selected-tuplet", value:{numerator:3, denominator:2}};
    const rowDuration = !input.keypad && input.modifier === "ctrl-alt-shift" && input.settings?.finaleSimpleLaptop !== true
        ? /^Ctrl\+Alt\+Shift\+([0-8])$/.exec(sequence) : null;
    if (rowDuration) return {kind:"prepare-duration", value:values[Number(rowDuration[1])]};
    if (input.keypad && input.modifier === "shift" && ["Shift+Num+/","Num+/"].includes(sequence))
        return {kind:"handled"};
    const keypadDuration = input.keypad && input.modifier === "plain" ? /^Num[+]([1-8])$/.exec(sequence) : null;
    if (keypadDuration) return {kind:"prepare-duration", value:values[Number(keypadDuration[1])]};
    const restKey = input.keypad && input.modifier === "ctrl" && input.settings?.finaleSimpleLaptop !== true
        ? /^Ctrl\+Num\+([1-8])$/.exec(sequence) : null;
    if (restKey) return {kind:"prepare-duration", value:values[Number(restKey[1])], rest:true};
    if (input.hasTimedEntry) {
        // A plain dot edits the written duration, not the pending entry tool.
        if (behaviorEnabled(input.settings, "writtenDurationDot")
            && input.modifier === "plain" && (sequence === "." || sequence === "Num+."))
            return input.keypad && sequence === "Num+."
                ? {kind:"toggle-selected-dot", value:"native-gap"} : {kind:"toggle-selected-dot"};
        const durationKey = /^Alt\+(?:Num\+)?([1-8])$/.exec(sequence);
        if (durationKey) {
            return {kind:"retime-selected-entry", value:values[Number(durationKey[1])]};
        }
        if (sequence === "Alt+0" || sequence === "Alt+`")
            return {kind:"retime-selected-entry", value:"128th"};
    }
    if (sequence === "Ctrl+Num+."|| sequence === "Shift+.") return {kind:"toggle-pending-dots"};
    if (sequence === "Alt+R") return {kind:"toggle-pending-rest"};
    const pending = {"Alt+-":"flat", "Alt+N":"natural", "Alt+=":"sharp"};
    // On the Italian main keyboard the plus key is unshifted. AltGr and
    // keypad addition must never become the pending Sharp Note tool.
    if (sequence === "Alt++" && input.modifier === "alt" && input.leftAlt === true && !input.keypad
        && input.settings?.finaleSimpleLaptop !== true)
        return {kind:"set-pending-accidental", value:"sharp"};
    if (Object.prototype.hasOwnProperty.call(pending, sequence))
        return {kind:"set-pending-accidental", value:pending[sequence]};
    if (sequence === "R" && input.modifier === "plain" && input.isNote)
        return {kind:"replace-selected-chord-with-rest"};
    if (sequence === "X" && input.modifier === "plain")
        return {kind:"bundle-action", value:"metatools-expression-picker"};
    const laptop = input.settings?.finaleSimpleLaptop === true;
    if (!laptop && input.isNote && !input.keypad && input.modifier === "plain" && sequence === "\\"
        && (!input.key || input.key === "\\")) return {kind:"spell-note-enharmonically"};
    // Physical row 7 is a seventh, even when Shift+7 produces slash.
    // The laptop table uses unshifted row digits as duration keys.
    if (!laptop && input.isNote && !input.keypad && input.key === "7"
        && ((input.modifier === "plain" && sequence === "7")
            || (input.modifier === "shift" && ["/", "Shift+/", "Shift+7"].includes(sequence))))
        return {kind:"interval", value:input.modifier === "plain" ? 7 : -7};
    if (laptop && !input.keypad) {
        const digits = ["128th","64th","32nd","16th","eighth","quarter","half","whole","breve"];
        // Use the physical digit, but not a slash/backslash generated by the
        // user's current keyboard layout. Keep the existing octave bindings.
        if (input.modifier === "plain" && /^[0-8]$/.test(input.key)
            && sequence === input.key && (!input.text || input.text === input.key))
            return {kind:"prepare-duration", value:digits[Number(input.key)]};
        if (input.isNote) {
            const interval = /^(Shift\+)?F([2-9])$/.exec(sequence);
            if (interval && (interval[1] || interval[2] !== "9"))
                return {kind:"interval", value:(interval[1] ? -1 : 1) * Number(interval[2])};
            if (sequence === "Ctrl+Shift+F9") return {kind:"interval", value:9};
            if (sequence === "=" || sequence === "-")
                return {kind:"adjust-note-pitch", value:sequence === "=" ? "chromatic-up" : "chromatic-down"};
        }
    }
    if (input.isNote) {
        const accidentals = {
            "-":"flat", "=":"sharp", "+":"sharp", "N":"natural",
            "Shift+-":"double-flat", "Shift+_":"double-flat", "_":"double-flat",
            "Shift+=":"double-sharp", "Shift++":"double-sharp"
        };
        const pitch = {
            "Num++":"chromatic-up", "Num+-":"chromatic-down",
            "Shift+Up":"octave-up", "Shift+Down":"octave-down",
            "Alt+Up":"diatonic-up", "Alt+Down":"diatonic-down"
        };
        if (Object.prototype.hasOwnProperty.call(accidentals, sequence))
            return {kind:"set-accidental", value:accidentals[sequence]};
        if (Object.prototype.hasOwnProperty.call(pitch, sequence))
            return {kind:"adjust-note-pitch", value:pitch[sequence]};
        if (typeof input.stemUp === "boolean" && (sequence === "L" || sequence === "Shift+L"))
            return {kind:"set-stem-direction", value:sequence === "Shift+L" ? "auto" : input.stemUp ? "down" : "up"};
    }
    if (input.keypad)
        return sequence === "Num+*" ? {kind:"bundle-action", value:"metatools-articulation-picker"} : null;
    // Keep the separately mapped logical slash bindings, even if a Windows
    // layout reports the same physical digit for shifted text.
    if (input.physical === "/" || input.physical === "Shift+/") {
        if (!input.isNote || (input.modifier !== "plain" && input.modifier !== "shift")) return null;
        return {kind:"interval", value:input.modifier === "shift" ? -8 : 8};
    }
    if (input.text === "/") return null;
    if (input.modifier === "alt") {
        const actions = {
            C: "clef-picker-edit-selection",
            K: "key-picker-edit-selection",
            T: "meter-picker-edit-selection",
            A: "metatools-articulation-picker",
            X: "metatools-expression-picker"
        };
        const value = Object.prototype.hasOwnProperty.call(actions, input.key) ? actions[input.key] : "";
        return value ? {kind:"bundle-action", value} : null;
    }
    if (laptop || !input.isNote || typeof input.key !== "string" || !/^[1-9]$/.test(input.key)) return null;
    const interval = Number(input.key);
    if (input.modifier === "plain" && interval <= 8) return {kind:"interval", value:interval};
    if (input.modifier === "shift" && interval >= 2) return {kind:"interval", value:-interval};
    if (input.modifier === "ctrl-shift" && interval === 9) return {kind:"interval", value:9};
    return null;
}

function previousSelectedNote(engraving, score, cursor) {
    const selection = score.selection;
    const selected = !selection?.isRange && selection?.elements?.length === 1 ? selection.elements[0] : null;
    const chord = selected?.type === engraving.Element.NOTE ? selected.parent : null;
    if (chord?.type !== engraving.Element.CHORD || !Number.isInteger(cursor?.track)
        || cursor.track !== chord.track) return null;
    // Simple Entry advances the caret after inserting, but the native
    // selection still tracks the last note. Use it only at the immediately
    // preceding rhythmic onset of this exact voice, never across a rest.
    for (let segment = cursor.parent?.prev, count = 0; segment && count < 4096; segment = segment.prev, ++count) {
        const prior = segment.elementAt(cursor.track);
        if (prior?.type === engraving.Element.REST) return null;
        if (prior?.type === engraving.Element.CHORD) return chord.is(prior) ? selected : null;
    }
    return null;
}

function profileNoteKey(input) {
    const action = resolveShortcut(input.settings, input.sequence, input.cursorTarget ? "speedy" : "score");
    if (!action) return "";
    // The existing engraving primitive performs its own note validation and
    // transaction; this string has no knowledge of the chosen key in native code.
    if (action === "accidentalParentheses") return "toggle-accidental-parentheses";

    const engraving = api.engraving;
    const score = engraving?.curScore;
    if (!score) return false;
    const dryRun = input.phase === "override" || input.repeat === true;
    const cursor = input.noteEntry ? score.inputEntry?.() : undefined;
    if (input.noteEntry && !cursor) return false;

    const beam = {beamToggle:"toggle", beamAutomatic:"automatic", beamFlatten:"toggle-flatten"}[action];
    if (beam) return dryRun ? BeamPolicy.canApply(engraving, score, beam, cursor)
                           : BeamPolicy.apply(engraving, score, beam, cursor);

    const usualTarget = input.noteEntry ? cursorNote(engraving, score, cursor) : null;
    const target = input.noteEntry && !input.cursorTarget && action === "backwardTie"
        ? previousSelectedNote(engraving, score, cursor) || usualTarget : usualTarget;
    if (input.noteEntry && !target) return false;
    if (action === "accidentalVisibility") {
        // Presentation only; never change pitch or guess a missing glyph.
        const accidental = target?.accidental;
        if (!input.cursorTarget || score.selection?.isRange || target?.visible !== true
            || !accidental || accidental.type !== engraving.Element.ACCIDENTAL
            || typeof accidental.visible !== "boolean") return false;
        if (dryRun) return true;
        if (typeof score.startCmd !== "function" || typeof score.endCmd !== "function") return false;
        const visible = !accidental.visible;
        let changed = false;
        score.startCmd();
        try {
            accidental.visible = visible;
            changed = accidental.visible === visible;
            return changed;
        } finally {
            score.endCmd(!changed);
        }
    }
    if (action === "backwardTie") return toggleBackwardTie(engraving, target, dryRun);
    if (action === "flipTie" || action === "autoTie")
        return editTieDirection(engraving, target, action === "flipTie" ? "flip" : "automatic", dryRun);
    return false;
}

function create(host) {
    let held = null;
    let click = null;
    let swallowRelease = false;

    function reset() {
        held = null;
        click = null;
        swallowRelease = false;
    }

    function key(input) {
        if (!input.active) { reset(); return false; }
        if (input.key === "Escape" && held && input.phase === "press") {
            held = null;
            click = null;
            return true;
        }
        if (input.key !== "Space") return false;
        if (input.phase === "release") {
            if (!held) return false;
            if (input.repeat) return true;
            const old = held;
            held = null;
            click = null;
            if (!old.used && old.fallback && input.nativeFallback === old.fallback)
                host.nativePlayback(old.fallback);
            return true;
        }
        const spec = Object.prototype.hasOwnProperty.call(spaceModes, input.modifiers)
                     ? spaceModes[input.modifiers] : null;
        const scrub = !!spec && spec.name.startsWith("scrub");
        if (!spec || (input.noteEntry && !scrub) || !behaviorEnabled(input.settings, scrub ? "cursorScrub" : "clickPlayback")
            || input.blocked || input.playing
            || (input.nativeFallback && input.nativeFallback !== spec.fallback)) {
            return false;
        }
        if (input.phase === "override") return true;
        if (input.phase !== "press") return false;
        if (!input.repeat && !held) {
            held = {mode:spec.name, modifiers:input.modifiers, fallback:input.nativeFallback,
                    used:scrub};
        }
        return true;
    }

    function tracksPointer() {
        return !!held && held.mode.startsWith("scrub");
    }

    function hover(input) {
        if (!tracksPointer() || input.modifiers !== held.modifiers || !input.inside) return false;
        host.scrub(input.x, input.y, held.mode.endsWith("-staff"), true);
        return true;
    }

    function pointer(input) {
        if (!input.active) { reset(); return false; }
        if (input.phase === "release" && swallowRelease) {
            const previous = click;
            click = null;
            swallowRelease = false;
            if (previous && !previous.cancelled && input.modifiers === previous.modifiers
                && host.sameDestination(previous.target, input.x, input.y)) {
                if (previous.action === "copy") host.copy(previous.target);
                else if (previous.action === "filtered" || previous.action === "multiple") host.copyDialog(previous.action);
                else if (previous.action === "play") host.play(previous.target, previous.staffOnly);
            }
            return true;
        }
        if (input.phase === "move" && swallowRelease) {
            if (click && input.modifiers !== click.modifiers) click.cancelled = true;
            if (click && !click.cancelled) {
                if (click.action === "scrub" && held) host.scrub(input.x, input.y, click.staffOnly);
                else if (Math.abs(input.x-click.x) + Math.abs(input.y-click.y) >= input.dragDistance)
                    click.cancelled = true;
            }
            return true;
        }
        if (input.phase !== "press" || !input.primary || input.synthetic || input.doublePress || swallowRelease)
            return false;
        if (held) {
            if (held.modifiers !== input.modifiers || (input.noteEntry && !tracksPointer())) return false;
            const staffOnly = held.mode.endsWith("-staff");
            const action = held.mode.startsWith("scrub") ? "scrub" : "play";
            const target = host.previewPlayback(input.x, input.y, staffOnly);
            held.used = true; // An explicit click must never fall back to playback elsewhere.
            // An audition click in note input must never write a note, even in silence.
            if (!target && !input.noteEntry) return false;
            swallowRelease = true;
            click = {action, target, staffOnly, modifiers:input.modifiers, x:input.x, y:input.y};
            if (action === "scrub") host.scrub(input.x, input.y, staffOnly);
            return true;
        }
        if (input.noteEntry) return false;
        const action = input.modifiers === "ctrl" ? "copy" : input.modifiers === "ctrl-shift" ? "filtered"
                     : input.modifiers === "ctrl-alt" ? "multiple" : "";
        if (!action) return false;
        const target = host.previewCopy(input.x, input.y, action);
        if (!target) return false;
        swallowRelease = true;
        click = {action, target, modifiers:input.modifiers, x:input.x, y:input.y};
        return true;
    }

    return {key, pointer, tracksPointer, hover, reset};
}
const chordColumnTolerance = 2.25;
function profileNoteInputPreview(input) {
    return behaviorEnabled(input.settings, "repitchVerticalDrag") && input.inputMethod === "repitch"
        && input.staffGroup === "standard" ? {style:"head-only", horizontal:"target-column", vertical:"pointer-staff", maxStaffSpaces:chordColumnTolerance, durationIndicator:"hidden"} : "";
}

function profileNoteInputPointer(input) {
    if (behaviorEnabled(input.settings, "repitchVerticalDrag") && input.inputMethod === "repitch"
        && input.staffGroup === "standard") {
        return {operation:"replace-chord-pitch-at-column", maxStaffSpaces:chordColumnTolerance, auditionChangedPitch:true};
    }
    if (behaviorEnabled(input.settings, "simpleEntryVerticalDrag") && input.inputMethod === "by-note-name"
        && input.staffGroup === "standard" && input.target === "notehead") {
        const retime = input.preparedIsShorter === true || input.preparedIsLonger === true;
        // Keep the native same-duration chord-member toggle when a click
        // remains stationary; a moved gesture still owns the vertical drag.
        if (!retime) return "vertical-note-drag-or-remove-chord-note";
        if (behaviorEnabled(input.settings, "shortenExistingChord")) return "vertical-note-drag-retime";
        return "";
    }
    return behaviorEnabled(input.settings, "shortenExistingChord")
        && input.inputMethod === "by-note-name" && input.staffGroup === "standard"
        && input.target === "notehead" && (input.preparedIsShorter === true || input.preparedIsLonger === true)
        ? "retime-to-prepared-duration" : "";
}

exports = {createSelectionPointer, profileSelectionActivation, create, profileNoteKey, profileEntryCommand, profileNoteInputPointer, profileNoteInputPreview, behaviorEnabled, profilePlaybackKeys, profilePlaybackBinding,
    profileSelectionActivationKeys, profileSelectionEntrySequences};
