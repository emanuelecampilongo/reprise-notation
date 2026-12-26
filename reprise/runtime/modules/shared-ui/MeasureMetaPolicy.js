// SPDX-License-Identifier: GPL-3.0-only
// This catalog and the hold/click policy are part of the plugin. The host
// supplies the same bounded notation operations as the ordinary pickers.
const supportedKeys = "ABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890";
const clefs = [
    ["G", "Treble", "Violino", "1"], ["C3", "Alto", "Contralto", "2"],
    ["C4", "Tenor", "Tenore", "3"], ["F", "Bass", "Basso", "4"],
    ["G1", "French violin", "Violino francese", "9"],
    ["C2", "Mezzo-soprano", "Mezzosoprano", "B"], ["C1", "Soprano", "Soprano", "C"],
    ["G8va", "Treble 8 above", "Violino 8 sopra", ""],
    ["G8vb", "Treble 8 below", "Violino 8 sotto", ""],
    ["F8va", "Bass 8 above", "Basso 8 sopra", ""],
    ["F8vb", "Bass 8 below", "Basso 8 sotto", ""],
    ["C5", "Baritone (C clef)", "Baritono (chiave di Do)", ""],
    ["PERC", "Percussion", "Percussioni", ""],
    ["TAB", "Tablature", "Intavolatura", ""],
    ["TAB4", "Four-string tablature", "Intavolatura a quattro corde", ""]
].map(([id, en, it, key]) => ({id, en, it, key}));
const fifths = Array.from({length: 15}, (_, i) => {
    const n = i - 7;
    const en = ["C♭", "G♭", "D♭", "A♭", "E♭", "B♭", "F", "C", "G", "D", "A", "E", "B", "F♯", "C♯"][i];
    const it = ["Do♭", "Sol♭", "Re♭", "La♭", "Mi♭", "Si♭", "Fa", "Do", "Sol", "Re", "La", "Mi", "Si", "Fa♯", "Do♯"][i];
    // Relative minor is not claimed: the current edit port sets fifths, not mode.
    return {id: String(n), n, en, it, key: n >= 0 ? (n === 0 ? "8" : String(n)) : "QWERTYU"[-n - 1]};
});
const meters = [
    ...[[4, "1234567890"], [8, "QWERTYUIOP"], [2, "ASDF"]].reduce((rows, [d, codes]) => rows.concat(
        Array.from(codes, (key, i) => {
            const n = i === 9 ? 12 : i + 1;
            const label = n + "/" + d;
            // Do not assign a generic numeric signature to the documented
            // asymmetric beat-grouping defaults while grouping is unverified.
            return {id: label, n, d, en: label, it: label, appearance: "numeric",
                    key: d === 8 && (n === 5 || n === 7) ? "" : key};
        })), []),
    {id: "common", n: 4, d: 4, en: "Common time", it: "Tempo comune", appearance: "common", key: "C"},
    {id: "cut", n: 2, d: 2, en: "Cut time", it: "Tempo tagliato", appearance: "cut", key: "X"}
];

