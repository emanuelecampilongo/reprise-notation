// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const routed = [];
const chord = {type:2, notes:[]};
const note = {type:3, parent:{is: object => object === chord}};
chord.notes.push(note);
const score = {selection:{elements:[]}, inputEntry: () => chord};
const scope = {api:{engraving:{curScore:score, Element:{CHORD:2, NOTE:3}}}, require(file) {
    switch (file) {
    case "./finale-beam-policy.js":
        return {canApply: (a, s, action, target) => { routed.push(["beam-preview", action, target]); return true; },
            apply: (a, s, action, target) => { routed.push(["beam-edit", action, target]); return true; }};
    case "./backward-tie.js":
        return {toggleBackwardTie: (a, target, dryRun) => { routed.push(["tie", target, dryRun]); return true; }};
    case "./tie-direction.js":
        return {editTieDirection: (a, target, action, dryRun) => { routed.push(["direction", action, target, dryRun]); return true; }};
    case "./selected-tab-edit.js": return require("./selected-tab-edit.js");
    case "./score-shortcuts.js": {
        const data = {require() { throw Error("Unexpected nested dependency"); }};
        vm.runInNewContext(fs.readFileSync(path.join(__dirname, "score-shortcuts.js"), "utf8"), data);
        return data.exports;
    }
    default:
        throw Error(`Unexpected dependency: ${file}`);
    }
}};
vm.runInNewContext(fs.readFileSync(path.join(__dirname, "finale-pointer-policy.js"), "utf8"), scope);
function harness(includeDialogs = false) {
    const calls = [];
    const policy = scope.exports.create({
        previewPlayback: x => x >= 0 ? x : null,
        previewCopy: (x, y, action) => x > 10 && (action === "copy" || includeDialogs) ? x : null,
        copyDialog: action => calls.push(action),
        sameDestination: (target, x) => target === x,
        nativePlayback: command => calls.push(command),
        play: (target, staff) => calls.push([target, staff]),
        copy: target => calls.push(["copy", target]),
        scrub: (x, y, staff) => calls.push(["scrub", x, staff])
    });
    const key = (phase, modifiers, options = {}) => policy.key({active:true, key:"Space", phase, modifiers, ...options});
    const pointer = (phase, modifiers, x, options = {}) => policy.pointer({active:true, primary:true, phase, modifiers, x, y:0, dragDistance:8, ...options});
    return {calls, key, pointer, policy};
}
test("native playback is released once only when the effective binding remains the same", () => {
    const {calls, key} = harness();
    assert.equal(key("override", "plain", {nativeFallback:"play"}), true);
    assert.deepEqual(calls, []);
    assert.equal(key("press", "plain", {nativeFallback:"play"}), true);
    assert.equal(key("release", "plain", {nativeFallback:"play"}), true);
    assert.equal(key("release", "plain", {nativeFallback:"play"}), false);
    assert.deepEqual(calls, ["play"]);
    assert.equal(key("press", "plain", {nativeFallback:"custom", blocked:true}), false);
    assert.equal(key("press", "plain", {playing:true, nativeFallback:"play"}), false);
    assert.equal(key("press", "plain", {active:false, nativeFallback:"play"}), false);
});
test("Shift+Space plays only the clicked staff and does not replay the shortcut", () => {
    const {calls, key, pointer} = harness();
    assert.equal(key("press", "shift", {nativeFallback:"play-selection"}), true);
    assert.equal(pointer("press", "shift", 20), true);
    assert.equal(pointer("release", "shift", 20), true);
    assert.equal(key("release", "shift", {nativeFallback:"play-selection"}), true);
    assert.deepEqual(calls, [[20, true]]);
});
test("Ctrl+Space scrub cancels auditions when the key is released while dragging", () => {
    const {calls, key, pointer} = harness();
    assert.equal(key("press", "ctrl", {nativeFallback:"pause-and-select"}), true);
    assert.equal(pointer("press", "ctrl", 20), true);
    assert.equal(pointer("move", "ctrl", 25), true);
    assert.equal(key("release", "ctrl", {nativeFallback:"pause-and-select"}), true);
    assert.equal(pointer("move", "ctrl", 30), true);
    assert.equal(pointer("release", "ctrl", 30), true);
    assert.deepEqual(calls, [["scrub",20,false],["scrub",25,false]]);
});
test("direct copy requires an eligible target, while other Ctrl combinations stay native", () => {
    const {calls, pointer} = harness();
    assert.equal(pointer("press", "ctrl", 8), false);
    assert.equal(pointer("press", "ctrl-shift", 20), false);
    assert.equal(pointer("press", "ctrl-alt", 20), false);
    assert.equal(pointer("press", "ctrl", 20, {synthetic:true}), false);
    assert.equal(pointer("press", "ctrl", 20), true);
    assert.equal(pointer("move", "ctrl", 30), true);
    assert.equal(pointer("release", "ctrl", 20), true);
    assert.equal(pointer("press", "ctrl", 20), true);
    assert.equal(pointer("release", "ctrl", 20), true);
    assert.deepEqual(calls, [["copy",20]]);
});


test("installed adapter routes the current release coordinates to the score copy primitive", () => {
    const env = {exports:{}, require(name) {
        if (name === "./sticky-articulation-routing.js") return {reset() {}};
        assert.equal(name, "./finale-pointer-policy.js");
        return scope.exports;
    }};
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "finale-pointer.js"), "utf8"), env);
    const adapter = env.exports;
    const writes = [];
    const host = {platformDragDistance:() => 8, previewRangeCopyAt:() => true,
        commitRangeCopyAt:(x,y) => writes.push([x,y])};
    assert.equal(adapter.begin(host, 60, 12, false, "", "plain"), false);
    assert.equal(adapter.begin(host, 60, 12, false, "", "ctrl"), true);
    adapter.finish(host, 62, 12, false, "", "ctrl");
    assert.deepEqual(writes, [[62,12]]);
});

