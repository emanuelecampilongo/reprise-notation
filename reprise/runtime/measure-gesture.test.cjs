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

for (const name of ["clef-picker", "meter-picker", "key-picker"]) {
    const read = file => fs.readFileSync(path.join(__dirname, "modules", name, file), "utf8");
    test(name + " only opens the selection editor after an eligible second click", () => {
        const manifest = JSON.parse(read("manifest.json"));
        const toolbar = manifest.actions.find(item => item.show_on_toolbar);
        const picker = manifest.actions.find(item => item.code === "edit-selection");
        assert.ok(picker.show_on_appmenu && !picker.show_on_toolbar);
        let activated;
        const scope = {
            require: key => {
                assert.equal(key, "MuseApi.NotationGestures");
                return { toggle: script => { activated = script; } };
            }
        };
        vm.runInNewContext(read(toolbar.path), scope);
        scope.main();
        assert.equal(activated, "measure-gesture.js");
        const gesture = {require: value => loadMeasurePolicy(path.join(__dirname, "modules", name), value)};
        vm.runInNewContext(read(activated), gesture);
        const {begin, move, finish, inputReset} = gesture.exports;
        let allowed = true, live = true, picks = 0;
        const host = {
            storedSettings: () => ({}), captureStaffMeasureRhythm: () => allowed,
            platformDragDistance: () => 10,
            selectCapturedRhythm: () => (++picks, live)
        };
        assert.equal(begin(host, 40, 30, false), false);
        assert.equal(finish(host, 40, 30), undefined);
        assert.equal(picks, 0);
        allowed = false;
        assert.equal(begin(host, 40, 30, true), false);
        allowed = true;
        assert.equal(begin(host, 40, 30, true), true);
        move(host, 59, 30);
        assert.equal(finish(host, 40, 30), undefined);
        assert.equal(begin(host, 40, 30, true), true);
        inputReset();
        assert.equal(finish(host, 40, 30), undefined);
        live = false;
        assert.equal(begin(host, 40, 30, true), true);
        assert.equal(finish(host, 40, 30), undefined);
        live = true;
        assert.equal(begin(host, 40, 30, true), true);
        assert.equal(finish(host, 41, 30), "edit-selection");
        assert.equal(picks, 2);
    });
}
