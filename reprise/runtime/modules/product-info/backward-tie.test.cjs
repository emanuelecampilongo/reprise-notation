// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const source = fs.readFileSync(path.join(__dirname, "backward-tie.js"), "utf8");

function fixture() {
    const Element = { NOTE: 1, CHORD: 2, REST: 3 };
    const calls = [];
    const a = { type: Element.CHORD, track: 0, notes: [], is(other) { return this === other; } };
    const b = { type: Element.CHORD, track: 0, notes: [] };
    const n0 = { type: Element.NOTE, parent: a, pitch: 60, tpc1: 14, tpc2: 14 };
    const n1 = { ...n0, parent: b };
    a.notes = [n0];
    b.notes = [n1];
    let last = { elementAt: track => track === 0 ? a : null, prev: null };
    // Empty in this track, e.g. an onset in another voice.
    b.parent = { prev: { elementAt: () => null, prev: last } };
    const score = {
        selection: { isRange:false, elements:[n1] },
        startCmd: label => calls.push(["start", label]),
        endCmd: rollback => calls.push(["end", rollback]),
        setNoteTie(from, to, tied, dryRun = false) {
            assert.equal(from, n0);
            assert.equal(to, n1);
            calls.push([dryRun ? "probe" : "edit", tied]);
            return true;
        }
    };
    const engraving = { Element, curScore:score };
    const scope = vm.createContext({ api:{engraving}, exports:{} });
    vm.runInContext(source, scope);
    return { Element, calls, a, b, n0, n1, last, score, engraving, scope };
}

test("macro ties only an explicit preceding compatible note, with one Undo", () => {
    const f = fixture();
    assert.equal(f.scope.main(), true);
    assert.deepEqual(f.calls, [["probe", true], ["start", "Add tie"], ["edit", true], ["end", false]]);
});

test("dry run probes the existing connection and never mutates", () => {
    const f = fixture();
    f.n1.tieBack = {startNote:f.n0, endNote:f.n1};
    assert.equal(f.scope.exports.toggleBackwardTie(f.engraving, f.n1, true), true);
    assert.deepEqual(f.calls, [["probe", false]]);
    assert.equal(f.scope.main(), true);
    assert.deepEqual(f.calls.slice(1), [["probe", false], ["start", "Remove tie"], ["edit", false], ["end", false]]);
});

test("rest, different spelling, unison ambiguity and range do not start commands", () => {
    for (const change of [
        f => f.last.elementAt = () => ({type:f.Element.REST}),
        f => f.n0.tpc1 = 2,
        f => f.a.notes.push({...f.n0}),
        f => f.score.selection.isRange = true,
        f => f.n0.tieForward = {startNote:f.n0},
        f => f.n1.tieBack = {startNote:{...f.n0,parent:{is:() => false}}},
    ]) {
        const f = fixture();
        change(f);
        assert.equal(f.scope.main(), false);
        assert.deepEqual(f.calls, []);
    }
});

test("native refusal leaves fallback available; press failure rolls back", () => {
    const f = fixture();
    f.score.setNoteTie = () => false;
    assert.equal(f.scope.main(), false);
    assert.deepEqual(f.calls, []);
    f.score.setNoteTie = (_a, _b, _tied, dryRun) => dryRun === true;
    assert.equal(f.scope.main(), false);
    assert.deepEqual(f.calls, [["start","Add tie"], ["end",true]]);
});
