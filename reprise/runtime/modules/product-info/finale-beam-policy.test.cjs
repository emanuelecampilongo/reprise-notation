// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const ctx = vm.createContext({});
vm.runInContext(fs.readFileSync(require("node:path").join(__dirname, "finale-beam-policy.js"), "utf8"), ctx);
const {canApply, apply} = ctx.exports;
const toggle = (engraving, score, chord) => apply(engraving, score, "toggle", chord);
const api = {
    Element:{NOTE:1, CHORD:2, REST:3}, Segment:{ChordRest:1},
    NoteType:{NORMAL:0}, DurationType:{V_EIGHTH:5, V_1024TH:12},
    Beam:{AUTO:0, BEGIN:1, MID:2, END:3, NONE:4}
};

function fixture() {
    // Wrappers may be different JS objects for a single C++ beam.
    const wrap = id => ({ id, is(other) { return other.id === id; } });
    const chord = mode => ({ type:2, noteType:0, track:3, staffMove:0,
        durationTypeWithDots:{type:5}, actualDuration:{real:1/8}, beamMode:mode,
        beam:wrap(10) });
    const left = chord(0), right = chord(0);
    const prev = {segmentType:1, fraction:{real:0}, elementAt(track) {return track === 3 ? left : null;}};
    left.parent = prev;
    // Simultaneous events on another track do not stop the search.
    right.parent = {segmentType:1, fraction:{real:1/8}, prevInMeasure:
        {segmentType:1,fraction:{real:1/16},elementAt(){return null;},prevInMeasure:prev}};
    const history = [];
    const score = {selection:{isRange:false,elements:[{type:1,parent:right}]},
        startCmd(){history.push("begin");}, endCmd(rollback){history.push(rollback ? "cancel":"commit");}};
    return {left,right,score,history};
}

test("actual common beam splits before the selected entry, not by stored beamMode", () => {
    const {left,right,score,history} = fixture();
    assert.equal(toggle(api,score),true);
    assert.deepEqual([left.beamMode,right.beamMode],[0,1]);
    assert.deepEqual(history,["begin","commit"]);
    // Layout refreshes beam membership before the next key press.
    left.beam = right.beam = null;
    assert.equal(toggle(api,score),true);
    assert.equal(right.beamMode,2);
    assert.deepEqual(history,["begin","commit","begin","commit"]);
});

test("joins an explicitly unbeamed predecessor in the same undo command", () => {
    const {left,right,score,history} = fixture();
    left.beam = right.beam = null;
    left.beamMode = api.Beam.NONE;
    assert.equal(toggle(api,score),true);
    assert.deepEqual([left.beamMode,right.beamMode],[1,2]);
    assert.deepEqual(history,["begin","commit"]);
});

test("rejoins across an explicit prior beam ending", () => {
    const {left,right,score,history} = fixture();
    left.beamMode = api.Beam.END;
    right.beam = null;
    assert.equal(toggle(api,score),true);
    assert.deepEqual([left.beamMode,right.beamMode],[2,2]);
    assert.deepEqual(history,["begin","commit"]);
});

test("refuses other measures, voice gaps, rests, grace, long notes, moved staves, tuplets or ambiguous selection", () => {
    for (const deny of [
        ({right})=>right.parent.prevInMeasure=null,
        ({right})=>right.parent.fraction.real+=1/1920,
        ({left})=>left.type=api.Element.REST,
        ({left})=>left.noteType=1,
        ({left})=>left.track=4,
        ({right})=>right.durationTypeWithDots.type=4,
        ({right})=>right.staffMove=1,
        ({right})=>right.tuplet={},
        ({score})=>score.selection.isRange=true,
        ({score})=>score.selection.elements.push({type:1}),
    ]) {
        const f=fixture();
        deny(f);
        assert.equal(toggle(api,f.score),false);
        assert.deepEqual(f.history,[]);
    }
});

test("can use an explicit cursor entry without reading or changing the selection", () => {
    const {right,score,history} = fixture();
    score.selection = null;
    assert.equal(toggle(api,score,right),true);
    assert.equal(right.beamMode,api.Beam.BEGIN);
    assert.deepEqual(history,["begin","commit"]);
});

test("rejection of property mutation rolls back the transaction", () => {
    const {right,score,history} = fixture();
    Object.defineProperty(right,"beamMode",{get:()=>0,set:()=>{}});
    assert.equal(toggle(api,score),false);
    assert.deepEqual(history,["begin","cancel"]);
});

test("dry-run does not mutate, flatten affects the actual beam, and automatic restores the current entry", () => {
    const {right,score,history} = fixture();
    right.beam.beamNoSlope = false;
    assert.equal(canApply(api,score,"flatten"),true);
    assert.deepEqual(history,[]);
    assert.equal(right.beam.beamNoSlope,false);
    assert.equal(apply(api,score,"flatten"),true);
    assert.equal(right.beam.beamNoSlope,true);
    right.beam.isCrossStaff = true;
    right.beam.beamNoSlope = false;
    assert.equal(canApply(api,score,"flatten"),false);
    right.beamMode = api.Beam.BEGIN;
    assert.equal(apply(api,score,"automatic"),true);
    assert.equal(right.beamMode,api.Beam.AUTO);
    assert.equal(apply(api,score,"automatic"),false);
    assert.deepEqual(history,["begin","commit","begin","commit"]);
});

test("Speedy toggles forced flattening back to the score style without resetting other beam edits", () => {
    for (const styleDefault of [false, true]) {
        const {right,score,history} = fixture();
        let value = false;
        const writes = [];
        Object.defineProperty(right.beam, "beamNoSlope", {
            get:() => value,
            set:next => { writes.push(next); value = next === undefined ? styleDefault : next; }
        });
        right.beam.userModified = true;
        assert.equal(apply(api,score,"toggle-flatten",right),true);
        assert.equal(right.beam.beamNoSlope,true);
        assert.equal(canApply(api,score,"toggle-flatten",right),true);
        assert.equal(apply(api,score,"flatten",right),false);
        assert.deepEqual(writes,[true]);
        right.beam.isFullCrossStaff = true;
        assert.equal(canApply(api,score,"toggle-flatten",right),false);
        right.beam.isFullCrossStaff = false;
        assert.equal(apply(api,score,"toggle-flatten",right),true);
        assert.deepEqual(writes,[true,undefined]);
        assert.equal(right.beam.beamNoSlope,styleDefault);
        assert.equal(right.beam.userModified,true);
        assert.deepEqual(history,["begin","commit","begin","commit"]);
    }
});

test("irregular tuplets are allowed only within the same tuplet, without MIDI tick rounding", () => {
    const {left,right,score} = fixture();
    left.actualDuration.real = 1/28;
    left.parent.fraction.real = 1/28;
    right.parent.fraction.real = 1/14;
    left.tuplet = {is(other) {return other.id === 8;}};
    right.tuplet = {id:8};
    assert.equal(toggle(api,score),true);
    right.tuplet.id = 7;
    assert.equal(toggle(api,score),false);
});