test("press and release do not replay a different native binding", () => {
    const {calls, key} = harness();
    assert.equal(key("press", "ctrl", {nativeFallback:"pause-and-select"}), true);
    assert.equal(key("release", "ctrl", {nativeFallback:"pause-and-select", repeat:true}), true);
    assert.deepEqual(calls, []);
    assert.equal(key("release", "plain", {nativeFallback:"play"}), true);
    assert.deepEqual(calls, []);
});


test("filtered and multiple gestures open distinct dialogs after the same eligible release", () => {
    const {calls, pointer} = harness(true);
    for (const [modifier, mode] of [["ctrl-shift", "filtered"], ["ctrl-alt", "multiple"]]) {
        assert.equal(pointer("press", modifier, 20), true);
        assert.equal(pointer("release", "ctrl", 20), true);
        assert.equal(calls.includes(mode), false);
        assert.equal(pointer("press", modifier, 20), true);
        assert.equal(pointer("release", modifier, 20), true);
    }
    assert.deepEqual(calls, ["filtered", "multiple"]);
});

const simpleEntry = input => scope.exports.profileEntryCommand({
    inputMethod:"by-note-name", staffGroup:"standard", ...input
});

test("Simple Entry offers only the five exact editors", () => {
    const pick = simpleEntry;
    for (const [key, command] of Object.entries({
        C:"clef-picker-edit-selection", K:"key-picker-edit-selection", T:"meter-picker-edit-selection",
        A:"metatools-articulation-picker", X:"metatools-expression-picker"
    })) {
        const result = pick({modifier:"alt", key, isNote:false});
        assert.equal(result.kind, "bundle-action");
        assert.equal(result.value, command);
        assert.equal(pick({modifier:"plain", key, isNote:true}), null);
    }
    for (const [modifier, key] of [["alt","F"], ["ctrl-alt","C"], ["alt","toString"], ["alt","*"]]) {
        assert.equal(pick({modifier, key, isNote:true}), null);
    }
});

test("Simple Entry numeric multiply opens the articulation picker without changing other input modes", () => {
    const request = {physical:"Num+*", keypad:true, isNote:true};
    const result = simpleEntry(request);
    assert.equal(result.kind, "bundle-action");
    assert.equal(result.value, "metatools-articulation-picker");
    assert.equal(simpleEntry({...request, physical:"Ctrl+Num+*"}), null);
    assert.equal(simpleEntry({...request, staffGroup:"tablature"}), null);
    assert.equal(simpleEntry({...request, inputMethod:"by-duration"}), null);
});

test("Simple Entry row digits offer exact intervals only for a note", () => {
    const pick = simpleEntry;
    for (let n = 1; n <= 9; ++n) {
        const key = String(n);
        assert.equal(pick({modifier:"plain", key, isNote:true})?.value, n <= 8 ? n : undefined);
        assert.equal(pick({modifier:"shift", key, isNote:true})?.value, n >= 2 ? -n : undefined);
        assert.equal(pick({modifier:"ctrl-shift", key, isNote:true})?.value, n === 9 ? 9 : undefined);
        assert.equal(pick({modifier:"plain", key, isNote:false}), null);
        assert.equal(pick({modifier:"keypad", key, isNote:true}), null);
    }
});

test("Simple Entry preserves other input modes, tablature and unverified slash text", () => {
    for (const context of [
        {staffGroup:"tablature"}, {staffGroup:"percussion"}, {inputMethod:"repitch"}, {inputMethod:"by-duration"},
        {physical:"Shift+Num+/", keypad:true, staffGroup:"tablature"}, {text:"/"}
    ]) {
        assert.equal(simpleEntry({modifier:"shift", key:"7", isNote:true, ...context}), null);
    }
});

test("Simple Entry retains native focus and tab frets outside explicit rest aliases", () => {
    for (const staffGroup of ["standard", "tablature"])
        for (const physical of ["Tab", "Alt+Return", "Shift+Return", "Alt+Num+Enter"])
            assert.equal(simpleEntry({staffGroup, physical})?.kind, "insert-rest");
    for (const physical of ["Return", "Ctrl+Return", "Shift+Tab", "Backtab", "Ctrl+Tab"])
        assert.equal(simpleEntry({physical}), null);
    assert.equal(simpleEntry({physical:"Tab", inputMethod:"by-duration"}), null);
    assert.equal(simpleEntry({physical:"Tab", staffGroup:"percussion"}), null);
    assert.equal(simpleEntry({key:"4", modifier:"plain", keypad:true, physical:"Num+4", isNote:true})?.value, "eighth");
    assert.equal(simpleEntry({key:"4", modifier:"plain", staffGroup:"tablature", physical:"4", isNote:true}), null);
});

