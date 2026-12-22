// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const {selectedTabEdit} = require("./selected-tab-edit.js");
const pick = input => selectedTabEdit({inputMethod:"by-note-name", staffGroup:"tablature", isNote:true, ...input});

test("both physical families edit a selected fret digit, not the caret", () => {
    for (let digit = 0; digit < 10; digit++) {
        const expect = {kind:"set-selected-fret-digit", value:digit, intervalMs:500};
        assert.deepEqual(pick({physical:"Ctrl+Shift+"+digit, modifier:"ctrl-shift"}), expect);
        assert.deepEqual(pick({physical:"Ctrl+Shift+&", modifier:"ctrl-shift", key:String(digit)}), expect);
        assert.deepEqual(pick({physical:"Alt+Num+"+digit, modifier:"alt", keypad:true}), expect);
        assert.equal(pick({physical:"Alt+Num+"+digit, modifier:"alt", keypad:true, isNote:false}), null);
        assert.equal(pick({physical:"Alt+"+digit, modifier:"alt"}), null);
        assert.equal(pick({physical:"Ctrl+Num+"+digit, modifier:"ctrl", keypad:true}), null);
        assert.equal(pick({physical:"Num+"+digit, modifier:"plain", keypad:true}), null);
    }
});
test("selected TAB durations are distinct from the pending duration tool", () => {
    const names = ["64th", "32nd", "16th", "eighth", "quarter", "half", "whole", "breve"];
    for (let i=1; i<=8; i++) {
        assert.deepEqual(pick({physical:"Ctrl+Alt+"+i, modifier:"ctrl-alt"}), {kind:"retime-selected-entry", value:names[i-1]});
        assert.equal(pick({physical:"Ctrl+Alt+Num+"+i, modifier:"ctrl-alt", keypad:true}), null);
        assert.equal(pick({physical:"Ctrl+Alt+Shift+"+i, modifier:"ctrl-alt-shift"}), null);
        assert.equal(pick({physical:"Ctrl+Alt+"+i, modifier:"altgr"}), null);
        assert.equal(pick({physical:"Ctrl+Alt+"+i, modifier:"ctrl-alt", staffGroup:"standard"}), null);
        assert.equal(pick({physical:"Ctrl+Alt+"+i, modifier:"ctrl-alt", inputMethod:"repitch"}), null);
    }
    for (const key of ["`","'"])
        assert.deepEqual(pick({physical:"Ctrl+Alt+"+key, modifier:"ctrl-alt"}), {kind:"retime-selected-entry", value:"128th"});
    assert.deepEqual(pick({physical:".",modifier:"plain"}), {kind:"toggle-selected-dot"});
    assert.deepEqual(pick({physical:"Num+.",modifier:"plain",keypad:true}), {kind:"toggle-selected-dot", value:"native-gap"});
    assert.equal(pick({physical:"Ctrl+Num+.",modifier:"ctrl",keypad:true}), null);
});
