// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

test("Key signature action requests the existing scoped measure editor", () => {
    const manifest = JSON.parse(fs.readFileSync(path.join(__dirname, "manifest.json")));
    const action = manifest.actions.find(item => item.code === "edit-selection");
    const calls = [];
    let approved = true;
    const tools = { openSelectedWholeMeasureEditor: (file, title) => (calls.push([file, title]), approved) };
    const scope = {
        require: (name) => {
            assert.equal(name, "MuseApi.NotationGestures");
            return tools;
        },
        api: { interactive: { info: (title, text) => calls.push([title, text]) } }
    };
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, action.path), "utf8"), scope);
    scope.main();
    assert.deepEqual(calls, [["Picker.qml", "Change key signature"]]);
    approved = false;
    scope.main();
    assert.match(calls[2][1], /one or more complete measures/);
});

test("Rejected explicit key span produces an explanation, not a score edit", () => {
    const manifest = JSON.parse(fs.readFileSync(path.join(__dirname, "manifest.json")));
    const action = manifest.actions.find(item => item.code === "selection-unavailable");
    assert.equal(action.show_on_toolbar, false);
    assert.equal(action.show_on_appmenu, false);
    const calls = [];
    const scope = {api: {interactive: {info: (...args) => calls.push(args)}}};
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, action.path), "utf8"), scope);
    scope.main();
    assert.equal(calls.length, 1);
    assert.match(calls[0][1], /could not be restored safely/);
});