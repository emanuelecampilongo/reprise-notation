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
        rememberSelectedMeasureIntervalAt: (x, y) => (calls.push(["remember-range", x, y]), false),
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

test("Smart Shape filters selection and consumes Delete without touching notes or ties", () => {
    const gesture = load("smart-slur");
    const {host, calls} = shapeHost();
    host.beginElementRectangle = (x, y, types) => (calls.push(["rectangle", Array.from(types)]), true);
    host.previewElementRectangle = (x, y) => calls.push(["preview-selection", x, y]);
    host.selectElementRectangle = (x, y) => calls.push(["select", x, y]);
    host.deleteFilteredSelection = types => calls.push(["delete", Array.from(types)]);
    assert.equal(gesture.begin(host, 10, 10, false, "catalog"), true);
    assert.equal(gesture.key("press", "Del", true, false, false, host), true);
    assert.equal(calls.length, 1, "an unfinished click cannot delete an older selection");
    gesture.move(host, 30, 25);
    gesture.finish(host, 30, 25);
    assert.deepEqual(calls.at(-1), ["select", 30, 25]);
    assert.equal(gesture.key("override", "Del", true, false, false, host), true);
    assert.equal(gesture.key("press", "Del", true, false, false, host), true);
    const [action, types] = calls.at(-1);
    assert.equal(action, "delete");
    assert.ok(types.includes("SlurSegment") && types.includes("HairpinSegment"));
    assert.ok(!types.includes("Note") && !types.includes("TieSegment") && !types.includes("Dynamic"));
});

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

test("Smart Shape double-click joins adjacent notes only for the slur and only when enabled", () => {
    const smart = load("smart-slur");
    const {host, calls} = shapeHost();
    host.commitSpanToNextEntry = (kind, rests) => calls.push(["adjacent", kind, rests]);
    const flags = {};
    host.bundlePreferenceEnabled = key => flags[key] !== false;
    assert.equal(smart.acceptsModifiedPointer(host, "shift"), true);
    assert.equal(smart.acceptsModifiedPointer(host, "alt"), false);
    assert.equal(smart.begin(host, 10, 10, true, "slur"), true);
    smart.finish(host, 11, 10);
    assert.deepEqual(calls.at(-1), ["adjacent", "slur", false]);
    smart.begin(host, 10, 10, true, "crescendo");
    smart.finish(host, 11, 10);
    flags["finaleBehaviors.slurDoubleClickNextEntry"] = false;
    smart.begin(host, 10, 10, true, "slur");
    smart.finish(host, 11, 10);
    assert.equal(calls.filter(([kind]) => kind === "adjacent").length, 1);
    flags["finaleBehaviors.leftRectangleSelection"] = false;
    assert.equal(smart.acceptsModifiedPointer(host, "shift"), false);
});

test("an exact Smart Shape hit defers double-click to native editing without capturing rhythm", () => {
    const smart = load("smart-slur");
    const {host, calls} = shapeHost();
    let exact = true;
    let enabled = true;
    host.bundlePreferenceEnabled = key => key !== "finaleBehaviors.filteredMarkSelection" || enabled;
    host.hitMarkExactly = (x, y, types) => {
        assert.equal(types.includes("HairpinSegment"), true);
        assert.equal(types.includes("Note"), false);
        return exact;
    };
    host.commitSpanToNextEntry = kind => calls.push(["adjacent", kind]);
    assert.equal(smart.begin(host, 10, 10, true, "slur", "plain"), false);
    smart.finish(host, 10, 10);
    assert.deepEqual(calls, []);

    exact = false;
    assert.equal(smart.begin(host, 10, 10, true, "slur", "plain"), true);
    smart.finish(host, 10, 10);
    assert.deepEqual(calls, [["capture", 10, 10, 9, true], ["adjacent", "slur"]]);

    exact = true;
    enabled = false;
    assert.equal(smart.begin(host, 10, 10, true, "slur", "plain"), true);
    smart.finish(host, 10, 10);
    assert.equal(calls.filter(([kind]) => kind === "adjacent").length, 2);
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
    assert.deepEqual(calls, [["remember-range", 4, 6]]);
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
    assert.deepEqual(calls.slice(1), [["remember-range",4,6], ["capture",4,6], ["select"]]);
});

test("the same held key never supplies a choice in a different tool session", () => {
    const smart = load("smart-slur"), repeats = load("volta-picker");
    const repeat = repeatHost();
    const shape = shapeHost();
    smart.key("press", "S", true, false, false);
    assert.equal(repeats.begin(repeat.host, 10, 10, false), false);
    assert.deepEqual(repeat.calls, [["remember-range",10,10]]);
    smart.inputReset();
    repeats.key("press", "S", true, false, false);
    smart.begin(shape.host, 10, 10, true, "catalog");
    smart.finish(shape.host, 20, 10);
    assert.deepEqual(shape.calls.at(-1), ["commit","crescendo"]);
});

test("Shift uses Smart Shape selection, not the held shape or a double-click slur", () => {
    const smart = load("smart-slur");
    const {host, calls} = shapeHost();
    host.beginMarkMarquee = (x, y, types, additive) => (calls.push(["begin-selection", additive]), true);
    host.selectMarkMarqueeClick = (x, y, additive) => (calls.push(["add-selection", additive]), true);
    host.commitSpanToNextEntry = () => assert.fail("Shift must never write the slur");
    assert.equal(smart.key("press", "S", true, false, false, host), true);
    assert.equal(smart.begin(host, 10, 10, true, "slur", "shift"), false);
    assert.equal(smart.begin(host, 10, 10, false, "slur", "shift"), true);
    assert.equal(smart.finish(host, 10, 10), true);
    assert.deepEqual(calls, [["begin-selection", true], ["add-selection", true]]);
});
