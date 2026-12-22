// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

test("Speed Entry toolbar uses MIDI only with a compatible port and honored preference", () => {
    const source = fs.readFileSync(path.join(__dirname, "computer-keyboard-toggle.js"), "utf8");
    const calls = [];
    let compatible = false;
    let preferences = {};
    const tools = {
        hasCompatibleMidiInput: () => compatible,
        scopedToolPreferences: script => {
            assert.equal(script, "computer-keyboard.js");
            return preferences;
        },
        toggleRhythmicTool: (script, source, option) => {
            calls.push([script, source, option]);
            return true;
        }
    };
    const ctx = {require: () => tools, api: {log: {info() {}}}};
    vm.runInNewContext(source, ctx);
    ctx.toolbar();
    compatible = true;
    ctx.toolbar();
    preferences = {useHeldMidiPitches: false};
    ctx.toolbar();
    ctx.main();
    ctx.heldMidi();
    assert.deepEqual(calls.map(call => call[1]), ["keyboard", "physical-midi", "keyboard", "keyboard", "physical-midi"]);
});


test("Speed Entry asks for a plugin-overlay only when the host exposes cursor presentation", () => {
    const source = fs.readFileSync(path.join(__dirname, "computer-keyboard-toggle.js"), "utf8");
    const calls = [];
    const tools = {
        toggleRhythmicToolWithCursor: (...args) => { calls.push(args); return true; },
        toggleRhythmicTool: () => { throw new Error("Generic cursor-capable API should be preferred"); }
    };
    const ctx = {require: () => tools, api: {log: {info() {}}}};
    vm.runInNewContext(source, ctx);
    ctx.main();
    ctx.heldMidi();
    assert.deepEqual(calls, [
        ["computer-keyboard.js", "keyboard", "", "plugin-overlay"],
        ["computer-keyboard.js", "physical-midi", "held-midi", "plugin-overlay"]
    ]);
});

function loadComputerKeyboard(preferences) {
    const source = fs.readFileSync(path.join(__dirname, "computer-keyboard.js"), "utf8");
    const ctx = {require: name => {
        if (name === "MuseApi.NotationGestures") return {scopedToolPreferences: script => {
            assert.equal(script, "computer-keyboard.js");
            return preferences;
        }};
        const env = {exports:{}};
        vm.runInNewContext(fs.readFileSync(path.join(__dirname, name), "utf8"), env);
        return env.exports;
    }, exports:{}};
    vm.runInNewContext(source, ctx);
    return ctx.exports;
}

test("mouse mode and cursor overlay can be configured independently on activation", () => {
    const source = fs.readFileSync(path.join(__dirname, "computer-keyboard-toggle.js"), "utf8");
    const calls = [];
    let preferences = {};
    const tools = {
        scopedToolPreferences: script => {
            assert.equal(script, "computer-keyboard.js");
            return preferences;
        },
        toggleRhythmicToolWithCursor: (...args) => { calls.push(args); return true; }
    };
    const ctx = {require: () => tools, api: {log: {info() {}}}};
    vm.runInNewContext(source, ctx);
    for (const stockPointer of [false, true]) {
        for (const stockOverlay of [false, true]) {
            preferences = {cursorOnlyPointer: !stockPointer, pitchCursorOverlay: !stockOverlay};
            const script = loadComputerKeyboard(preferences);
            assert.equal(script.pointerInNoteInput, !stockPointer);
            assert.equal(script.noteInputPointerPolicy, stockPointer ? "native" : "cursor-only");
            ctx.main();
            ctx.heldMidi();
            assert.deepEqual(calls.splice(0), [
                ["computer-keyboard.js", "keyboard", "", stockOverlay ? "native" : "plugin-overlay"],
                ["computer-keyboard.js", "physical-midi", "held-midi", stockOverlay ? "native" : "plugin-overlay"]
            ]);
        }
    }
});

