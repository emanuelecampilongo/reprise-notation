// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

function load(name) {
    const dir = path.join(__dirname, "modules", name);
    const script = {exports:{}, require(module) {
        assert.equal(module, "./catalog.js");
        const catalog = {exports:{}};
        vm.runInNewContext(fs.readFileSync(path.join(dir, "catalog.js"), "utf8"), catalog);
        return catalog.exports;
    }};
    vm.runInNewContext(fs.readFileSync(path.join(dir, "gesture.js"), "utf8"), script);
    return script.exports;
}

function shapeHost({target = {sameStaff:true, later:true}} = {}) {
    const calls = [];
    const host = {
        storedSettings: () => ({smartShapeChoice:"crescendo"}),
        captureStart: (x, y, radius, includeRests) => (calls.push(["capture", x, y, radius, includeRests]), true),
        platformDragDistance: () => 4,
        sampleTarget: () => target,
        showSpanPreview: kind => calls.push(["preview", kind]),
        clearPreview() {},
        commitSpan: kind => calls.push(["commit", kind])
    };
    return {host, calls};
}
function repeatHost({availability = "available"} = {}) {
    const calls = [];
    const host = {
        rememberSelectedMeasureInterval: () => (calls.push(["remember-range"]), false),
        selectCapturedRhythm: () => (calls.push(["select"]), true),
        captureStaffMeasureRhythm: (x,y) => (calls.push(["capture", x, y]), true),
        platformDragDistance: () => 4,
        capturedMeasureEdits: range => {
            calls.push(["scope", range]);
            return {
                navigationMarkAvailability: (kind, id) => (calls.push(["validate", kind, id]), availability),
                insertSelectedNavigationMark: (kind, id) => calls.push(["insert", kind, id])
            };
        }
    };
    return {host, calls};
}

test("Smart Shape snapshots the held notation only on the ordinary second-click drag", () => {
    const gesture = load("smart-slur");
    const {host, calls} = shapeHost();
    assert.equal(gesture.key("override", "1", true, false, false), true);
    assert.deepEqual(calls, []);
    assert.equal(gesture.key("press", "1", true, false, false), true);
    assert.equal(gesture.begin(host, 10, 10, false, "catalog"), false);
    assert.deepEqual(calls, []); // no mutation from key or the first native click
    assert.equal(gesture.begin(host, 10, 10, true, "catalog"), true);
    assert.equal(gesture.key("release", "1", true, false, false), true);
    gesture.move(host, 22, 10);
    gesture.finish(host, 22, 10);
    assert.deepEqual(calls, [["capture", 10, 10, 9, true], ["preview","fifteenth-above"], ["commit","fifteenth-above"]]);
    gesture.begin(host, 10, 10, true, "catalog");
    gesture.finish(host, 22, 10);
    assert.deepEqual(calls.at(-1), ["commit","crescendo"]); // no settings write
});

test("Smart Shape does not claim unsupported letters, modified presses or keypad keys", () => {
    const gesture = load("smart-slur");
    for (const [k,p,keypad] of [["K",true,false], ["P",false,false], ["1",true,true], [",",true,false]]) {
        assert.equal(gesture.key("press", k, p, keypad, false), false);
    }
    const {host, calls} = shapeHost();
    gesture.key("press", "S", true, false, false);
    gesture.begin(host, 10, 10, true, "catalog");
    gesture.inputReset(); // focus or tool change
    gesture.finish(host, 22, 10);
    assert.deepEqual(calls, [["capture", 10, 10, 9, true]]);
    gesture.begin(host, 10, 10, true, "catalog");
    gesture.finish(host, 11, 10);
    assert.equal(calls.some(([type]) => type === "commit"), false);
});

test("Repeats only commits an exact validated mark in the clicked measure on mouse release", () => {
    const gesture = load("volta-picker");
    const {host, calls} = repeatHost();
    assert.equal(gesture.key("press", "C", true, false, false), true);
    assert.deepEqual(calls, []);
    assert.equal(gesture.begin(host, 4, 6, false), true);
    assert.deepEqual(calls, [["capture",4,6]]);
    assert.equal(gesture.finish(host, 4, 6), undefined);
    assert.deepEqual(calls.slice(1), [["scope",false], ["validate","marker","codab"], ["insert","marker","codab"]]);
});

test("Repeats rejects a jump with missing markers and no unassigned shortcut reaches the score", () => {
    const gesture = load("volta-picker");
    const {host, calls} = repeatHost({availability:"invalid-references"});
    assert.equal(gesture.key("press", "G", true, false, false), false); // no substitute jump target
    assert.equal(gesture.key("press", "5", true, false, false), false); // numbered To Coda not a normal Coda
    assert.equal(gesture.begin(host, 4, 6, false), false);
    assert.deepEqual(calls, [["remember-range"]]);
    assert.equal(gesture.key("press", "4", true, false, false), true);
    gesture.begin(host, 4, 6, false);
    gesture.finish(host, 4, 6);
    assert.deepEqual(calls.slice(1), [["capture",4,6],["scope",false],["validate","jump","ds-coda"]]);
});

test("Repeats cancels stale held inputs and preserves unmodified native/picker double clicks", () => {
    const gesture = load("volta-picker");
    const {host, calls} = repeatHost();
    gesture.key("press", "S", true, false, false);
    gesture.begin(host, 4, 6, false);
    gesture.inputReset();
    gesture.finish(host, 4, 6);
    assert.deepEqual(calls, [["capture",4,6]]);
    assert.equal(gesture.begin(host, 4, 6, false), false);
    assert.equal(gesture.begin(host, 4, 6, true), true);
    assert.equal(gesture.finish(host, 4, 6), "edit-selection");
    assert.deepEqual(calls.slice(1), [["remember-range"], ["capture",4,6], ["select"]]);
});

test("the same held key never supplies a choice in a different tool session", () => {
    const smart = load("smart-slur"), repeats = load("volta-picker");
    const repeat = repeatHost();
    const shape = shapeHost();
    smart.key("press", "S", true, false, false);
    assert.equal(repeats.begin(repeat.host, 10, 10, false), false);
    assert.deepEqual(repeat.calls, [["remember-range"]]);
    smart.inputReset();
    repeats.key("press", "S", true, false, false);
    smart.begin(shape.host, 10, 10, true, "catalog");
    smart.finish(shape.host, 20, 10);
    assert.deepEqual(shape.calls.at(-1), ["commit","crescendo"]);
});