function keys() { return supportedKeys; }
function catalog(context) {
    return context === "clef" ? clefs : context === "key" ? fifths : context === "meter" ? meters : [];
}
function validKey(key) {
    return typeof key === "string" && key.length === 1 && supportedKeys.includes(key);
}
function options(context, italian) {
    return catalog(context).map(item => ({text: italian ? item.it : item.en, value: item.id}));
}
function boundId(context, key, preferences) {
    if (!validKey(key) || preferences?.measureMetatoolsEnabled === false) return "";
    const items = catalog(context);
    const overrides = preferences?.measureMetatools;
    if (overrides && Object.prototype.hasOwnProperty.call(overrides, key)) {
        const id = overrides[key];
        return items.some(item => item.id === id) ? id : "";
    }
    return items.find(item => item.key === key)?.id ?? "";
}
function shortcutsById(context, preferences) {
    const badges = {};
    for (const key of supportedKeys) {
        const id = boundId(context, key, preferences);
        if (id) badges[id] = badges[id] ? badges[id] + "/" + key : key;
    }
    return badges;
}
function assignment(context, key, id, preferences) {
    if (!validKey(key) || (id !== "" && !catalog(context).some(item => item.id === id))) return null;
    const next = Object.assign({}, preferences);
    const current = next.measureMetatools;
    const overrides = {};
    if (current && typeof current === "object" && !Array.isArray(current)) {
        for (const [k,v] of Object.entries(current))
            if (validKey(k) && (v === "" || catalog(context).some(item => item.id === v))) overrides[k] = v;
    }
    if (boundId(context, key, {}) === id) delete overrides[key];
    else overrides[key] = id;
    next.measureMetatools = overrides;
    return next;
}
function moveAssignment(context, from, to, id, preferences) {
    if (!validKey(from) || !validKey(to)) return null;
    const occupied = boundId(context, to, Object.assign({}, preferences, {measureMetatoolsEnabled: true}));
    if (from !== to && (!id || (occupied && occupied !== id))) return null;
    const next = assignment(context, to, id, preferences);
    return next && from !== to ? assignment(context, from, "", next) : next;
}
function apply(context, edit, id) {
    const item = catalog(context).find(row => row.id === id);
    if (!edit || !item) return false;
    if (context === "clef") return edit.changeSelectedClef(id) === "applied";
    if (context === "key") return edit.changeSelectedConcertKey(item.n, false) === "applied";
    if (edit.meterMeasureCount() === 1) {
        return edit.changeMeterFromSelection(item.n, item.d, item.appearance, "", "", []) === "applied";
    }
    return edit.changeSelectedMeterWithAppearance(item.n, item.d, item.appearance) === "applied";
}
function create(context) {
    let candidate = null;
    let remembered = false;
    let held = "";
    let lastClefClick = null;
    function key(phase, logicalKey, plain, keypad, repeat, host) {
        if (phase === "release") {
            if (logicalKey !== held) return false;
            if (!repeat) { held = ""; lastClefClick = null; }
            return true;
        }
        if (phase !== "override" && phase !== "press") return false;
        const id = plain && !keypad ? boundId(context, logicalKey, host.storedSettings()) : "";
        if (phase === "press" && !repeat) held = id ? logicalKey : "";
        return !!id;
    }
    function begin(host, x, y, doublePress) {
        candidate = null;
        if (doublePress && lastClefClick && held &&
            Math.abs(lastClefClick.x - x) + Math.abs(lastClefClick.y - y) < host.platformDragDistance()) {
            lastClefClick = null;
            remembered = false;
            // Qt may send a further ordinary press before MouseButtonDblClick.
            candidate = {x, y, skip: true};
            return true;
        }
        const id = boundId(context, held, host.storedSettings());
        if (!doublePress) {
            remembered = host.storedSettings().useSelectedMeasures !== false && (context === "key"
                ? typeof host.rememberCompleteMeasureSpanAt === "function" && host.rememberCompleteMeasureSpanAt(x, y)
                : typeof host.rememberSelectedMeasureIntervalAt === "function" && host.rememberSelectedMeasureIntervalAt(x, y));
            if (!(id && context === "clef")) return false;
        }
        if (!host.captureStaffMeasureRhythm(x, y)) return false;
        candidate = {x, y, id, doublePress};
        return true;
    }
    function move(host, x, y) {
        if (candidate && Math.abs(candidate.x - x) + Math.abs(candidate.y - y) >= host.platformDragDistance())
            candidate = null;
    }
    function finish(host, x, y) {
        move(host, x, y);
        const click = candidate;
        candidate = null;
        const range = remembered;
        remembered = false;
        if (!click || click.skip) return undefined;
        if (click.id) {
            if (click.id !== boundId(context, held, host.storedSettings())
                || typeof host.capturedMeasureEdits !== "function") return undefined;
            const edit = host.capturedMeasureEdits(range);
            if (apply(context, edit, click.id) && !click.doublePress) lastClefClick = click;
            return undefined;
        }
        if (!click.doublePress) return undefined;
        const selected = !range ? host.selectCapturedRhythm()
            : context === "key" ? (typeof host.selectRememberedMeasureIntervalWithStaffExtent === "function"
                && host.selectRememberedMeasureIntervalWithStaffExtent())
            : host.selectRememberedMeasureInterval();
        return selected ? "edit-selection" : context === "key" && range ? "selection-unavailable" : undefined;
    }
    function inputReset() { candidate = null; remembered = false; held = ""; lastClefClick = null; }
    return {key, begin, move, finish, inputReset};
}
if (typeof exports !== "undefined") exports = {supportedKeys, options, boundId, shortcutsById, assignment, moveAssignment, create};
