// SPDX-License-Identifier: GPL-3.0-only
// Editing palette, kept in the plugin. Source: Finale 27 program display settings.
// MuseScore voices are the counterpart to Finale layers for this display option.
var categories = [
    {id:"expressions", en:"Expressions (tempo and dynamics)", it:"Espressioni (tempo e dinamiche)", color:"#34705C",
        types:["Tempo","Dynamic","RehearsalMark","PlayTechAnnotation","GradualTempoChangeSegment"]},
    {id:"shapes", en:"Smart Shapes", it:"Smart Shape", color:"#AB1F37",
        types:["SlurSegment","HairpinSegment","OttavaSegment","TrillSegment","Trill","LetRingSegment","VibratoSegment","Vibrato",
            "PalmMuteSegment","TextLineSegment","PedalSegment","GlissandoSegment","GuitarBendSegment","GuitarBend",
            "GuitarBendHoldSegment","GuitarBendText","WhammyBarSegment","HammerOnPullOffSegment","HammerOnPullOffText",
            "TappingHalfSlurSegment"], children:["Text"]},
    {id:"repeats", en:"Repeats", it:"Ripetizioni", color:"#2E558B",
        types:["Marker","Jump","VoltaSegment","MeasureRepeat"], barlines:["start-repeat","end-repeat","end-start-repeat"],
        children:["Text"]},
    {id:"staffGroups", en:"Staff groups", it:"Gruppi di righi", color:"#2E558B", types:["Bracket","InstrumentName"]},
    {id:"tuplets", en:"Tuplets", it:"Gruppi irregolari", color:"#2E558B", types:["Tuplet"], children:["Text"]},
    {id:"articulations", en:"Articulations", it:"Articolazioni", color:"#000000", types:["Articulation","Fermata","Fingering"]},
    {id:"chordSymbols", en:"Chord symbols", it:"Sigle degli accordi", color:"#000000", types:["Harmony"]},
    {id:"lyrics", en:"Lyrics", it:"Testi cantati", color:"#000000", types:["Lyrics","LyricsLineSegment","PartialLyricsLineSegment"]},
    {id:"measureNumbers", en:"Measure numbers", it:"Numeri di battuta", color:"#000000", types:["MeasureNumber","MMRestRange"]},
    {id:"staffText", en:"Staff text", it:"Testo del rigo", color:"#000000", types:["StaffText"]},
    {id:"pageText", en:"Page text", it:"Testo della pagina", color:"#000000", types:["Text"]},
    {id:"measureText", en:"Measure and system text", it:"Testo di battuta e di sistema", color:"#AB1F37", types:["SystemText"]},
    {id:"voice1", en:"Voice 1 (Layer 1)", it:"Voce 1 (livello 1)", color:"#000000", voice:1},
    {id:"voice2", en:"Voice 2 (Layer 2)", it:"Voce 2 (livello 2)", color:"#AB1F37", voice:2},
    {id:"voice3", en:"Voice 3 (Layer 3)", it:"Voce 3 (livello 3)", color:"#34705C", voice:3},
    {id:"voice4", en:"Voice 4 (Layer 4)", it:"Voce 4 (livello 4)", color:"#2E558B", voice:4}
];

var voiceTypes = ["Note","Rest","Stem","StemSlash","Hook","Beam","Accidental","NoteDot","Arpeggio",
    "TremoloSingleChord","TremoloTwoChord","TieSegment","PartialTieSegment","LaissezVibSegment"];

var defaultEnabled = true;
function isEnabled(preference) {
    return preference && Object.prototype.hasOwnProperty.call(preference, "enabled")
        ? preference.enabled === true : defaultEnabled;
}

function normalizedColor(value) {
    var match = /^#(?:[\da-f]{2})?([\da-f]{6})$/i.exec(String(value));
    return match ? "#" + match[1].toUpperCase() : "";
}

function colorFor(id, stored) {
    for (var i = 0; i < categories.length; ++i) {
        if (categories[i].id === id)
            return normalizedColor(stored && stored[id]) || categories[i].color;
    }
    return "";
}

function rules() {
    return categories.map(function(row) {
        var result = {id:row.id, color:row.color, types:row.types || voiceTypes};
        if (row.voice) result.voice = row.voice;
        if (row.barlines) result.barlines = row.barlines;
        if (row.children) result.children = row.children;
        return result;
    });
}

if (typeof module !== "undefined" && module.exports)
    module.exports = {categories, defaultEnabled, isEnabled, normalizedColor, colorFor, rules};