test("the optional laptop table changes entry durations and moves intervals to function keys", () => {
    const settings = {finaleSimpleLaptop:true};
    const pick = input => simpleEntry({settings, modifier:"plain", ...input});
    const durations = ["128th","64th","32nd","16th","eighth","quarter","half","whole","breve"];
    durations.forEach((value, i) => {
        const key = String(i), result = pick({physical:key, key, text:key, isNote:true});
        assert.equal(result.kind, "prepare-duration");
        assert.equal(result.value, value);
    });
    for (const [physical, value] of [["F2",2],["F8",8],["Shift+F2",-2],["Shift+F9",-9],["Ctrl+Shift+F9",9]])
        assert.equal(pick({physical, isNote:true})?.value, value);
    for (const input of [
        {physical:"F2", isNote:false},
        {physical:"F9", isNote:true},
        {physical:"7", key:"7", text:"/", isNote:true},
        {physical:"Shift+7", key:"7", modifier:"shift", isNote:true},

        {physical:"7", key:"7", staffGroup:"tablature"},
        {physical:"7", key:"7", inputMethod:"repitch"}
    ]) assert.equal(pick(input), null);
    assert.equal(simpleEntry({physical:"F2", isNote:true}), null);
    assert.equal(simpleEntry({physical:"7", key:"7", modifier:"plain", isNote:true})?.kind, "interval");
    assert.equal(pick({physical:"=", isNote:true})?.value, "chromatic-up");
    assert.equal(pick({physical:"Num+7", key:"7", keypad:true, isNote:true})?.value, "whole");
});

test("extended tablature frets are opt-in, use only Ctrl plus keypad, and never reach other staves", () => {
    const settings = {finaleTabExtendedFrets:true};
    const base = {settings, staffGroup:"tablature", keypad:true, modifier:"ctrl"};
    for (let i=0; i<10; ++i) {
        const result = simpleEntry({...base, physical:"Ctrl+Num+"+i});
        assert.equal(result.kind, "enter-fret");
        assert.equal(result.value, 10+i);
    }
    assert.equal(simpleEntry({...base, staffGroup:"standard", physical:"Ctrl+Num+2"})?.kind, "prepare-duration");
    for (const context of [{staffGroup:"percussion"}, {keypad:false}, {settings:{}}, {inputMethod:"by-duration"}])
        assert.equal(simpleEntry({...base, ...context, physical:"Ctrl+Num+2"}), null);
    for (const physical of ["Num+2","Ctrl+2","Ctrl+Shift+2","Ctrl+Alt+Num+2"])
        assert.equal(simpleEntry({...base, physical}), null);
});

test("optional Finale TAB caret numbers never enter frets; Enter enters the open string", () => {
    const settings = {finaleTabKeypad:true, finaleTabExtendedFrets:true, finaleSimpleLaptop:true};
    const pick = input => simpleEntry({settings, staffGroup:"tablature", modifier:"plain", ...input});
    for (let n=1; n<=9; ++n) {
        const key = String(n);
        const row = {key, physical:key};
        assert.deepEqual({...pick(row)}, {kind:"set-tab-input-string", value:n-1});
        assert.deepEqual({...pick({key, keypad:true, physical:"Num+"+key})}, {kind:"enter-fret",value:n});
        assert.deepEqual({...pick({key, keypad:true, modifier:"ctrl", physical:"Ctrl+Num+"+key})}, {kind:"enter-fret",value:10+n});
        assert.equal(pick({...row, modifier:"altgr"}), null);
        assert.equal(pick({...row, settings:{finaleTabExtendedFrets:true}}), null);
    }
    for (const physical of ["Return", "Enter", "Num+Enter", "Num+Return"]) {
        assert.deepEqual({...pick({physical})}, {kind:"enter-fret",value:0});
        for (const context of [{staffGroup:"standard"}, {staffGroup:"percussion"}, {inputMethod:"repitch"},
                                 {inputMethod:"by-duration"}, {inputMethod:"selection"}, {settings:{}}])
            assert.equal(pick({physical,...context}), null);
    }
    assert.equal(pick({key:"0",physical:"0"}), null);
    assert.deepEqual({...pick({physical:"Shift+Return",modifier:"shift"})}, {kind:"insert-rest"});
});

test("optional TAB keypad distinguishes frets, durations and native string movement", () => {
    const settings = {finaleTabKeypad:true};
    const pick = input => simpleEntry({settings, staffGroup:"tablature", ...input});
    for (let n=0; n<10; ++n) {
        const input = {keypad:true, physical:"Num+"+n};
        assert.equal(pick(input)?.kind, "enter-fret");
        assert.equal(pick(input)?.value, n);
        assert.equal(pick({...input, settings:{}}), null);
        assert.equal(pick({...input, staffGroup:"standard"}), null);
        assert.equal(pick({...input, physical:"Ctrl+Num+"+n}), null);
    }
    for (const [k,v] of [["5","quarter"],["8","breve"]]) {
        for (const input of [
            {keypad:true, modifier:"ctrl-alt", physical:"Ctrl+Alt+Num+"+k},
            {keypad:false, modifier:"ctrl-alt-shift", physical:"Ctrl+Alt+Shift+"+k}
        ]) {
            assert.equal(pick(input)?.kind, "prepare-duration");
            assert.equal(pick(input)?.value, v);
            assert.equal(pick({...input, modifier:"altgr"}), null);
            assert.equal(pick({...input, staffGroup:"standard"})?.value, input.keypad ? undefined : v);
        }
        assert.equal(pick({modifier:"ctrl-alt", physical:"Ctrl+Alt+"+k}), null);
    }
    for (const [physical,value] of [["Num++","chromatic-up"],["-","chromatic-down"],["Alt+Up","string-up"],["Alt+Down","string-down"]]) {
        assert.equal(pick({physical, isNote:true})?.value, value);
        assert.equal(pick({physical, isNote:false}), null);
    }
});

