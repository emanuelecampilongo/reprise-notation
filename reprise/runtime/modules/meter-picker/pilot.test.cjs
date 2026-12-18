// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

test("existing Time signature action opens only the scoped measure editor", () => {
    const manifest = JSON.parse(fs.readFileSync(path.join(__dirname, "manifest.json")));
    const action = manifest.actions.find(item => item.code === "edit-selection");
    const calls = [];
    let approved = true;
    const tools = { openSelectedMeasureEditor: (file, title) => (calls.push([file, title]), approved) };
    const scope = {
        require: (name) => {
            assert.equal(name, "MuseApi.NotationGestures");
            return tools;
        },
        api: { interactive: { info: (title, text) => calls.push([title, text]) } }
    };
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, action.path), "utf8"), scope);
    scope.main();
    assert.deepEqual(calls, [["Picker.qml", "Change time signature"]]);
    approved = false;
    scope.main();
    assert.match(calls[2][1], /two complete measures/);
});
