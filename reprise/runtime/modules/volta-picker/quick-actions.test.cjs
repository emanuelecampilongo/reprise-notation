// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

function run(name, approved) {
    const calls = [];
    const scope = vm.createContext({ api: { interactive: { info: () => calls.push(["refused"]) } } });
    const capability = {
        setSelectedMeasureSpanRepeatBoundaries: (...arg) => (calls.push(["boundary", ...arg]), approved),
        insertSelectedPairedRepeatEndings: (...arg) => (calls.push(["pair", ...arg]), approved),
        openSelectedWholeMeasureEditor: (...arg) => (calls.push(["custom", ...arg]), approved)
    };
    scope.exports = {};
    scope.require = name => {
        if (name === "MuseApi.NotationGestures") return capability;
        assert.equal(name, "./quick-actions.js");
        return scope.exports;
    };
    for (const file of ["quick-actions.js", "quick-" + name + ".js"]) {
        vm.runInContext(fs.readFileSync(path.join(__dirname, file), "utf8"), scope);
    }
    scope.main();
    return calls;
}

test("all Repeats quick macros request exact scoped native changes or open the intended editor", () => {
    assert.deepEqual(run("simple", true), [["boundary", "gesture.js", true, true, false]]);
    assert.deepEqual(run("start", true), [["boundary", "gesture.js", true, false, false]]);
    assert.deepEqual(run("end", true), [["boundary", "gesture.js", false, true, false]]);
    assert.deepEqual(run("end-start", true), [["boundary", "gesture.js", false, true, true]]);
    assert.deepEqual(run("pair", true), [["pair", "gesture.js"]]);
    assert.deepEqual(run("custom", true), [["custom", "CustomEnding.qml", "Repeats"]]);
    assert.deepEqual(run("simple", false), [["boundary", "gesture.js", true, true, false], ["refused"]]);
});