test("TAB tuplet commands target the selected timed entry and keep aliases distinct", () => {
    const target = {staffGroup:"tablature", hasTimedEntry:true};
    for (const physical of ["Alt+0", "Ctrl+Alt+9", "Ctrl+Alt+Num+9"]) {
        const picked = simpleEntry({...target, physical});
        assert.equal(picked?.kind, "create-selected-tuplet");
        assert.equal(picked?.value.numerator, 3);
        assert.equal(picked?.value.denominator, 2);
        assert.equal(simpleEntry({...target, physical, hasTimedEntry:false}), null);
        assert.notEqual(simpleEntry({...target, physical, staffGroup:"standard"})?.kind, "create-selected-tuplet");
    }
    assert.equal(simpleEntry({...target, physical:"Shift+0"})?.kind, "edit-selected-tuplet");
    assert.equal(simpleEntry({...target, physical:"Shift+=", key:"0", modifier:"shift"})?.kind, "edit-selected-tuplet");
    assert.notEqual(simpleEntry({...target, physical:"Shift+=", key:"0", keypad:true, modifier:"shift"})?.kind, "edit-selected-tuplet");
    assert.equal(simpleEntry({...target, physical:"Shift+0", hasTimedEntry:false}), null);
    assert.equal(simpleEntry({...target, physical:"Shift+0", settings:{scoreShortcuts:{tabCustomTuplet:""}}}), null);
    assert.equal(simpleEntry({...target, physical:"Alt+0", settings:{scoreShortcuts:{tabDefaultTuplet:"Ctrl+J"}}}), null);
    assert.equal(simpleEntry({...target, physical:"Ctrl+J", settings:{scoreShortcuts:{tabDefaultTuplet:"Ctrl+J"}}})?.kind, "create-selected-tuplet");
});
test("TAB pending dots and rest do not edit the selected note or steal other bindings", () => {
    const base = {staffGroup:"tablature", settings:{finaleTabKeypad:true}};
    const keys = [["Ctrl+Num+.", "toggle-pending-dots"], ["Shift+.", "toggle-pending-dots"], ["Alt+R", "toggle-pending-rest"]];
    for (const [physical, kind] of keys) {
        for (const isNote of [true, false]) assert.equal(simpleEntry({...base, physical, isNote})?.kind, kind);
        assert.equal(simpleEntry({...base, physical, settings:{}}), null);
        assert.equal(simpleEntry({...base, physical, staffGroup:"percussion"}), null);
    }
    for (const physical of [".", "Num+."])
        assert.equal(simpleEntry({...base, physical, modifier:"plain", isNote:true})?.kind, "toggle-selected-dot");
    for (const physical of ["Shift+Space", "R"])
        assert.equal(simpleEntry({...base, physical, isNote:true}), null);
});

test("Simple standard and laptop pending tools stay distinct from score edits", () => {
    for (const settings of [{}, {finaleSimpleLaptop:true}]) {
        for (const [physical, value] of [["Alt+-","flat"], ["Alt+N","natural"], ["Alt+=","sharp"]]) {
            for (const isNote of [false,true]) assert.equal(
                simpleEntry({settings, physical, isNote})?.value, value);
            assert.equal(simpleEntry({settings, physical})?.kind, "set-pending-accidental");
            assert.equal(simpleEntry({settings, physical, staffGroup:"tablature"}), null);
            assert.equal(simpleEntry({settings, physical, inputMethod:"repitch"}), null);
        }
        for (const [physical, kind] of [["Ctrl+Num+.", "toggle-pending-dots"], ["Shift+.", "toggle-pending-dots"], ["Alt+R", "toggle-pending-rest"]])
            assert.equal(simpleEntry({settings, physical})?.kind, kind);
        assert.equal(simpleEntry({settings, physical:"X", modifier:"plain"})?.value, "metatools-expression-picker");
        assert.equal(simpleEntry({settings, physical:"Shift+X", modifier:"shift"}), null);
        assert.equal(simpleEntry({settings, physical:"X", modifier:"plain", staffGroup:"tablature"}), null);
    }
});

test("Simple Entry tuplet tool accepts both Ctrl+9 keys, not post-entry or custom tuplets", () => {
    for (const settings of [{}, {finaleSimpleLaptop:true}]) {
        for (const physical of ["Ctrl+9", "Ctrl+Num+9"]) {
            for (const hasTimedEntry of [false, true]) {
                const picked = simpleEntry({settings, physical, modifier:"ctrl", hasTimedEntry});
                assert.equal(picked?.kind, "toggle-pointer-tuplet");
                assert.equal(picked?.value.numerator, 3);
                assert.equal(picked?.value.denominator, 2);
            }
            for (const staffGroup of ["tablature", "percussion"])
                assert.equal(simpleEntry({settings, physical, modifier:"ctrl", staffGroup}), null);
            assert.equal(simpleEntry({settings, physical, inputMethod:"by-duration"}), null);
            assert.equal(simpleEntry({settings, physical, inputMethod:"repitch"}), null);
        }
        for (const physical of ["9", "Num+9", "Alt+9", "Alt+Num+9", "Ctrl+Shift+9"])
            assert.notEqual(simpleEntry({settings, physical})?.kind, "toggle-pointer-tuplet");
    }
});
test("Grace entry is a configurable Simple Entry tool, not an edit of the selected note", () => {
    for (const isNote of [false, true]) {
        const picked = simpleEntry({physical:"Ctrl+G", modifier:"ctrl", isNote});
        assert.equal(picked?.kind, "toggle-grace-entry");
        assert.equal(picked?.value, "acciaccatura");
    }
    assert.equal(simpleEntry({physical:"Ctrl+G", modifier:"ctrl", staffGroup:"tablature"}), null);
    assert.equal(simpleEntry({physical:"Ctrl+G", modifier:"ctrl", inputMethod:"by-duration"}), null);
    assert.equal(simpleEntry({physical:"Ctrl+G", modifier:"ctrl", settings:{scoreShortcuts:{graceEntryTool:""}}}), null);
    assert.equal(simpleEntry({physical:"Ctrl+G", modifier:"ctrl", settings:{scoreShortcuts:{graceEntryTool:"Ctrl+Shift+G"}}}), null);
    assert.equal(simpleEntry({physical:"Ctrl+Shift+G", modifier:"ctrl-shift", settings:{scoreShortcuts:{graceEntryTool:"Ctrl+Shift+G"}}})?.kind, "toggle-grace-entry");
});

