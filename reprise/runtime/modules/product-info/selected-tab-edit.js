// SPDX-License-Identifier: GPL-3.0-only
// Windows Finale Simple Entry tablature EDIT bindings. These modify the
// existing selected note; TAB entry and pending duration commands differ.
const durations = ["", "64th", "32nd", "16th", "eighth", "quarter", "half", "whole", "breve"];
function selectedTabEdit(input) {
    if (input.inputMethod !== "by-note-name" || input.staffGroup !== "tablature" || !input.isNote)
        return null;
    const sequence = input.physical;
    let fret = null;
    if (input.modifier === "ctrl-shift" && !input.keypad) {
        // Shift+digit produces punctuation on several Windows layouts.
        if (/^[0-9]$/.test(input.key))
            fret = input.key;
        else
            fret = /^Ctrl\+Shift\+([0-9])$/.exec(sequence)?.[1];
    } else if (input.modifier === "alt" && input.keypad) {
        fret = /^Alt\+Num\+([0-9])$/.exec(sequence)?.[1];
    }
    if (typeof fret === "string")
        return {kind:"set-selected-fret-digit", value:Number(fret), intervalMs:500};

    if (!input.keypad && input.modifier === "ctrl-alt") {
        const digit = /^Ctrl\+Alt\+([1-8])$/.exec(sequence)?.[1];
        if (digit)
            return {kind:"retime-selected-entry", value:durations[Number(digit)]};
        if (sequence === "Ctrl+Alt+`" || sequence === "Ctrl+Alt+'")
            return {kind:"retime-selected-entry", value:"128th"};
    }
    if (input.modifier === "plain" && (sequence === "." || sequence === "Num+."))
        return input.keypad && sequence === "Num+."
            ? {kind:"toggle-selected-dot", value:"native-gap"} : {kind:"toggle-selected-dot"};
    return null;
}
exports = {selectedTabEdit};
if (typeof module !== "undefined" && module.exports) module.exports = exports;
