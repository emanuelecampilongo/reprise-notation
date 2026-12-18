// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const scope = vm.createContext({exports:{}});
vm.runInContext(fs.readFileSync(path.join(__dirname, "tie-direction.js"), "utf8"), scope);
const {editTieDirection} = scope.exports;

function fixture(up = true) {
    const Direction = { AUTO:0, UP:1, DOWN:2 };
    const Element = { NOTE:5, TIE:6, TIE_SEGMENT:7, SLUR:8, REST:9, PARTIAL_TIE:10 };
    const calls = [];
    const first = {type:Element.NOTE, is(other) { return this === other; }};
    const last = {type:Element.NOTE, is(other) { return this === other; }};
    const tie = {type:Element.TIE, startElement:first, endElement:last, up, slurDirection:Direction.AUTO};
    first.tieForward = last.tieBack = tie;
    const score = {
        selection:{isRange:false, elements:[first]},
        startCmd: label => calls.push(["start",label]),
        endCmd: rollback => calls.push(["end",rollback])
    };
    return {engraving:{curScore:score, Element, Direction}, Element, Direction, first, last, tie, score, calls};
}

test("flip reads the native lay-out of an automatic tie, not the stem", () => {
    for (const up of [true,false]) {
        const f = fixture(up);
        assert.equal(editTieDirection(f.engraving, f.first, "flip", true), true);
        assert.equal(f.tie.slurDirection, f.Direction.AUTO);
        assert.deepEqual(f.calls, []);
        assert.equal(editTieDirection(f.engraving, null, "flip"), true);
        assert.equal(f.tie.slurDirection, up ? f.Direction.DOWN : f.Direction.UP);
        assert.deepEqual(f.calls, [["start","Flip tie"],["end",false]]);
        assert.equal(editTieDirection(f.engraving, null, "flip"), true);
        assert.equal(f.tie.slurDirection, up ? f.Direction.UP : f.Direction.DOWN);
    }
});

test("automatic restores only the direction; already automatic consumes no Undo", () => {
    const f = fixture();
    f.tie.slurDirection = f.Direction.UP;
    f.tie.manualOffset = 2.5;
    const segment = {type:f.Element.TIE_SEGMENT, spanner:f.tie};
    assert.equal(editTieDirection(f.engraving, segment, "automatic"), true);
    assert.equal(f.tie.slurDirection, f.Direction.AUTO);
    assert.equal(f.tie.manualOffset, 2.5);
    assert.equal(editTieDirection(f.engraving, f.tie, "automatic"), true);
    assert.deepEqual(f.calls, [["start","Restore automatic tie direction"],["end",false]]);
});

test("an incoming tie on the cursor note is not the documented target", () => {
    const f = fixture();
    f.score.selection.elements = [f.last];
    assert.equal(editTieDirection(f.engraving, null, "flip"), false);
    assert.equal(editTieDirection(f.engraving, f.first, "flip", true), true);
    assert.deepEqual(f.calls, []);
});

test("reject non-ties, partials, range and automatic tie without a rendered side", () => {
    const f = fixture();
    f.score.selection.isRange = true;
    assert.equal(editTieDirection(f.engraving, null, "flip"), false);
    for (const type of [f.Element.REST,f.Element.SLUR,f.Element.PARTIAL_TIE])
        assert.equal(editTieDirection(f.engraving, {...f.tie,type}, "automatic"), false);
    f.tie.up = undefined;
    assert.equal(editTieDirection(f.engraving, f.first, "flip"), false);
    assert.deepEqual(f.calls, []);
});

test("failed property assignment rolls back without committing an edit", () => {
    const f = fixture();
    Object.defineProperty(f.tie, "slurDirection", {get:() => f.Direction.AUTO, set:() => {}});
    assert.equal(editTieDirection(f.engraving, null, "flip"), false);
    assert.deepEqual(f.calls, [["start","Flip tie"],["end",true]]);
});