test("Reprise shortcut overrides can move or disable the pointer-tuplet binding", () => {
    const settings = {scoreShortcuts:{pointerTuplet:"Ctrl+J"}};
    assert.equal(simpleEntry({settings, physical:"Ctrl+9", modifier:"ctrl"}), null);
    assert.equal(simpleEntry({settings, physical:"Ctrl+J", modifier:"ctrl"})?.kind, "toggle-pointer-tuplet");
    assert.equal(simpleEntry({settings:{scoreShortcuts:{pointerTuplet:""}},physical:"Ctrl+9",modifier:"ctrl"}), null);
});

test("Simple Entry Shift+Backspace invokes the ordinary delete only on eligible staff types", () => {
    for (const staffGroup of ["standard","tablature"])
        assert.equal(simpleEntry({staffGroup, physical:"Shift+Backspace"})?.kind, "delete-selected-entry");
    for (const input of [
        {physical:"Backspace"}, {physical:"Ctrl+Backspace"}, {physical:"Shift+Backspace",staffGroup:"percussion"},
        {physical:"Shift+Backspace",inputMethod:"by-duration"}
    ]) assert.equal(simpleEntry(input), null);
});

test("Simple Entry distinguishes selected-note alteration, numeric semitones, and stem reset", () => {
    for (const [physical, value] of [["=","sharp"], ["-","flat"], ["N","natural"], ["Shift+=","double-sharp"], ["Shift+_","double-flat"]]) {
        assert.equal(simpleEntry({physical, isNote:true})?.kind, "set-accidental");
        assert.equal(simpleEntry({physical, isNote:true})?.value, value);
        assert.equal(simpleEntry({physical, isNote:false}), null);
    }
    for (const [physical, value] of [["Num++","chromatic-up"], ["Num+-","chromatic-down"], ["Alt+Down","diatonic-down"], ["Shift+Up","octave-up"]]) {
        assert.equal(simpleEntry({physical, isNote:true})?.kind, "adjust-note-pitch");
        assert.equal(simpleEntry({physical, isNote:true})?.value, value);
    }
    assert.equal(simpleEntry({physical:"L", isNote:true, stemUp:true})?.value, "down");
    assert.equal(simpleEntry({physical:"L", isNote:true, stemUp:false})?.value, "up");
    assert.equal(simpleEntry({physical:"Shift+L", isNote:true, stemUp:false})?.value, "auto");
    assert.equal(simpleEntry({physical:"Shift+L", isNote:true}), null);
});

test("contextual parentheses use the plugin binding, independent of exact native conflicts", () => {
    const key = scope.exports.profileNoteKey;
    assert.equal(key({sequence:"P"}), "toggle-accidental-parentheses");
    assert.equal(key({sequence:"P", nativeCommands:["command://custom/action"]}), "toggle-accidental-parentheses");
    assert.equal(key({sequence:"S"}), "");
    const settings = {scoreShortcuts:{accidentalParentheses:"Ctrl+J"}};
    assert.equal(key({sequence:"P", settings}), "");
    assert.equal(key({sequence:"Ctrl+J", settings}), "toggle-accidental-parentheses");
    assert.equal(key({sequence:"P", settings:{scoreShortcuts:{accidentalParentheses:""}}}), "");
});

test("dispatches normal score beam in two phases, ignoring auto-repeat mutations", () => {
    const key = scope.exports.profileNoteKey;
    routed.length = 0;
    assert.equal(key({sequence:"ù", phase:"override"}), true);
    assert.equal(key({sequence:"Ù", phase:"press", repeat:true}), true);
    assert.equal(key({sequence:"Ù", phase:"press"}), true);
    assert.deepEqual(routed, [["beam-preview","toggle",undefined],["beam-preview","toggle",undefined],["beam-edit","toggle",undefined]]);
});

