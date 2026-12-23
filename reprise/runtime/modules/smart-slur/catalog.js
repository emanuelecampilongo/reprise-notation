// SPDX-License-Identifier: GPL-3.0-only
const metatools = Object.freeze({
    "1":"fifteenth-above", "8":"octave-above", S:"slur", P:"pedal", T:"trill",
    A:"accelerando", R:"ritardando", I:"diminuendo-line", J:"crescendo-line",
    M:"palm-mute", L:"plain-line"
});
function assigned(key) { return Object.prototype.hasOwnProperty.call(metatools, key) ? metatools[key] : ""; }
function shortcutFor(id) { return Object.keys(metatools).filter(key => metatools[key] === id).join("/"); }

// Order of the supported entries from the historical 1.2.86 Favorites and Lines/Ornaments catalog.
function favorites() {
    return ["slur", "crescendo", "diminuendo", "crescendo-line", "diminuendo-line",
        "octave-above", "octave-below", "fifteenth-above", "pedal", "pedal-star", "trill", "glissando", "wavy-glissando"];
}
function all() {
    return ["slur", "crescendo", "diminuendo", "crescendo-line", "diminuendo-line",
        "octave-above", "octave-below", "fifteenth-above", "fifteenth-below",
        "twenty-second-above", "twenty-second-below", "trill", "up-prall", "down-prall", "prall-prall",
        "pedal", "guitar-vibrato", "glissando",
        "pedal-star", "pedal-hooks", "pedal-end-angle", "pedal-angles", "pedal-start-angle",
        "guitar-vibrato-wide", "sawtooth-vibrato", "sawtooth-vibrato-wide", "wavy-glissando", "let-ring",
        "palm-mute", "staff-line", "system-line", "plain-line", "right-arrow",
        "left-arrow", "barre-line", "ritardando", "rallentando", "accelerando",
        "allargando", "calando", "lentando", "morendo", "precipitando",
        "smorzando", "sostenuto", "stringendo"];
}
const stockLineIds = Object.freeze({
    "slur": "slur",
    "crescendo": "hairpin:cresc-wedge",
    "diminuendo": "hairpin:dim-wedge",
    "crescendo-line": "hairpin:cresc-line",
    "diminuendo-line": "hairpin:dim-line",
    "octave-above": "ottava:8va",
    "octave-below": "ottava:8vb",
    "fifteenth-above": "ottava:15ma",
    "fifteenth-below": "ottava:15mb",
    "twenty-second-above": "ottava:22ma",
    "twenty-second-below": "ottava:22mb",
    "trill": "trill:trill",
    "up-prall": "trill:upprall",
    "down-prall": "trill:downprall",
    "prall-prall": "trill:prallprall",
    "pedal": "pedal:none:90:line",
    "pedal-star": "pedal:none:star:text",
    "pedal-hooks": "pedal:90:90:line",
    "pedal-end-angle": "pedal:90:45:line",
    "pedal-angles": "pedal:45:45:line",
    "pedal-start-angle": "pedal:45:90:line",
    "guitar-vibrato": "vibrato:guitarVibrato",
    "guitar-vibrato-wide": "vibrato:guitarVibratoWide",
    "sawtooth-vibrato": "vibrato:vibratoSawtooth",
    "sawtooth-vibrato-wide": "vibrato:vibratoSawtoothWide",
    "let-ring": "let-ring",
    "palm-mute": "palm-mute",
    "staff-line": "text-line:staff",
    "system-line": "text-line:system",
    "barre-line": "text-line:barre",
    "plain-line": "line:plain",
    "left-arrow": "line:arrow-left",
    "right-arrow": "line:arrow-right"
});
const stockTempoIds = Object.freeze(["ritardando", "rallentando", "accelerando", "allargando", "calando", "lentando",
                                   "morendo", "precipitando", "smorzando", "sostenuto", "stringendo"]);
