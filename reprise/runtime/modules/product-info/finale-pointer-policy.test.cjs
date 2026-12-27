// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
test("Playback key and fallback choices belong to the profile, including entry context", () => {
    const {profilePlaybackKeys, profilePlaybackBinding} = scope.exports;
    assert.equal(JSON.stringify(profilePlaybackKeys), '["Space"]');
    for (const [modifiers, fallback] of [["plain","play"], ["shift","play-selection"], ["ctrl","pause-and-select"], ["ctrl-shift",""]]) {
        assert.equal(profilePlaybackBinding({key:"Space", modifiers, noteEntry:false}), fallback);
        assert.equal(profilePlaybackBinding({key:"Space", modifiers, noteEntry:true}),
            modifiers.startsWith("ctrl") ? fallback : null);
    }
    assert.equal(profilePlaybackBinding({key:"A", modifiers:"ctrl"}), null);
    assert.equal(profilePlaybackBinding({key:"Space", modifiers:"ctrl-alt"}), null);
});

test("Selection activation shares note and marking targets, not range or pointer-surface actions", () => {
    const activate = scope.exports.profileSelectionActivation;
    const input = {physical:"Return", base:"Return", settings:{}};
    assert.equal(JSON.stringify(scope.exports.profileSelectionActivationKeys), '["Return","Enter"]');
    assert.equal(activate({...input, base:"X", physical:"X", type:"Note"}), null);
    for (const [type, action] of [
        ["Note", "start-note-input"], ["Chord", "start-note-input"],
        ["Dynamic", "metatools-select-expression-tool"], ["Fermata", "metatools-select-articulation-tool"],
        ["HairpinSegment", "smart-slur-select-tool"], ["TieSegment", ""], ["Measure", ""], ["Rest", ""], ["", ""]
    ]) {
        const result = activate({...input, type});
        if (!action) assert.equal(result, null);
        else if (action === "start-note-input") assert.equal(result.kind, action);
        else {
            assert.equal(result.kind, "dispatch-selection");
            assert.equal(result.code, action);
        }
    }
    assert.equal(activate({...input, type:"Note", settings:{finaleBehaviors:{selectionDoubleClick:false}}}), null);
    assert.equal(activate({...input, type:"Note", settings:{scoreShortcuts:{accidentalParentheses:"Return"}}}), null);
    assert.equal(activate({type:"Note", physical:"Num+Enter", base:"Enter",
        settings:{scoreShortcuts:{beamToggle:"Enter"}}}), null);
});

test("Selection double-click chooses a tool or a measure, without replaying a first click", () => {
    const selection = scope.exports.createSelectionPointer();
    for (const [type, action] of [
        ["Note", "note"], ["Measure", "measure"], ["Articulation", "metatools-select-articulation-tool"],
        ["Dynamic", "metatools-select-expression-tool"], ["HairpinSegment", "smart-slur-select-tool"],
        ["SlurSegment", "smart-slur-select-tool"], ["", null], ["Lyrics", null]
    ]) {
        const calls = [];
        const port = {selectionHitType: () => type, storedSettings: () => ({}), platformDragDistance: () => 6,
            startNoteInputAtNotehead: (...p) => calls.push(["note", ...p]),
            rememberMeasureSurfaceSelectionAt: (...p) => calls.push(["remember", ...p]),
            selectMeasureSurfaceAt: (...p) => calls.push(["measure", ...p]),
            selectHitElement: (...p) => calls.push(["mark", ...p])};
        assert.equal(selection.begin(port, 12, 20, false, "plain"), false);
        assert.deepEqual(calls.splice(0), [["remember", 12, 20]]);
        assert.equal(selection.begin(port, 12, 20, true, "ctrl"), false);
        assert.equal(selection.begin(port, 12, 20, true, "plain"), !!action);
        const result = selection.finish(port, 12, 20, "plain");
        if (!action) { assert.equal(result, false); assert.deepEqual(calls, []); }
        else if (action === "note") { assert.equal(result, true); assert.deepEqual(calls, [["note", 12, 20]]); }
        else if (action === "measure") { assert.equal(result, true); assert.deepEqual(calls, [["measure", 12, 20, 12, 20, true, true]]); }
        else { assert.equal(result, action); assert.deepEqual(calls, [["mark", 12, 20, type]]); }
    }
});

