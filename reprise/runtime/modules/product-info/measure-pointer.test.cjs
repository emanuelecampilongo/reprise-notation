// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

function loadMeasurePolicy(owner, value) {
    assert.equal(value, "../shared-ui/MeasureMetaPolicy.js");
    const scope = {exports: {}};
    vm.runInNewContext(fs.readFileSync(path.resolve(owner, value), "utf8"), scope);
    return scope.exports;
}

function setup(module, options = {}) {
    const script = path.join(__dirname, "..", module, "measure-gesture.js");
    const context = {require: value => loadMeasurePolicy(path.dirname(script), value)};
    vm.runInNewContext(fs.readFileSync(script, "utf8"), context);
    const calls = [];
    const host = {
        storedSettings: () => options.enabled === false ? {useSelectedMeasures: false} : {},
        rememberSelectedMeasureIntervalAt: (x, y) => (calls.push("remember"), options.hasRange !== false && (!options.isInside || options.isInside(x, y))),
        rememberCompleteMeasureSpanAt: (x, y) => (calls.push("remember"), options.hasRange !== false && (!options.isInside || options.isInside(x, y))),
        captureStaffMeasureRhythm: () => (calls.push("capture"), true),
        selectRememberedMeasureInterval: () => (calls.push("range"), !options.stale),
        selectRememberedMeasureIntervalWithStaffExtent: () => (calls.push("range-staves"), !options.stale),
        selectCapturedRhythm: () => (calls.push("note"), true),
        platformDragDistance: () => 6
    };
    return { callbacks: context.exports, host, calls };
}

for (const module of ["clef-picker", "meter-picker", "key-picker"]) {
    test(module + " first press stays native; double click uses remembered range", () => {
        const { callbacks, host, calls } = setup(module);
        assert.equal(callbacks.begin(host, 10, 10, false), false);
        assert.equal(callbacks.begin(host, 11, 10, true), true);
        assert.equal(callbacks.finish(host, 11, 10), "edit-selection");
        assert.deepEqual(calls, ["remember", "capture", module === "key-picker" ? "range-staves" : "range"]);
    });
    test(module + " uses the clicked rhythm when the option is off or no supported range exists", () => {
        for (const options of [{enabled:false}, {hasRange:false}]) {
            const { callbacks, host, calls } = setup(module, options);
            assert.equal(callbacks.begin(host, 10, 10, false), false);
            assert.equal(callbacks.begin(host, 10, 10, true), true);
            assert.equal(callbacks.finish(host, 10, 10), "edit-selection");
            assert.deepEqual(calls, options.hasRange === false ? ["remember", "capture", "note"] : ["capture", "note"]);
        }
    });
    test(module + " never directs an outside click to the old range", () => {
        const { callbacks, host, calls } = setup(module, {isInside: (x, y) => x < 30 && y < 20});
        assert.equal(callbacks.begin(host, 50, 10, false), false);
        assert.equal(callbacks.begin(host, 50, 10, true), true);
        assert.equal(callbacks.finish(host, 50, 10), "edit-selection");
        assert.deepEqual(calls, ["remember", "capture", "note"]);
    });
    test(module + " never opens on stale range or a moved second press", () => {
        const stale = setup(module, {stale:true});
        stale.callbacks.begin(stale.host, 10, 10, false);
        stale.callbacks.begin(stale.host, 10, 10, true);
        assert.equal(stale.callbacks.finish(stale.host, 10, 10), module === "key-picker" ? "selection-unavailable" : undefined);
        assert.deepEqual(stale.calls, ["remember", "capture", module === "key-picker" ? "range-staves" : "range"]);
        const moved = setup(module);
        moved.callbacks.begin(moved.host, 10, 10, false);
        moved.callbacks.begin(moved.host, 10, 10, true);
        assert.equal(moved.callbacks.finish(moved.host, 16, 10), undefined);
        assert.deepEqual(moved.calls, ["remember", "capture"]);
    });
}

