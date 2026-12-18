// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const sandbox = { exports: {} };
vm.runInNewContext(fs.readFileSync(path.join(__dirname, "../runtime/modules/speed-entry/alphakey-policy.js"), "utf8"), sandbox);
const make = sandbox.exports.createAlphabeticPitchPolicy;
const context = { active:true, windows:true, finaleProfile:true, capsLock:true, midiMode:false };
const key = (policy, k, overrides = {}, ctx = {}) => policy.onKey(
    { key:k, plain:true, keypad:false, phase:"press", repeat:false, ...overrides }, { ...context, ...ctx });

test("all historical rows map to contiguous displayed diatonic steps, not semitones", () => {
    const p = make();
    for (const [index, letter] of Array.from("ZXCVBNMASDFGHJQWERTYU").entries()) {
        const op = key(p, letter);
        assert.equal(op.kind, "select-displayed-diatonic-step");
        assert.equal(op.offset, index - 7);
    }
    assert.equal(key(p, "O"), false);
});

test("register keys choose absolute octave, do not write or accumulate, and reset per session", () => {
    const p = make();
    assert.equal(key(p, "I"), true);
    assert.equal(key(p, "I"), true);
    assert.equal(key(p, "A").offset, -7);
    assert.equal(key(p, ",", {phase:"override"}), true);
    assert.equal(key(p, ",", {repeat:true}), true);
    assert.equal(key(p, "A").offset, -7);
    assert.equal(key(p, ","), true);
    assert.equal(key(p, "A").offset, 7);
    assert.equal(key(p, "K"), true);
    assert.equal(key(p, "A").offset, 0);
    key(p, ",");
    p.reset();
    assert.equal(key(p, "A").offset, 0);
});

test("gates on active Windows Finale Caps Lock and computer input; no text or repeat side effects", () => {
    const p = make();
    for (const ctx of [{active:false}, {windows:false}, {finaleProfile:false}, {capsLock:false}, {midiMode:true}, {midiMode:undefined}]) {
        assert.equal(key(p, "I", {}, ctx), false);
        assert.equal(key(p, "A", {}, ctx), false);
    }
    assert.equal(key(p, "a"), false);
    assert.equal(key(p, "AA"), false);
    assert.equal(key(p, "A", {plain:false}), false);
    assert.equal(key(p, "A", {keypad:true}), false);
    assert.equal(key(p, "A", {phase:"release"}), false);
    assert.equal(key(p, "A", {repeat:true}), true);
    assert.equal(key(p, "A").offset, 0);
});
