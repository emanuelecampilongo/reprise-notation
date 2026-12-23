// SPDX-License-Identifier: GPL-3.0-only
// Factory slots are stable marking identifiers; relabeling or rebinding a slot
// does not change the meaning of assignments which refer to its factory mark.
const keys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890";
const factory = {
    A: {
        A: ["articulation", "articAccentAbove", "Accent"],
        E: ["articulation", "articTenutoAbove", "Tenuto"],
        S: ["articulation", "articStaccatoAbove", "Staccato"],
        W: ["articulation", "articTenutoStaccatoAbove", "Tenuto-staccato"],
        Z: ["articulation", "articAccentStaccatoAbove", "Accent-staccato"],
        Q: ["articulation", "articTenutoAccentAbove", "Accent-tenuto"],
        X: ["articulation", "articMarcatoAbove", "Marcato"],
        G: ["articulation", "articMarcatoStaccatoAbove", "Marcato-staccato"],
        J: ["ornament", "ornamentTurn", "Turn"],
        K: ["ornament", "ornamentMordent", "Mordent"],
        T: ["ornament", "ornamentTrill", "Trill"],
        O: ["articulation", "stringsHarmonic", "Natural harmonic"],
        F: ["fermata", "fermataAbove", "Fermata"]
    },
    E: {
        1: ["dynamic", "ffff", "ffff"], 2: ["dynamic", "fff", "fff"],
        3: ["dynamic", "ff", "ff"], 4: ["dynamic", "f", "f"],
        5: ["dynamic", "mf", "mf"], 6: ["dynamic", "mp", "mp"],
        7: ["dynamic", "p", "p"], 8: ["dynamic", "pp", "pp"],
        9: ["dynamic", "ppp", "ppp"], 0: ["dynamic", "pppp", "pppp"],
        F: ["dynamic", "fp", "fp"]
    }
};

// Additional choices from the historical Expressions > Dynamics grid.
// These identifiers are marking IDs, never default keyboard shortcuts.
const extraDynamics = {
    "dynamic:sfz": ["dynamic", "sfz", "sfz"],
    "dynamic:sffz": ["dynamic", "sffz", "sffz"],
    "dynamic:sfp": ["dynamic", "sfp", "sfp"]
};

function definitionFor(context, id) {
    if (!contextValid(context) || typeof id !== "string") return null;
    if (Object.prototype.hasOwnProperty.call(factory[context], id)) return factory[context][id];
    return context === "E" && Object.prototype.hasOwnProperty.call(extraDynamics, id) ? extraDynamics[id] : null;
}

function contextValid(context) { return context === "A" || context === "E"; }
function keyValid(key) { return typeof key === "string" && key.length === 1 && keys.includes(key); }
function validOverrides(value) {
    if (!value || typeof value !== "object" || Array.isArray(value)) return false;
    const entries = Object.entries(value);
    return entries.length <= 74 && entries.every(([slot, mark]) => {
        if (slot === "!A" || slot === "!E") return mark === false;
        return slot.length === 3 && contextValid(slot[0]) && slot[1] === ":" && keyValid(slot[2])
            && (mark === "" || !!definitionFor(slot[0], mark));
    });
}
function isAssignmentPreference(slot) {
    return slot === "!A" || slot === "!E" || slot.startsWith("A:") || slot.startsWith("E:");
}

function assignmentOverrides(value) {
    if (!value || typeof value !== "object" || Array.isArray(value)) return {};
    const assignments = {};
    for (const slot of Object.keys(value)) {
        if (isAssignmentPreference(slot)) assignments[slot] = value[slot];
    }
    return validOverrides(assignments) ? assignments : {};
}

function usesAssignedKeys(context, value) {
    return contextValid(context) && (!value || value["!" + context] !== false);
}
function effectiveSlot(context, key, overrides) {
    if (!contextValid(context) || !keyValid(key)) return "";
    const slot = context + ":" + key;
    if (Object.prototype.hasOwnProperty.call(overrides, slot)) return overrides[slot];
    return factory[context][key] ? key : "";
}
function marking(context, key, overrides) {
    const id = effectiveSlot(context, key, overrides);
    const definition = definitionFor(context, id);
    return definition ? { kind: definition[0], code: definition[1], label: definition[2] } : null;
}
function shortcutsByMark(context, stored) {
    const overrides = assignmentOverrides(stored);
    const assigned = {};
    if (!usesAssignedKeys(context, overrides)) return assigned;
    for (const key of keys) {
        const mark = marking(context, key, overrides);
        if (mark) {
            const id = mark.kind + ":" + mark.code;
            assigned[id] = assigned[id] ? assigned[id] + "/" + key : key;
        }
    }
    return assigned;
}
function legacyDynamics() {
    // Default grid order in the 1.2.86 Expressions palette.
    return ["pp", "p", "mp", "mf", "f", "ff", "fp", "sfz", "sffz", "sfp"];
}

function legacyExpressionTexts() {
    // Character presets from the 1.2.86 Text palette.
    return ["dolce", "cantabile", "espressivo", "marcato", "grazioso", "sostenuto",
            "agitato", "con brio", "leggiero", "maestoso", "tranquillo", "solo", "tutti"];
}

function agogicTexts() {
    return ["rall.", "rit.", "accel.", "allarg.", "calando", "lentando", "morendo", "precipitando", "smorz.", "sost.", "string."];
}