test("Speedy beaming and ties use the actual cursor, never a separate selected note", () => {
    const key = scope.exports.profileNoteKey;
    routed.length = 0;
    const context = {noteEntry:true, cursorTarget:true, phase:"press"};
    assert.equal(key({...context, sequence:"B"}), true);
    assert.equal(key({...context, sequence:"Shift+B"}), true);
    assert.equal(key({...context, sequence:"\\"}), true);
    assert.equal(key({...context, sequence:"Shift+M"}), true);
    assert.equal(key({sequence:"Shift+M", phase:"press"}), "");
    assert.equal(key({...context, sequence:"Ctrl+="}), true);
    assert.equal(key({...context, sequence:"Ctrl+F", phase:"override"}), true);
    assert.equal(key({...context, sequence:"Ctrl+Shift+F"}), true);
    assert.deepEqual(routed, [
        ["beam-edit","toggle",chord],["beam-edit","automatic",chord],
        ["beam-edit","toggle-flatten",chord],["beam-edit","toggle-flatten",chord],["tie",note,false],
        ["direction","flip",note,true],["direction","automatic",note,false]
    ]);
    const live = score.inputEntry;
    score.inputEntry = () => null;
    try {
        routed.length = 0;
        assert.equal(key({...context, sequence:"Ctrl+="}), false);
        assert.equal(key({...context, sequence:"B"}), false);
        assert.deepEqual(routed, []);
    } finally { score.inputEntry = live; }
});
test("Speedy asterisk changes only the existing accidental visibility", () => {
    const key = scope.exports.profileNoteKey;
    const context = {noteEntry:true, cursorTarget:true, phase:"press"};
    const types = scope.api.engraving.Element;
    const history = [];
    types.ACCIDENTAL = 4;
    score.startCmd = () => history.push("begin");
    score.endCmd = rollback => history.push(rollback ? "cancel" : "commit");
    const accidental = {type:4, visible:true, accidentalType:2, accidentalBracket:1};
    Object.assign(note,{visible:true, accidental, pitch:61, tpc1:21, tpc2:21});
    try {
        assert.equal(key({...context, sequence:"Num+*", phase:"override"}), true);
        assert.equal(key({...context, sequence:"Num+*", repeat:true}), true);
        assert.equal(accidental.visible, true);
        assert.deepEqual(history, []);
        assert.equal(key({...context, sequence:"Num+*"}), true);
        assert.equal(accidental.visible, false);
        assert.equal(key({...context, sequence:"Shift+*"}), true);
        assert.equal(accidental.visible, true);
        assert.deepEqual([note.pitch,note.tpc1,note.tpc2,accidental.accidentalType,accidental.accidentalBracket], [61,21,21,2,1]);
        assert.equal(key({...context, cursorTarget:false, sequence:"Num+*"}), "");
        assert.equal(key({...context, sequence:"Ctrl+Num+*"}), "");
        score.selection.isRange = true;
        assert.equal(key({...context, sequence:"Num+*"}), false);
        score.selection.isRange = false;
        chord.notes.push({type:3, accidental});
        assert.equal(key({...context, sequence:"Num+*"}), false);
        chord.notes.pop();
        note.accidental = null;
        assert.equal(key({...context, sequence:"Num+*"}), false);
        assert.deepEqual(history, ["begin","commit","begin","commit"]);
    } finally {
        score.selection.isRange = false;
        chord.notes.splice(1);
        for (const name of ["visible","accidental","pitch","tpc1","tpc2"]) delete note[name];
        delete types.ACCIDENTAL;
        delete score.startCmd;
        delete score.endCmd;
    }
});

test("Simple Alt duration aliases edit the selected entry, not the pending value", () => {
    const digits = ["64th","32nd","16th","eighth","quarter","half","whole","breve"];
    for (const settings of [{}, {finaleSimpleLaptop:true}]) {
        for (let i=1;i<=8;i++) {
            for (const physical of ["Alt+"+i, "Alt+Num+"+i]) {
                const expected = simpleEntry({physical, settings, hasTimedEntry:true});
                assert.equal(expected?.kind, "retime-selected-entry");
                assert.equal(expected?.value, digits[i-1]);
                assert.equal(simpleEntry({physical,settings}), null);
                assert.equal(simpleEntry({physical,settings,hasTimedEntry:true,staffGroup:"tablature"}), null);
            }
        }
        for (const physical of ["Alt+0", "Alt+`"])
            assert.equal(simpleEntry({physical,settings,hasTimedEntry:true})?.value, "128th");
        for (const physical of ["Ctrl+Alt+4", "Alt+Num+0", "Alt+Shift+4"])
            assert.equal(simpleEntry({physical,settings,hasTimedEntry:true}), null);
    }
});
test("Standard Simple Entry sets a pending rest duration only for Ctrl plus keypad 1 through 8", () => {
    const values = ["64th","32nd","16th","eighth","quarter","half","whole","breve"];
    for (let i=1;i<=8;i++) {
        const input = {physical:"Ctrl+Num+"+i,keypad:true,modifier:"ctrl"};
        for (const hasTimedEntry of [false,true]) {
            const result = simpleEntry({...input,hasTimedEntry});
            assert.equal(result?.kind, "prepare-duration");
            assert.equal(result?.value, values[i-1]);
            assert.equal(result?.rest, true);
        }
        assert.equal(simpleEntry({...input,physical:"Ctrl+"+i,keypad:false}), null);
        assert.equal(simpleEntry({...input,settings:{finaleSimpleLaptop:true}}), null);
        assert.equal(simpleEntry({...input,staffGroup:"tablature"}), null);
        assert.equal(simpleEntry({...input,staffGroup:"percussion"}), null);
        assert.equal(simpleEntry({...input,inputMethod:"by-duration"}), null);
    }
    assert.equal(simpleEntry({physical:"Ctrl+Num+0",keypad:true,modifier:"ctrl"}), null);
    assert.notEqual(simpleEntry({physical:"Ctrl+Num+9",keypad:true,modifier:"ctrl"})?.kind, "prepare-duration");
});

