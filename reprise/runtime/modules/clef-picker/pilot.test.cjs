// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const contents = file => fs.readFileSync(path.join(__dirname, file), "utf8");

test("notation toolbar action opens only the private picker and explains missing selection", () => {
    const manifest = JSON.parse(contents("manifest.json"));
    assert.equal(manifest.apiversion, 2);
    const action = manifest.actions.find(item => item.code === "edit-selection");
    assert.equal(action.show_on_toolbar, false);
    assert.equal(action.ui_context, "ProjectOpened");
    const calls = [];
    let available = true;
    const context = {
        require(module) {
            assert.equal(module, "MuseApi.NotationGestures");
            return {
                openSelectedMeasureEditor(file, title) {
                    calls.push([file, title]);
                    return available;
                }
            };
        },
        api: { interactive: { info: (...args) => calls.push(args) } }
    };
    vm.runInNewContext(contents(action.path), context);
    context.main();
    assert.deepEqual(calls, [["Picker.qml", "Change clef"]]);
    available = false;
    context.main();
    assert.deepEqual(calls.splice(1), [["Picker.qml", "Change clef"],
        ["Change clef", "Select one note or rest, or at least two complete measures on one staff, then reopen the clef picker."]]);
});