function legacyTempoChoices() {
    const unit = (id, label, bpm) => ({ beat: id, label, bpm, caption: "", right: "" });
    const named = (caption, bpm) => ({ beat: "", label: caption, bpm, caption, right: "" });
    const relative = (beat, right, label) => ({ beat, right, label, bpm: 0, caption: "" });
    const restore = (mode, caption) => ({ restore: mode, caption, label: caption, beat: "", right: "", bpm: 0 });
    return [
        unit("quarter", "Quarter note = 120 BPM", 120),
        unit("half", "Half note = 80 BPM", 80),
        unit("quarter", "Quarter note = 80 BPM", 80),
        unit("eighth", "Eighth note = 80 BPM", 80),
        unit("dotted-half", "Dotted half note = 80 BPM", 80),
        unit("dotted-quarter", "Dotted quarter note = 80 BPM", 80),
        unit("dotted-eighth", "Dotted eighth note = 80 BPM", 80),
        named("Grave", 35), named("Largo", 50), named("Lento", 52.5), named("Larghetto", 63),
        named("Adagio", 71), named("Andante", 92), named("Andantino", 94), named("Moderato", 114),
        named("Allegretto", 116), named("Allegro", 144), named("Vivace", 172), named("Presto", 187),
        named("Prestissimo", 200),
        relative("quarter", "dotted-quarter", "Metric modulation: quarter note = dotted quarter note"),
        relative("dotted-quarter", "quarter", "Metric modulation: dotted quarter note = quarter note"),
        relative("half", "quarter", "Metric modulation: half note = quarter note"),
        relative("quarter", "half", "Metric modulation: quarter note = half note"),
        relative("eighth", "eighth", "Metric modulation: eighth note = eighth note"),
        relative("quarter", "quarter", "Metric modulation: quarter note = quarter note"),
        relative("dotted-eighth", "quarter", "Metric modulation: dotted eighth note = quarter note"),
        restore("previous", "a tempo"), restore("initial", "tempo primo")
    ];
}

function choices(context) {
    if (!contextValid(context)) return [];
    const ids = keys.split("").filter(key => factory[context][key]);
    const choices = context === "E" ? ids.concat(Object.keys(extraDynamics)) : ids;
    return choices.map(id => ({ key: id, label: definitionFor(context, id)[2] }));
}
function rows(context, overrides, onlyAssigned) {
    if (!contextValid(context)) return [];
    return keys.split("").map(key => ({ key, marking: marking(context, key, overrides) }))
        .filter(row => !onlyAssigned || row.marking);
}

// Storage interface: read() returns {revision, value}, compareAndSet(revision,
// value) returns bool. A dialog never writes for Cancel, Reset or individual edits.
function editSession(storage) {
    const original = storage.read();
    const before = assignmentOverrides(original.value);
    const draft = Object.assign({}, before);
    let finished = false;
    return {
        snapshot() { return Object.assign({}, draft); },
        assign(context, key, id) {
            if (finished || !contextValid(context) || !keyValid(key)
                || (id !== "" && !definitionFor(context, id))) return false;
            const slot = context + ":" + key;
            if (effectiveSlot(context, key, {}) === id) delete draft[slot];
            else draft[slot] = id;
            return true;
        },
        move(context, from, to, id) {
            if (finished || !contextValid(context) || !keyValid(from) || !keyValid(to)
                || (id !== "" && !definitionFor(context, id))) return false;
            const occupied = effectiveSlot(context, to, draft);
            if (from !== to && (!id || (occupied && occupied !== id))) return false;
            this.assign(context, to, id);
            if (from !== to) this.assign(context, from, "");
            return true;
        },
        setUsesAssignedKeys(context, enabled) {
            if (finished || !contextValid(context) || typeof enabled !== "boolean") return false;
            if (enabled) delete draft["!" + context];
            else draft["!" + context] = false;
            return true;
        },
        restoreDefaults() {
            if (!finished) Object.keys(draft).filter(slot => slot[1] === ":").forEach(slot => delete draft[slot]);
        },
        apply() {
            if (finished) return false;

            const changed = Object.keys(draft).length !== Object.keys(before).length
                || Object.keys(draft).some(slot => draft[slot] !== before[slot]);
            if (changed) {
                const untouched = Object.assign({}, original.value);
                for (const slot of Object.keys(untouched)) {
                    if (isAssignmentPreference(slot)) delete untouched[slot];
                }
                if (!storage.compareAndSet(original.revision, Object.assign(untouched, draft))) return false;
            }
            finished = true;
            return true;
        },
        cancel() { finished = true; }
    };
}

function holdSession() {
    let context = "";
    let held = "";
    let mark = null;
    function clear() { held = ""; mark = null; }
    function select(next) {
        if (context !== next) { clear(); context = next; }
    }
    return {
        select, clear,
        pendingMark() { return mark; },
        key(event, overrides) {
            if (!event || !usesAssignedKeys(context, overrides)) { clear(); return false; }
            if (event.phase === "release") {
                if (event.key !== held) return false;
                if (!event.repeat) clear();
                return true;
            }
            if (event.phase !== "override" && event.phase !== "press") return false;
            const next = event.plain && !event.keypad ? marking(context, event.key, overrides) : null;
            if (event.phase === "press" && !event.repeat) {
                held = next ? event.key : "";
                mark = next;
            }
            return !!next;
        },
        pointer(event, host) {
            if (!mark || !event || !event.plain || !event.primary) return false;
            if (event.phase === "double") return true; // consumed, never apply a duplicate mark
            if (event.phase !== "press") return false;
            // Host owns compatible note/rest targeting, one undo transaction, and
            // rejects stale/foreign score anchors. Plugin chooses only what to apply.
            host.applyMarkAt(event.x, event.y, mark.kind, mark.code);
            return true; // Keep invalid targets from turning into a native selection.
        }
    };
}

if (typeof exports !== "undefined") {
    Object.assign(exports, { validOverrides, assignmentOverrides, usesAssignedKeys, effectiveSlot, marking, choices, rows, editSession, holdSession, shortcutsByMark, legacyDynamics, legacyExpressionTexts, agogicTexts, legacyTempoChoices });
}
