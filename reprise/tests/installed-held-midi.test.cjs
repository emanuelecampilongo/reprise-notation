// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const {test} = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const root = path.join(__dirname, "../runtime/modules/speed-entry");

function load(file) {
    const context = {exports:{}, require(name) {
        assert.match(name, /^\.\/[\w-]+\.js$/);
        return load(name.slice(2));
    }};
    vm.runInNewContext(fs.readFileSync(path.join(root, file), "utf8"), context);
    return context.exports;
}
function keyboard() {
    const tool = load("computer-keyboard.js");
    const key = (name, snapshot = {}, plain = true) => tool.rhythmKey("press", name, plain, false,
        false, true, "key-token", {}, false, {heldMidiMode:true, heldMidiPitches:[], ...snapshot});
    return {tool, key};
}

test("installed held-MIDI tool does not reinterpret three held semitones or claim alternate modifier keys", () => {
    const {key} = keyboard();
    const heldMidiPitches = [60, 61, 62].map(pitch => ({pitch, velocity:90}));
    const chord = key("5", {heldMidiPitches});
    assert.equal(chord.kind, "chord");
    assert.equal(chord.notes.length, 3);
    assert.equal(key("5").kind, "rest");
    assert.equal(key("5", {ctrl:true, shift:true, alternateModifier:true}, false), false);
    assert.equal(key("8", {ctrl:true, shift:true}, false), false);
});

test("installed fixed-duration mode waits for grouping and requires a fresh native token", () => {
    const {tool, key} = keyboard();
    assert.equal(key("4", {capsLock:true}).kind, "latch-midi-duration");
    const taps = [60, 61, 62].map((pitch, i) => ({pitch, velocity:90, tick:i+100}));
    assert.equal(tool.fixedMidiBatch(taps, 500, "first-poll"), true);
    assert.equal(tool.fixedMidiBatch([], 534, "second-poll"), true);
    const rest = tool.fixedMidiBatch([], 535, "commit-token");
    assert.equal(rest.token, "commit-token");
    assert.equal(rest.kind, "rest");
    assert.equal(rest.duration.denominator, 8);
    assert.equal(tool.fixedMidiBatch([], 536, ""), false);
});
