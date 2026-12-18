// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

function invoke(ending, staff) {
    const manifest = JSON.parse(fs.readFileSync(path.join(__dirname, "manifest.json")));
    const toolbar = manifest.actions.find(item => item.code === "choose");
    const action = manifest.actions.find(item => item.code === "edit-selection");
    const calls = [];
    assert.equal(toolbar.show_on_toolbar, true);
    assert.equal(action.show_on_appmenu, false);
    const tools = {
        openSelectedRepeatEndingEditor: (file, title) => (calls.push(["ending", file, title]), ending),
        openSelectedWholeMeasureEditor: (file, title) => (calls.push(["staff", file, title]), staff)
    };
    const scope = { require: () => tools, api: { interactive: { info: () => calls.push(["info"]) } } };
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, action.path), "utf8"), scope);
    scope.main();
    return calls;
}

test("one toolbar/menu action prefers a selected existing ending, then a measure", () => {
    assert.deepEqual(invoke(true, false), [["ending", "Picker.qml", "Repeats"]]);
    assert.deepEqual(invoke(false, true), [["ending", "Picker.qml", "Repeats"], ["staff", "Picker.qml", "Repeats"]]);
    assert.deepEqual(invoke(false, false).map(call => call[0]), ["ending", "staff", "info"]);
});
