// SPDX-License-Identifier: GPL-3.0-only
// This is the plugin's contextual key map, not a MuseScore preset.
const definitions = Object.freeze([
    {id:"accidentalParentheses", en:"Accidental parentheses", it:"Alterazione tra parentesi",
        keys:{score:["P"], speedy:["P"]}},
    {id:"accidentalVisibility", en:"Show or hide an existing accidental", it:"Mostra o nascondi un\u2019alterazione esistente",
        keys:{speedy:["Num+*", "*", "Shift+*"]}},
    {id:"beamToggle", en:"Split or join beam", it:"Separa o unisci la travatura",
        keys:{score:["Ù"], speedy:["B", "/"]}},
    {id:"beamAutomatic", en:"Automatic beaming", it:"Travatura automatica",
        keys:{speedy:["Shift+B"]}},
    {id:"beamFlatten", en:"Flatten beam", it:"Rendi orizzontale la travatura",
        keys:{score:["Alt+/"], speedy:["\\", "Shift+M"]}},
    {id:"backwardTie", en:"Tie to previous note", it:"Legatura di valore alla nota precedente",
        keys:{score:["Ctrl+Num+/", "Shift+T"], speedy:["Ctrl+=", "Shift+T", "Ctrl+Num+/"]}},
    {id:"flipTie", en:"Flip tie direction", it:"Inverti la direzione della legatura di valore",
        keys:{score:["Ctrl+F"], speedy:["Ctrl+F"]}},
    {id:"autoTie", en:"Automatic tie direction", it:"Direzione automatica della legatura di valore",
        keys:{score:["Ctrl+Shift+F"], speedy:["Ctrl+Shift+F"]}},
    {id:"tabDefaultTuplet", en:"Create default tuplet", it:"Crea gruppo irregolare predefinito",
        tablatureEntry:true, keys:{score:["Alt+0", "Ctrl+Alt+9", "Ctrl+Alt+Num+9"]}},
    {id:"tabCustomTuplet", en:"Create custom tuplet", it:"Crea gruppo irregolare personalizzato",
        tablatureEntry:true, keys:{score:["Shift+0"]}},
    {id:"graceEntryTool", en:"Grace-note entry tool", it:"Inserimento abbellimenti",
        simpleEntry:true, keys:{score:["Ctrl+G"]}},
    {id:"pointerTuplet", en:"Tuplet tool for mouse entry", it:"Terzine con inserimento a clic",
        simpleEntry:true, keys:{score:["Ctrl+9", "Ctrl+Num+9"]}},
    {id:"stickyArticulation", en:"Persistent articulation", it:"Articolazione persistente",
        simpleEntry:true, keys:{score:["Ctrl+Num+*", "Ctrl+Alt+Shift+A"]}}
]);

function rows() { return definitions; }
function canonical(sequence) { return typeof sequence === "string" ? sequence.toUpperCase() : ""; }

function assignedKeys(settings, id, context) {
    const row = definitions.find(item => item.id === id);
    if (!row?.keys[context]) return [];
    const value = settings?.scoreShortcuts?.[id];
    return typeof value === "string" && value.length <= 64 ? (value ? [value] : []) : row.keys[context];
}

function defaultShortcut(id) {
    const row = definitions.find(item => item.id === id);
    return row?.keys?.score?.[0] || row?.keys?.speedy?.[0] || "";
}

function assignedShortcut(settings, id) {
    return assignedKeys(settings, id, "score")[0] || assignedKeys(settings, id, "speedy")[0] || "";
}

function resolveShortcut(settings, sequence, context) {
    if (!sequence) return "";
    const key = canonical(sequence);
    return definitions.find(row => assignedKeys(settings, row.id, context).some(value => canonical(value) === key))?.id || "";
}

function isReserved(sequence) {
    return /^(?:(?:CTRL|SHIFT)\+)*SPACE$/.test(canonical(sequence));
}

function duplicateAssignment(settings, id, sequence) {
    const source = definitions.find(item => item.id === id);
    if (!source || !sequence) return "";
    const assigned = canonical(sequence);
    for (const other of definitions) {
        if (other.id === id) continue;
        if (Object.keys(source.keys).some(context => assignedKeys(settings, other.id, context)
                .some(key => canonical(key) === assigned))) return other.id;
    }
    return "";
}

if (typeof require === "function") exports = {
    rows, canonical, assignedKeys, assignedShortcut, defaultShortcut, resolveShortcut, isReserved, duplicateAssignment
};