test("disabling measure navigation leaves stock keys available without disabling note durations", () => {
    const tool = loadComputerKeyboard({});
    const snapshot = {windows:true, generation:"a", rowDigit:"7", shiftedSlashRowDigit:"7"};
    const key = (symbol, settings, state = snapshot) =>
        tool.rhythmKey("press", symbol, true, false, false, true, "t", settings, false, state);
    assert.equal(key("]", {}).kind, "measure-move");
    assert.equal(key("]", {measureNavigation:false}), false);
    assert.equal(key("Right", {measureNavigation:false}, {windows:true, shift:true}), false);
    const host = {captureInputPosition:()=>true, platformDragDistance:()=>5,
        enterNoteInputAtCapturedPosition:()=>true, displayedStepAt:()=>2};
    assert.equal(tool.begin(host, 25, 30, false, ""), true);
    tool.finish(host, 25, 30);
    assert.equal(key("7", {measureNavigation:false}).duration.denominator, 1);
});

test("plugin draws one crossbar from the same staged pitch used to enter a note", () => {
    const source = fs.readFileSync(path.join(__dirname, "computer-keyboard.js"), "utf8");
    const ctx = {require: name => { const env = {exports:{}}; vm.runInNewContext(fs.readFileSync(path.join(__dirname, name), "utf8"), env); return env.exports; }, exports: {}};
    vm.runInNewContext(source, ctx);
    const tool = ctx.exports;
    assert.equal(tool.pointerInNoteInput, true);
    assert.equal(tool.noteInputPointerPolicy, "cursor-only");
    assert.equal(JSON.stringify(tool.fixedMidiCancelKeys), '["CapsLock"]');
    const host = {captureInputPosition:()=>true, captureStart:()=>{throw new Error("Do not require a notehead hit");}, platformDragDistance:()=>5,
        enterNoteInputAtCapturedPosition:()=>true, displayedStepAt: y => y === 70 ? 2 : 0};
    const geometry = {staffSpace:10, measureWidth:120, measureLeft:10, entryTop:56,
        entryHeight:55, entryX:35, referencePitchY:80, diatonicStepHeight:5};
    assert.equal(tool.inputOverlay(geometry).length, 5);
    assert.equal(tool.begin(host, 35, 70, false, ""), true);
    tool.finish(host, 35, 70);
    assert.equal(tool.inputOverlay(geometry)[5][1], 69);
    const snapshot = {windows:true, generation:"a", rowDigit:"7", shiftedSlashRowDigit:"7"};
    const entry = tool.rhythmKey("press", "7", true, false, false, true, "t", {}, false, snapshot);
    assert.equal(entry.notes[0].displayedStep, 2);
    assert.equal(entry.duration.denominator, 1);
    assert.equal(tool.rhythmKey("press", "Up", true, false, false, true, "t", {}, false, snapshot), true);
    assert.equal(tool.inputOverlay(geometry)[5][1], 64);
    tool.inputReset();
    assert.equal(tool.inputOverlay(geometry).length, 5);
});

test("the cursor-only tool relocates only on a completed click and never uses mouse entry", () => {
    const source = fs.readFileSync(path.join(__dirname, "computer-keyboard.js"), "utf8");
    const ctx = {require: name => { const env = {exports:{}}; vm.runInNewContext(fs.readFileSync(path.join(__dirname, name), "utf8"), env); return env.exports; }, exports: {}};
    vm.runInNewContext(source, ctx);
    const tool = ctx.exports;
    const calls = [];
    let accept = false;
    const host = {captureInputPosition:(x, y)=>{calls.push(["hit", x, y]); return x > 0;},
        captureStart:()=>false, platformDragDistance:()=>5,
        enterNoteInputAtCapturedPosition:(midi)=>{calls.push(["relocate", midi]); return accept;},
        displayedStepAt:y=>{calls.push(["pitch", y]); return 3;}};
    assert.equal(tool.begin(host, -1, 25, false, ""), false);
    assert.equal(tool.begin(host, 15, 25, true, ""), false);
    assert.equal(tool.begin(host, 15, 25, false, ""), true);
    tool.move(host, 28, 25);
    tool.finish(host, 28, 25);
    assert.deepEqual(calls, [["hit",-1,25], ["hit",15,25]]);
    assert.equal(tool.begin(host, 10, 25, false, ""), true);
    tool.finish(host, 10, 25);
    assert.deepEqual(calls.slice(-2), [["hit",10,25], ["relocate",false]]);
    accept = true;
    assert.equal(tool.begin(host, 10, 35, false, "held-midi"), true);
    tool.finish(host, 10, 37);
    assert.deepEqual(calls.slice(-3), [["hit",10,35], ["relocate",true], ["pitch",37]]);
});