test("Simple backward ties target the immediately previous selected note, not the rest caret", () => {
    const key = scope.exports.profileNoteKey;
    const types = scope.api.engraving.Element;
    const restType = 4;
    types.REST = restType;
    const selectedChord = {type:types.CHORD, track:0, is: item => item === selectedChord};
    const selected = {type:types.NOTE, parent:selectedChord};
    const exactPrevious = {elementAt: track => track === 0 ? selectedChord : null};
    const laterRest = {type:restType, track:0, parent:{prev:exactPrevious}};
    const live = score.inputEntry, prior = score.selection;
    score.selection = {elements:[selected]};
    score.inputEntry = () => laterRest;
    const context = {noteEntry:true,cursorTarget:false,phase:"press"};
    try {
        routed.length = 0;
        for (const sequence of ["Shift+T","Ctrl+Num+/"]) {
            assert.equal(key({...context, sequence, phase:"override"}), true);
            assert.equal(key({...context, sequence}), true);
        }
        assert.equal(routed.length,4);
        assert.ok(routed.every(([, target]) => target === selected));
        const original = laterRest.parent.prev;
        laterRest.parent.prev = {elementAt:() => laterRest, prev:original};
        assert.equal(key({...context,sequence:"Shift+T"}),false);
        laterRest.parent.prev = original;
        laterRest.track = 1;
        assert.equal(key({...context,sequence:"Shift+T"}),false);
        laterRest.track = 0;
        score.selection.isRange = true;
        assert.equal(key({...context,sequence:"Shift+T"}),false);
        score.selection.isRange = false;
        assert.equal(key({...context,cursorTarget:true,sequence:"Shift+T"}),false);
        assert.equal(routed.length,4);
    } finally {
        score.inputEntry = live;
        score.selection = prior;
        delete types.REST;
    }
});

test("physical Windows Italian row 7 adds octave above or below only in standard Simple Entry", () => {
    const row = {key:"7", shiftedSlashRowDigit:"7", isNote:true};
    assert.equal(simpleEntry({...row, modifier:"plain", physical:"7", text:"7"})?.value, 8);
    for (const physical of ["/", "Shift+/", "Shift+7"])
        assert.equal(simpleEntry({...row, modifier:"shift", physical, text:"/"})?.value, -8);
    assert.equal(simpleEntry({...row, modifier:"plain", physical:"7", shiftedSlashRowDigit:undefined})?.value, 7);
    assert.equal(simpleEntry({...row, modifier:"plain", physical:"Num+/", keypad:true}), null);
    assert.equal(simpleEntry({...row, modifier:"shift", physical:"Shift+/", isNote:false}), null);
    assert.equal(simpleEntry({...row, modifier:"shift", physical:"Shift+/", staffGroup:"tablature"}), null);
    assert.equal(simpleEntry({...row, modifier:"shift", physical:"Shift+/", inputMethod:"by-duration"}), null);
    const laptop = {finaleSimpleLaptop:true};
    assert.equal(simpleEntry({...row, modifier:"plain", physical:"7", settings:laptop})?.value, "whole");
});

test("selection and Simple distinguish both rows without turning keypad values into edits", () => {
    for (const inputMethod of ["by-note-name","selection"]) {
        const pick = input => simpleEntry({inputMethod, hasTimedEntry:true, isNote:true, ...input});
        const italian = {key:"7", shiftedSlashRowDigit:"7"};
        assert.equal(pick({...italian, physical:"7", modifier:"plain"})?.value,8);
        assert.equal(pick({...italian, physical:"/", modifier:"shift"})?.value,-8);
        assert.equal(pick({key:"", physical:"/", modifier:"plain"})?.value,8);
        assert.equal(pick({key:"", physical:"Shift+/", modifier:"shift"})?.value,-8);
        assert.equal(pick({physical:"Num+/", modifier:"plain", keypad:true}),null);
        assert.equal(pick({physical:"Shift+Num+/", modifier:"shift", keypad:true})?.kind,"handled");
        const values=["","64th","32nd","16th","eighth","quarter","half","whole","breve"];
        for (let n=1;n<=8;n++) {
            const result=pick({key:String(n),physical:"Num+"+n,modifier:"plain",keypad:true});
            assert.equal(result.kind,"prepare-duration");
            assert.equal(result.value,values[n]);
        }
        assert.equal(pick({key:"7",physical:"Shift+Num+7",modifier:"shift",keypad:true}),null);
    }
    for (const input of [{hasTimedEntry:false},{staffGroup:"tablature"},{staffGroup:"percussion"}]) {
        assert.equal(simpleEntry({inputMethod:"selection",hasTimedEntry:true,isNote:true,key:"7",physical:"7",modifier:"plain",...input}),null);
    }
});

test("row 9 creates the selected-duration triplet only in pitched Simple Entry", () => {
    const row = {inputMethod:"by-note-name", staffGroup:"standard", hasTimedEntry:true,
        key:"9", physical:"9", text:"9", modifier:"plain", keypad:false};
    const triplet = {kind:"create-selected-tuplet", value:{numerator:3, denominator:2}};
    assert.deepEqual(JSON.parse(JSON.stringify(simpleEntry(row))), triplet);
    assert.deepEqual(JSON.parse(JSON.stringify(simpleEntry({...row, settings:{finaleSimpleLaptop:true}}))), triplet);
    for (const context of [{hasTimedEntry:false},{staffGroup:"tablature"},{staffGroup:"percussion"},
        {inputMethod:"selection"},{inputMethod:"by-duration"},{inputMethod:"text"},
        {physical:"Num+9",keypad:true},{physical:"Shift+9",modifier:"shift"}]) {
        assert.equal(simpleEntry({...row,...context}), null);
    }
});