function stockRequest(id) {
    if (Object.prototype.hasOwnProperty.call(stockLineIds, id)) return ["lines", stockLineIds[id]];
    if (stockTempoIds.includes(id)) return ["tempo", id];
    if (id === "glissando" || id === "wavy-glissando") return ["arpeggios-glissandos", id === "glissando" ? "glissando:0" : "glissando:1"];
    return [];
}
function supported(id) { return all().indexOf(id) >= 0; }
function cleanFavorites(values) {
    // A persisted QVariantList is a Qt sequence in QML, not a JS Array.
    // Accept a bounded indexable sequence, then project only known IDs
    // into an ordinary array (including a deliberately empty Favorites list).
    if (!values || typeof values !== "object" || !Number.isInteger(values.length)
        || values.length < 0 || values.length > 64) return favorites();
    const seen = [];
    for (let i = 0; i < values.length; i++) {
        const id = values[i];
        if (supported(id) && seen.indexOf(id) < 0) seen.push(id);
    }
    return seen;
}
function moveFavorite(values, id, step) {
    const ordered = cleanFavorites(values);
    const from = ordered.indexOf(id);
    const to = from + step;
    if ((step !== -1 && step !== 1) || from < 0 || to < 0 || to >= ordered.length) return ordered;
    ordered.splice(from, 1);
    ordered.splice(to, 0, id);
    return ordered;
}
function placeFavorite(values, source, destination) {
    const ordered = cleanFavorites(values);
    const from = ordered.indexOf(source);
    const to = ordered.indexOf(destination);
    if (from < 0 || to < 0 || from === to) return ordered;
    ordered.splice(from, 1);
    ordered.splice(to, 0, source);
    return ordered;
}
function other(values) {
    const visible = cleanFavorites(values);
    return all().filter(id => visible.indexOf(id) < 0);
}
function choice(settings) {
    if (!settings || settings.smartShapeChoice === undefined) return "slur";
    return supported(settings.smartShapeChoice) ? settings.smartShapeChoice : "";
}

if (typeof exports !== "undefined") exports = {all, stockRequest, favorites, supported, cleanFavorites, moveFavorite, placeFavorite, other, choice, assigned, shortcutFor};

// The approved 1.2.86 stock palettes, projected onto the supported Shape IDs.
// Order in each main grid follows PaletteCreator's default tree; More follows
// the master tree excluding default entries. The same shape can appear in
// several native palettes, with independent organization per palette.
function paletteGroups() {
    return [
        {key:"tempo", en:"Tempo", it:"Tempo",
         primary:["accelerando","allargando","rallentando","ritardando"],
         extra:["calando","lentando","morendo","precipitando","smorzando","sostenuto","stringendo"]},
        {key:"pitch", en:"Pitch", it:"Altezza nota",
         primary:["octave-above","octave-below","fifteenth-above","fifteenth-below"],
         extra:["twenty-second-above","twenty-second-below"]},
        {key:"dynamics", en:"Dynamics", it:"Dinamiche", primary:["crescendo-line","diminuendo-line","crescendo","diminuendo"], extra:[]},
        {key:"articulations", en:"Articulations", it:"Articolazioni", primary:["slur"], extra:[]},
        {key:"text", en:"Text", it:"Testo", primary:["staff-line","system-line"], extra:[]},
        {key:"piano", en:"Keyboard", it:"Tastiera",
         primary:["pedal-star","pedal","pedal-hooks","pedal-end-angle","pedal-angles","pedal-start-angle"], extra:[]},
        {key:"repeats", en:"Repeats", it:"Salti & ripetizioni", primary:[], extra:["sawtooth-vibrato","sawtooth-vibrato-wide"]},
        {key:"ornaments", en:"Ornaments", it:"Abbellimenti", primary:["trill","up-prall","down-prall","prall-prall"], extra:[]},
        {key:"phrasing", en:"Arpeggios & glissandos", it:"Arpeggi & glissando", primary:["glissando","wavy-glissando"], extra:[]},
        {key:"guitar", en:"Guitar", it:"Chitarra", primary:["barre-line","palm-mute","let-ring","guitar-vibrato","guitar-vibrato-wide"], extra:[]},
        {key:"lines", en:"Lines", it:"Linee",
         primary:["slur","crescendo","diminuendo","crescendo-line","diminuendo-line",
                  "octave-above","octave-below","fifteenth-above","pedal","pedal-star","pedal-hooks",
                  "trill","down-prall","prall-prall","staff-line","system-line","plain-line","right-arrow",
                  "left-arrow","let-ring","guitar-vibrato","sawtooth-vibrato","palm-mute"],
         extra:["fifteenth-below","twenty-second-above","twenty-second-below","pedal-end-angle",
                "pedal-angles","pedal-start-angle","up-prall","barre-line","guitar-vibrato-wide","sawtooth-vibrato-wide"]}
    ];
}

function visiblePaletteKeys(saved) {
    if (!saved || typeof saved !== "object" || !Number.isInteger(saved.length)
        || saved.length < 0 || saved.length > 32) return [];
    const known = new Set(paletteGroups().map(group => group.key));
    const aliases = {octave:["pitch"], pedals:["piano","guitar"]};
    const result = [];
    for (let i=0; i<saved.length; ++i) {
        const key = saved[i];
        if (typeof key !== "string") continue;
        const mapped = Object.prototype.hasOwnProperty.call(aliases, key) ? aliases[key] : [key];
        for (const id of mapped)
            if (known.has(id) && !result.includes(id)) result.push(id);
    }
    return result;
}