test("Selection double-click does not switch on drag, modifier change, stale target or opt out", () => {
    const selection = scope.exports.createSelectionPointer();
    let type = "Note";
    let enabled = false;
    const port = {selectionHitType: () => type, storedSettings: () => ({finaleBehaviors:{selectionDoubleClick:enabled}}),
        platformDragDistance: () => 6, startNoteInputAtNotehead() { assert.fail("Cannot start input"); }};
    assert.equal(selection.begin(port, 12, 20, true, "plain"), false);
    enabled = true;
    for (const [x, modifier, releaseType] of [[22, "plain", "Note"], [12, "shift", "Note"], [12, "plain", "Measure"]]) {
        type = "Note";
        assert.equal(selection.begin(port, 12, 20, true, "plain"), true);
        type = releaseType;
        assert.equal(selection.finish(port, x, 20, modifier), true);
    }
});
test("Selection requests a measure stack on valid plain release only", () => {
    const selection = scope.exports.createSelectionPointer();
    const calls = [];
    let enabled = false;
    const port = {selectionHitType: () => "Measure",
        storedSettings: () => ({finaleBehaviors:{selectionDoubleClick:enabled}}),
        platformDragDistance: () => 6,
        rememberMeasureSurfaceSelectionAt: (...args) => calls.push(["remember", ...args]),
        selectMeasureSurfaceAt: (...args) => calls.push(["select", ...args])};
    assert.equal(selection.begin(port, 12, 20, false, "plain"), false);
    assert.equal(selection.begin(port, 12, 20, true, "plain"), false);
    assert.deepEqual(calls, []);
    enabled = true;
    assert.equal(selection.begin(port, 12, 20, false, "plain"), false);
    assert.equal(selection.begin(port, 12, 20, true, "plain"), true);
    assert.deepEqual(calls, [["remember", 12, 20]]);
    assert.equal(selection.finish(port, 12, 20, "shift"), true);
    assert.deepEqual(calls.splice(0), [["remember", 12, 20]]);
    assert.equal(selection.begin(port, 16, 25, true, "plain"), true);
    assert.equal(selection.finish(port, 17, 26, "plain"), true);
    assert.deepEqual(calls, [["select", 16, 25, 17, 26, true, true]]);
    assert.equal(selection.finish(port, 17, 26, "plain"), false);
});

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
test("Space and click keeps continuous playback rather than scrubbing", () => {
    const {calls, key, pointer, policy} = harness();
    assert.equal(key("press", "plain", {nativeFallback:"play"}), true);
    assert.equal(policy.hover({inside:true, modifiers:"plain", x:20, y:5}), false);
    assert.equal(pointer("press", "plain", 20), true);
    assert.equal(pointer("release", "plain", 20), true);
    assert.equal(key("release", "plain", {nativeFallback:"play"}), true);
    assert.deepEqual(calls, [[20, false]]);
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
test("held scrub auditions pointer hover without a click and stops after release", () => {
    const {calls, key, policy} = harness();
    for (const [modifiers, staffOnly, nativeFallback] of [["ctrl", false, "pause-and-select"], ["ctrl-shift", true, ""]]) {
        assert.equal(key("override", modifiers, {nativeFallback}), true);
        assert.equal(policy.tracksPointer(), false);
        assert.equal(key("press", modifiers, {nativeFallback}), true);
        assert.equal(policy.tracksPointer(), true);
        assert.equal(policy.hover({inside:true, modifiers, x:20, y:5}), true);
        assert.equal(policy.hover({inside:false, modifiers, x:25, y:5}), false);
        assert.equal(policy.hover({inside:true, modifiers:"plain", x:25, y:5}), false);
        assert.equal(key("release", modifiers, {nativeFallback}), true);
        assert.equal(policy.tracksPointer(), false);
        assert.equal(policy.hover({inside:true, modifiers, x:30, y:5}), false);
        assert.deepEqual(calls.splice(0), [["scrub",20,staffOnly]]);
    }
    assert.equal(key("press", "plain", {nativeFallback:"play"}), true);
    assert.equal(policy.tracksPointer(), false);
});


test("note input auditions both staff scopes without falling back to playback, copy or note input", () => {
    const {calls, key, pointer, policy} = harness(true);
    const noteEntry = {noteEntry:true};
    assert.equal(key("override", "plain", noteEntry), false);
    assert.equal(key("press", "shift", noteEntry), false);
    assert.equal(pointer("press", "ctrl", 20, noteEntry), false);
    assert.equal(key("press", "ctrl", {...noteEntry, blocked:true}), false);
    assert.equal(key("press", "ctrl", {...noteEntry, settings:{finaleBehaviors:{cursorScrub:false}}}), false);
    for (const [modifiers, staffOnly, nativeFallback] of [["ctrl", false, "pause-and-select"], ["ctrl-shift", true, ""]]) {
        const input = {...noteEntry, nativeFallback};
        assert.equal(key("override", modifiers, input), true);
        assert.equal(key("press", modifiers, input), true);
        assert.equal(policy.hover({inside:true, modifiers, x:20, y:5}), true);
        assert.equal(pointer("press", modifiers, -1, noteEntry), true); // A miss still belongs to the audition.
        assert.equal(pointer("move", modifiers, 25, noteEntry), true);
        assert.equal(key("release", "plain", input), true); // Space can be released after Ctrl.
        assert.equal(pointer("release", "plain", 25, noteEntry), true);
        assert.equal(pointer("press", "plain", 25, noteEntry), false);
        assert.equal(policy.tracksPointer(), false);
        assert.deepEqual(calls.splice(0), [["scrub",20,staffOnly],["scrub",-1,staffOnly],["scrub",25,staffOnly]]);
    }
});

test("staff-only hover distinguishes simultaneous onsets on two staves", () => {
    const env = {exports:{}, require(name) {
        if (name === "./sticky-articulation-routing.js") return {reset() {}};
        if (name === "./finale-shorter-entry.js") return {};
        assert.equal(name, "./finale-pointer-policy.js");
        return scope.exports;
    }};
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "finale-pointer.js"), "utf8"), env);
    const adapter = env.exports;
    let staff;
    const calls = [];
    const host = {sampleOnset(x,y) { staff = y; return {onset:String(x), staff:String(y), sameStaff:false}; },
        holdSampledOnset(only) { calls.push([staff,only]); return true; },
        stopHeldAudition() { calls.push(["stop"]); }};
    const key = phase => adapter.profileKey(host, {active:true,key:"Space",phase,modifiers:"ctrl-shift"});
    const hover = (x,y) => adapter.profilePointerPosition(host, {inside:true,modifiers:"ctrl-shift",x,y});
    assert.equal(key("press").trackPointer, true);
    hover(20,0);
    hover(20,0);
    hover(20,1);
    assert.equal(key("release").trackPointer, false);
    hover(20,2);
    assert.deepEqual(calls, [[0,true],[1,true],["stop"]]);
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
    const host = {platformDragDistance:() => 8, previewNativeAlignedCopyAt:() => true,
        commitNativeAlignedCopyAt:(x,y) => writes.push([x,y])};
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

test("configured Simple Entry tools take precedence over built-in edit and rest keys", () => {
    const pitched = {physical:"Shift+Backspace", modifier:"shift", hasTimedEntry:true};
    assert.equal(simpleEntry({...pitched, settings:{scoreShortcuts:{graceEntryTool:"Shift+Backspace"}}})?.kind,
        "toggle-grace-entry");
    assert.equal(simpleEntry(pitched)?.kind, "delete-selected-entry");
    const tab = {staffGroup:"tablature", physical:"Tab", hasTimedEntry:true};
    assert.equal(simpleEntry({...tab, settings:{scoreShortcuts:{tabDefaultTuplet:"Tab"}}})?.kind, "create-selected-tuplet");
    assert.equal(simpleEntry(tab)?.kind, "insert-rest");
    const move = {physical:"Ctrl+Up", modifier:"ctrl", hasTimedEntry:true};
    assert.equal(simpleEntry({...move, settings:{scoreShortcuts:{pointerTuplet:"Ctrl+Up"}}})?.kind, "toggle-pointer-tuplet");
    assert.equal(simpleEntry(move)?.kind, "navigate-note-selection");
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
test("Simple Entry retimes a directly hit notehead with a shorter or longer prepared duration", () => {
    const input = {inputMethod:"by-note-name", staffGroup:"standard", target:"notehead", preparedIsShorter:true};
    const pick = scope.exports.profileNoteInputPointer;
    assert.equal(pick(input), "vertical-note-drag-retime");
    assert.equal(pick({...input, preparedIsShorter:false, preparedIsLonger:false}), "vertical-note-drag-or-remove-chord-note");
    assert.equal(pick({...input, preparedIsShorter:false, preparedIsLonger:false,
        settings:{finaleBehaviors:{simpleEntryVerticalDrag:false}}}), ""); // Native toggle remains available.
    assert.equal(pick({...input, settings:{finaleBehaviors:{simpleEntryVerticalDrag:false}}}), "retime-to-prepared-duration");
    assert.equal(pick({...input, preparedIsShorter:false, preparedIsLonger:true}), "vertical-note-drag-retime");
    assert.equal(pick({...input, preparedIsShorter:false, preparedIsLonger:true,
        settings:{finaleBehaviors:{shortenExistingChord:false}}}), "");
    for (const change of [{inputMethod:"by-duration"}, {staffGroup:"tablature"},
        {target:"other-pitch"}, {target:"rest"}]) assert.equal(pick({...input,...change}), "");
});

test("Profile interval selections use physical row keys, not shifted Italian text or keypad", () => {
    const input = {inputMethod:"interval-selection", modifier:"plain", physical:"8", key:"8"};
    assert.deepEqual({...simpleEntry(input)}, {kind:"interval", value:8, stock:"command://notation/set-duration/breve"});
    assert.deepEqual({...simpleEntry({...input, modifier:"shift", physical:"Shift+(", text:"("})},
        {kind:"interval", value:-8, stock:""});
    assert.equal(simpleEntry({...input, key:"3", physical:"3"})?.value, 3);
    assert.equal(simpleEntry({...input, keypad:true, physical:"Num+8"}), null);
    assert.equal(simpleEntry({...input, settings:{finaleSimpleLaptop:true}}), null);
});

test("Repitch alone requests a head-only transient preview", () => {
    const input = {inputMethod:"repitch", staffGroup:"standard"};
    const preview = scope.exports.profileNoteInputPreview;
    assert.deepEqual({...preview(input)}, {style:"head-only", horizontal:"target-column", vertical:"pointer-staff", maxStaffSpaces:2.25, durationIndicator:"hidden"});
    assert.equal(preview({...input, inputMethod:"by-note-name"}), "");
    assert.equal(preview({...input, staffGroup:"percussion"}), "");
    assert.equal(preview({...input, settings:{finaleBehaviors:{repitchVerticalDrag:false}}}), "");
});

test("Desktop rest zero differs from laptop duration and tablature fret", () => {
    const input = {inputMethod:"by-note-name",staffGroup:"standard",modifier:"plain",physical:"Num+0",key:"0",keypad:true};
    assert.equal(simpleEntry(input)?.kind,"insert-rest");
    assert.equal(simpleEntry({...input,physical:"0",keypad:false})?.kind,"insert-rest");
    assert.equal(simpleEntry({...input,physical:"0",keypad:false,settings:{finaleSimpleLaptop:true}})?.value,"128th");
    assert.equal(simpleEntry({...input,staffGroup:"tablature",settings:{finaleTabKeypad:true}})?.kind,"enter-fret");
    assert.equal(simpleEntry({...input,modifier:"ctrl",physical:"Ctrl+Num+0"}),null);
    assert.equal(simpleEntry({...input,inputMethod:"repitch"}),null);
});

test("Repitch duration tools switch once to Simple Entry, without retiming", () => {
    const input = {inputMethod:"repitch", staffGroup:"standard", modifier:"plain", keypad:true};
    const values = ["64th","32nd","16th","eighth","quarter","half","whole","breve"];
    for (const [i,value] of values.entries()) {
        const key = String(i+1), physical = "Num+"+key;
        assert.deepEqual({...simpleEntry({...input,key,physical})}, {kind:"prepare-duration-and-switch",method:"by-note-name",value});
        assert.equal(simpleEntry({...input,key,physical,modifier:"shift"}),null);
        assert.equal(simpleEntry({...input,key,physical,staffGroup:"tablature"}),null);
    }
    for (const value of [...values,"longa","128th","256th","512th","1024th"]) {
        const toolbar = {inputMethod:"repitch", staffGroup:"standard",source:"note-input-toolbar",command:"command://notation/set-duration/"+value};
        assert.deepEqual({...simpleEntry(toolbar)}, {kind:"prepare-duration-and-switch",method:"by-note-name",value});
        assert.equal(simpleEntry({...toolbar,inputMethod:"by-duration"}),null);
    }
    for (const command of ["command://notation/toggle-note-input/repitch","command://notation/set-duration/unknown","command://notation/set-duration/quarter/extra"])
        assert.equal(simpleEntry({...input,source:"note-input-toolbar",command}),null);
    assert.equal(simpleEntry({...input,physical:"Num+9",key:"9"}),null);
    assert.equal(simpleEntry({...input,physical:"Num+0",key:"0"}),null);
    assert.equal(simpleEntry({...input,physical:"8",key:"8",keypad:false}),null);
});

test("Repitch retains pitch keys and opts into a scoped vertical note drag", () => {
    const input = {inputMethod:"repitch", staffGroup:"standard", hasTimedEntry:true, isNote:true};
    for (const [physical, key, modifier] of [["A","A","plain"], ["Shift+A","A","shift"],
        ["8","8","plain"], ["Shift+8","8","shift"]]) {
        assert.equal(simpleEntry({...input, physical, key, modifier, keypad:physical.startsWith("Num+")}), null);
    }
    for (const duration of [{preparedIsShorter:true}, {preparedIsLonger:true}])
        assert.deepEqual({...scope.exports.profileNoteInputPointer({...input, target:"notehead", ...duration})},
            {operation:"replace-chord-pitch-at-column", maxStaffSpaces:2.25, auditionChangedPitch:true});
    assert.deepEqual({...scope.exports.profileNoteInputPointer({...input, target:"other"})},
        {operation:"replace-chord-pitch-at-column", maxStaffSpaces:2.25, auditionChangedPitch:true});
    assert.equal(scope.exports.profileNoteInputPointer({...input, target:"notehead", settings:{finaleBehaviors:{repitchVerticalDrag:false}}}), "");
    for (const staffGroup of ["tablature", "percussion"])
        assert.equal(scope.exports.profileNoteInputPointer({...input, staffGroup, target:"notehead"}), "");
});

test("Simple Entry dots the written note or rest, not the prepared duration", () => {
    for (const settings of [{}, {finaleSimpleLaptop:true}]) {
        for (const [physical, keypad] of [[".",false], ["Num+.",true]]) {
            const input = {settings, physical, keypad, modifier:"plain"};
            for (const isNote of [true,false])
                assert.equal(simpleEntry({...input, hasTimedEntry:true, isNote})?.kind, "toggle-selected-dot");
            assert.equal(simpleEntry({...input, hasTimedEntry:false}), null);
            assert.equal(simpleEntry({...input, hasTimedEntry:true, inputMethod:"selection"}), null);
            assert.equal(simpleEntry({...input, hasTimedEntry:true, inputMethod:"by-duration"}), null);
        }
        assert.equal(simpleEntry({settings, physical:"Ctrl+Num+.", keypad:true, modifier:"ctrl", hasTimedEntry:true})?.kind,
                     "toggle-pending-dots");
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

test("physical row 7 also adds sevenths for a selected region without a layout hint", () => {
    const region = {inputMethod:"interval-selection", key:"7", modifier:"plain", physical:"7"};
    assert.equal(simpleEntry(region)?.value, 7);
    for (const physical of ["/", "Shift+/", "Shift+7"])
        assert.equal(simpleEntry({...region, modifier:"shift", physical, text:"/"})?.value, -7);
    assert.equal(simpleEntry({...region, key:"8", physical:"8"})?.value, 8);
    assert.equal(simpleEntry({...region, key:"8", modifier:"shift", physical:"Shift+(", text:"("})?.value, -8);
});

test("physical Windows Italian row 7 adds seventh above or below only in standard Simple Entry", () => {
    const row = {key:"7", shiftedSlashRowDigit:"7", isNote:true};
    assert.equal(simpleEntry({...row, modifier:"plain", physical:"7", text:"7"})?.value, 7);
    for (const physical of ["/", "Shift+/", "Shift+7"])
        assert.equal(simpleEntry({...row, modifier:"shift", physical, text:"/"})?.value, -7);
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
        assert.equal(pick({...italian, physical:"7", modifier:"plain"})?.value,7);
        assert.equal(pick({...italian, physical:"/", modifier:"shift"})?.value,-7);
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
    assert.equal(simpleEntry({physical:"7",key:"7",modifier:"plain",shiftedSlashRowDigit:"7",isNote:true})?.value,7);
    assert.equal(simpleEntry({physical:"Shift+/",key:"7",modifier:"shift",shiftedSlashRowDigit:"7",isNote:true})?.value,-7);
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

test("optional Finale duration behaviors are independent and default on", () => {
    const input = {inputMethod:"by-note-name",staffGroup:"standard",target:"notehead",preparedIsShorter:true};
    const dot = {physical:"Num+.",modifier:"plain",hasTimedEntry:true,isNote:true,keypad:true};
    assert.equal(simpleEntry(dot)?.kind, "toggle-selected-dot");
    assert.equal(simpleEntry(dot)?.value, "native-gap");
    assert.equal(simpleEntry({...dot, physical:".", keypad:false})?.value, undefined);
    assert.equal(scope.exports.profileNoteInputPointer(input), "vertical-note-drag-retime");
    const noDot = {finaleBehaviors:{writtenDurationDot:false}};
    assert.equal(simpleEntry({...dot, settings:noDot}), null);
    assert.equal(scope.exports.profileEntryCommand({...input, ...dot, staffGroup:"tablature", settings:noDot}), null);
    assert.equal(scope.exports.profileNoteInputPointer({...input, settings:noDot}), "vertical-note-drag-retime");
    const noRetime = {finaleBehaviors:{shortenExistingChord:false}};
    assert.equal(simpleEntry({...dot, settings:noRetime})?.kind, "toggle-selected-dot");
    assert.equal(scope.exports.profileNoteInputPointer({...input, settings:noRetime}), "");
});

test("disabling looser passage copy keeps whole-measure Ctrl+click and disabling scrub leaves native shortcuts", () => {
    const env = {exports:{}, require(name) {
        if (name === "./sticky-articulation-routing.js") return {reset() {}};
        assert.equal(name, "./finale-pointer-policy.js");
        return scope.exports;
    }};
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "finale-pointer.js"), "utf8"), env);
    const adapter = env.exports;
    const calls = [];
    let settings = {finaleBehaviors:{partialCtrlClickCopy:false, cursorScrub:false}};
    const host = {storedSettings:() => settings, platformDragDistance:() => 8,
        previewRangeCopyAt:() => assert.fail("dialog whole-copy path reached"),
        previewNativeAlignedCopyAt:(x,y,partial,overlap) => (assert.equal(overlap, true), calls.push([partial ? "partial" : "whole",x,y]), true),
        commitNativeAlignedCopyAt:(x,y) => calls.push(["commit",x,y])};
    const key = (phase, modifiers, nativeFallback) => adapter.profileKey(host, {active:true,key:"Space",phase,modifiers,nativeFallback});
    for (const phase of ["override","press","release"]) {
        assert.equal(key(phase, "ctrl", "pause-and-select").consume, false);
        assert.equal(key(phase, "ctrl-shift", "").trackPointer, false);
    }
    assert.equal(key("press", "plain", "play").consume, true);
    assert.equal(key("release", "plain", "play").fallback, "play");
    assert.equal(adapter.begin(host, 60, 12, false, "", "ctrl"), true);
    assert.equal(adapter.finish(host, 61, 12, false, "", "ctrl"), true);
    settings = {};
    assert.equal(adapter.begin(host, 62, 12, false, "", "ctrl"), true);
    assert.equal(adapter.finish(host, 63, 12, false, "", "ctrl"), true);
    assert.deepEqual(calls, [["whole",60,12],["commit",61,12],["partial",62,12],["commit",63,12]]);
    assert.equal(key("press", "ctrl", "custom-command").consume, false);
    assert.equal(key("press", "ctrl", "pause-and-select").trackPointer, true);
});

test("disabling playback clicks and measure-copy gestures is independent of cursor scrub", () => {
    const env = {exports:{}, require(name) {
        if (name === "./sticky-articulation-routing.js") return {reset() {}};
        assert.equal(name, "./finale-pointer-policy.js");
        return scope.exports;
    }};
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "finale-pointer.js"), "utf8"), env);
    const adapter = env.exports;
    const host = {storedSettings:() => ({finaleBehaviors:{clickPlayback:false, measureCopyGestures:false}}),
        platformDragDistance:() => 8,
        previewRangeCopyAt:() => assert.fail("whole/multiple copy reached"),
        previewFilteredRangeCopyAt:() => assert.fail("filtered copy reached"),
        previewNativeAlignedCopyAt:() => assert.fail("native aligned copy reached")};
    const key = (phase, modifiers, nativeFallback) => adapter.profileKey(host, {active:true,key:"Space",phase,modifiers,nativeFallback});
    for (const [modifier, fallback] of [["plain","play"],["shift","play-selection"]])
        for (const phase of ["override","press","release"])
            assert.equal(key(phase, modifier, fallback).consume, false);
    for (const modifier of ["ctrl","ctrl-shift","ctrl-alt"])
        assert.equal(adapter.begin(host, 60, 12, false, "", modifier), false);
    assert.equal(key("press", "ctrl", "pause-and-select").trackPointer, true);
    assert.equal(key("release", "ctrl", "pause-and-select").trackPointer, false);
});

test("Keypad handoff and shifted Italian row octave remain distinct for a selected region", () => {
    const keypad = {inputMethod:"selection-start", modifier:"plain", physical:"Num+8", key:"8", keypad:true};
    assert.equal(simpleEntry(keypad)?.kind, "start-simple-entry");
    assert.equal(simpleEntry(keypad)?.value, "breve");
    assert.equal(simpleEntry({...keypad, inputMethod:"interval-selection"}), null);
    const octave = {inputMethod:"interval-selection", modifier:"shift", physical:"Shift+(", key:"8", text:"("};
    assert.equal(simpleEntry(octave)?.value, -8);
    assert.equal(simpleEntry({...octave, key:""}), null);
});

test("Selection starts Simple Entry only on plain numeric keypad durations", () => {
    const offer = scope.exports.profileEntryCommand;
    const input = {inputMethod:"selection-start", keypad:true, modifier:"plain"};
    const durations = ["64th", "32nd", "16th", "eighth", "quarter", "half", "whole", "breve"];
    for (const [i, value] of durations.entries()) {
        const physical = "Num+" + (i + 1);
        assert.equal(scope.exports.profileSelectionEntrySequences[i], physical);
        assert.equal(offer({...input,physical}).kind, "start-simple-entry");
        assert.equal(offer({...input,physical}).value, value);
        assert.equal(offer({...input,physical,keypad:false}), null);
        assert.equal(offer({...input,physical,modifier:"shift"}), null);
        assert.equal(offer({...input,physical,inputMethod:"by-duration"}), null);
    }
    assert.equal(offer({...input,physical:"Num+5",settings:{scoreShortcuts:{accidentalParentheses:"Num+5"}}}),null);
    for (const physical of ["Num+0","Num+9","Num+.","5","Num+Left","Ctrl+Num+5"]) {
        assert.equal(offer({...input,physical}),null);
    }
    assert.equal(offer({inputMethod:"by-note-name",staffGroup:"standard",physical:"Num+5",keypad:true,modifier:"plain"}).kind,
        "prepare-duration");
});