test("standard Simple Entry uses left-Ctrl-Alt-Shift physical row durations, not AltGr or keypad", () => {
    const chord = {inputMethod:"by-note-name", staffGroup:"standard", hasTimedEntry:false,
        modifier:"ctrl-alt-shift", keypad:false, text:")"};
    const values = ["128th","64th","32nd","16th","eighth","quarter","half","whole","breve"];
    for (const [digit,value] of values.entries()) {
        const key = String(digit);
        assert.deepEqual({...simpleEntry({...chord,key,physical:"Ctrl+Alt+Shift+"+key})},
            {kind:"prepare-duration",value});
    }
    const zero = {...chord,key:"0",physical:"Ctrl+Alt+Shift+0"};
    for (const context of [{modifier:"altgr"},{modifier:"ctrl-alt"},{inputMethod:"selection"},
        {inputMethod:"by-duration"},{staffGroup:"tablature"},{staffGroup:"percussion"},
        {keypad:true},{settings:{finaleSimpleLaptop:true}}]) {
        assert.equal(simpleEntry({...zero,...context}),null);
    }
});

test("Finale standard backslash spells exactly one selected note, without stealing the Italian row aliases", () => {
    const backslash = {physical:"\\", modifier:"plain", isNote:true};
    assert.equal(simpleEntry(backslash)?.kind,"spell-note-enharmonically");
    assert.equal(simpleEntry({...backslash,inputMethod:"selection",hasTimedEntry:true})?.kind,"spell-note-enharmonically");
    for (const extra of [
        {isNote:false}, {modifier:"shift"}, {keypad:true}, {key:"7"}, {staffGroup:"tablature"},
        {staffGroup:"percussion"}, {inputMethod:"by-duration"}, {inputMethod:"repitch"}, {settings:{finaleSimpleLaptop:true}}
    ]) assert.notEqual(simpleEntry({...backslash,...extra})?.kind,"spell-note-enharmonically");
    assert.equal(simpleEntry({physical:"7",key:"7",modifier:"plain",shiftedSlashRowDigit:"7",isNote:true})?.value,8);
    assert.equal(simpleEntry({physical:"Shift+/",key:"7",modifier:"shift",shiftedSlashRowDigit:"7",isNote:true})?.value,-8);
});

test("Italian pending sharp accepts true left Alt and main plus only", () => {
    const alias = {physical:"Alt++",modifier:"alt",leftAlt:true};
    assert.equal(simpleEntry(alias)?.value,"sharp");
    assert.equal(simpleEntry({physical:"Alt+=",modifier:"alt"})?.value,"sharp");
    for (const extra of [
        {leftAlt:false}, {modifier:"ctrl-alt"}, {keypad:true}, {physical:"Alt+Num++"}, {inputMethod:"selection",hasTimedEntry:true},
        {inputMethod:"by-duration"}, {staffGroup:"tablature"}, {settings:{finaleSimpleLaptop:true}}
    ]) assert.notEqual(simpleEntry({...alias,...extra})?.kind,"set-pending-accidental");
});

test("Finale score Alt+slash toggles beam slope while Speedy keeps its independent alias", () => {
    const key = scope.exports.profileNoteKey;
    routed.length = 0;
    assert.equal(key({sequence:"Alt+/",phase:"override"}),true);
    assert.equal(key({sequence:"Alt+/",phase:"press",repeat:true}),true);
    assert.equal(key({sequence:"Alt+/",phase:"press"}),true);
    assert.equal(key({sequence:"Alt+/",phase:"press",noteEntry:true,cursorTarget:true}),"");
    assert.equal(key({sequence:"\\",phase:"press",noteEntry:true,cursorTarget:true}),true);
    assert.equal(key({sequence:"\\",phase:"press"}),"");
    assert.deepEqual(routed,[
        ["beam-preview","toggle-flatten",undefined],["beam-preview","toggle-flatten",undefined],["beam-edit","toggle-flatten",undefined],
        ["beam-edit","toggle-flatten",chord]
    ]);
});

test("Finale standard Simple Backspace clears while Delete and Shift+Backspace stay separate", () => {
    const backspace = {physical:"Backspace",modifier:"plain",hasTimedEntry:true,isNote:true};
    assert.equal(simpleEntry(backspace)?.kind,"clear-note-entry-selection");
    assert.equal(simpleEntry({...backspace,hasTimedEntry:false,isNote:false})?.kind,"clear-note-entry-selection");
    assert.equal(simpleEntry({...backspace,physical:"Shift+Backspace",modifier:"shift"})?.kind,"delete-selected-entry");
    assert.equal(simpleEntry({...backspace,physical:"Del"}),null);
    for (const extra of [
        {keypad:true}, {modifier:"ctrl"}, {inputMethod:"selection"}, {inputMethod:"by-duration"}, {inputMethod:"repitch"},
        {staffGroup:"tablature"}, {staffGroup:"percussion"}, {settings:{finaleSimpleLaptop:true}}
    ]) assert.equal(simpleEntry({...backspace,...extra}),null);
});

test("Finale standard Simple Ctrl+arrows request selection navigation only", () => {
    for (const direction of ["up","down"]) {
        const input = {physical:direction === "up" ? "Ctrl+Up" : "Ctrl+Down",modifier:"ctrl",isNote:true};
        const action = simpleEntry(input);
        assert.equal(action?.kind,"navigate-note-selection");
        assert.equal(action?.value,direction);
        assert.equal(simpleEntry({...input,isNote:false})?.kind,"navigate-note-selection");
        for (const extra of [
            {keypad:true}, {modifier:"plain"}, {inputMethod:"selection",hasTimedEntry:true}, {inputMethod:"by-duration"},
            {inputMethod:"repitch"}, {staffGroup:"tablature"}, {staffGroup:"percussion"}, {settings:{finaleSimpleLaptop:true}}
        ]) assert.equal(simpleEntry({...input,...extra}),null);
    }
});
