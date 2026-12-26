// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const modules = path.join(__dirname, "modules");

function fixture(context, preferences = {}, range = false, meterCount = 1) {
    const policy = {exports: {}};
    vm.runInNewContext(fs.readFileSync(path.join(modules, "shared-ui/MeasureMetaPolicy.js"), "utf8"), policy);
    const script = {require: name => {
        assert.equal(name, "../shared-ui/MeasureMetaPolicy.js");
        return policy.exports;
    }};
    vm.runInNewContext(fs.readFileSync(path.join(modules, context + "-picker/measure-gesture.js"), "utf8"), script);
    const calls = [];
    const record = (operation, result) => (...args) => { calls.push([operation, ...args]); return result; };
    const host = {
        storedSettings: () => preferences,
        rememberSelectedMeasureIntervalAt: record("remember", range),
        rememberCompleteMeasureSpanAt: record("remember", range),
        captureStaffMeasureRhythm: record("capture", true),
        selectCapturedRhythm: record("select", true),
        selectRememberedMeasureInterval: record("select-range", true),
        platformDragDistance: () => 10,
        capturedMeasureEdits: record("open-port", {
            changeSelectedClef: record("clef", "applied"),
            changeSelectedConcertKey: record("key", "applied"),
            meterMeasureCount: () => meterCount,
            changeMeterFromSelection: record("meter-score", "applied"),
            changeSelectedMeterWithAppearance: record("meter-bounded", "applied")
        })
    };
    return { policy: policy.exports, gesture: script.exports, host, calls };
}

test("moving clefs preserves unrelated settings and refuses to replace assigned keys", () => {
    const {policy} = fixture("clef");
    const start = {useSelectedMeasures: false, measureMetatoolsEnabled: false};
    assert.equal(policy.moveAssignment("clef", "1", "2", "G", start), null);
    const updated = policy.moveAssignment("clef", "1", "Z", "G", start);
    assert.equal(updated.measureMetatools["1"], "");
    assert.equal(updated.measureMetatools.Z, "G");
    assert.equal(updated.useSelectedMeasures, false);
    assert.equal(updated.measureMetatoolsEnabled, false);
    assert.equal(start.measureMetatools, undefined);
});
test("clef is applied once on held+click and unmodified double click still opens picker", () => {
    const {gesture, host, calls} = fixture("clef");
    assert.equal(gesture.key("override", "1", true, false, false, host), true);
    assert.equal(gesture.begin(host, 10, 10, false), false); // override event is not a press
    assert.equal(gesture.key("press", "1", true, false, false, host), true);
    assert.equal(gesture.begin(host, 10, 10, false), true);
    assert.equal(gesture.finish(host, 11, 10), undefined);
    assert.equal(gesture.begin(host, 11, 10, true), true);
    assert.equal(gesture.finish(host, 11, 10), undefined);
    assert.deepEqual(calls, [["remember", 10, 10], ["remember", 10, 10], ["capture", 10, 10], ["open-port", false], ["clef", "G"]]);
    assert.equal(gesture.key("release", "1", true, false, false, host), true);
    assert.equal(gesture.begin(host, 10, 10, true), true);
    assert.equal(gesture.finish(host, 11, 10), "edit-selection");
});

test("meter has distinct common-time appearance and bounded changes preserve the remembered range", () => {
    const {gesture, host, calls} = fixture("meter", {}, true, 3);
    assert.equal(gesture.key("press", "C", true, false, false, host), true);
    assert.equal(gesture.begin(host, 10, 10, false), false);
    assert.equal(gesture.begin(host, 10, 10, true), true);
    assert.equal(gesture.finish(host, 10, 10), undefined);
    assert.deepEqual(calls, [["remember", 10, 10], ["capture", 10, 10], ["open-port", true], ["meter-bounded", 4, 4, "common"]]);
});

test("key uses the configured untransposed signature; native key input outside a valid assignment passes", () => {
    const {gesture, host, calls} = fixture("key", {measureMetatools: {Z:"-2"}});
    assert.equal(gesture.key("press", "!", true, false, false, host), false);
    assert.equal(gesture.key("press", "Z", false, false, false, host), false);
    assert.equal(gesture.key("press", "Z", true, true, false, host), false);
    assert.equal(gesture.key("press", "Z", true, false, false, host), true);
    assert.equal(gesture.begin(host, 10, 10, true), true);
    assert.equal(gesture.finish(host, 10, 10), undefined);
    assert.deepEqual(calls, [["capture", 10, 10], ["open-port", false], ["key", -2, false]]);
});

test("reset, drag cancellation, and changed settings do not edit the score", () => {
    const prefs = {measureMetatools: {C:"cut"}};
    const {gesture, host, calls} = fixture("meter", prefs);
    gesture.key("press", "C", true, false, false, host);
    gesture.begin(host, 10, 10, true);
    assert.equal(gesture.finish(host, 30, 30), undefined);
    gesture.begin(host, 10, 10, true);
    gesture.inputReset();
    assert.equal(gesture.finish(host, 10, 10), undefined);
    prefs.measureMetatoolsEnabled = false;
    assert.equal(gesture.key("press", "C", true, false, false, host), false);
    assert.equal(calls.some(([operation]) => operation === "open-port"), false);
});

test("configuration accepts only valid item IDs and leaves other picker settings untouched", () => {
    const {policy} = fixture("clef");
    const start = {pinnedClefs:["F"], measureMetatools:{Q:"F", "!":"G"}};
    const result = policy.assignment("clef", "1", "", start);
    assert.equal(policy.boundId("clef", "1", result), "");
    assert.equal(policy.boundId("clef", "Q", result), "F");
    assert.equal(result.measureMetatools["!"], undefined);
    assert.equal(result.pinnedClefs, start.pinnedClefs);
    assert.equal(policy.assignment("meter", "1", "C3", start), null);
    assert.equal(policy.boundId("clef", "1", policy.assignment("clef", "1", "G", result)), "G");
    assert.equal(policy.boundId("meter", "T", {}), ""); // no fallback that misrepresents documented 5/8 beaming
});