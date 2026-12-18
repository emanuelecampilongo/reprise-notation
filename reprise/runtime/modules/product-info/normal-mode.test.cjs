// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

function load(environment) {
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "normal-mode.js"), "utf8"), environment);
    return environment.main;
}
test("clears native edit and selection states after releasing its own tool", () => {
    const calls = [];
    let state = ["note input", "direct edit", "selected"];
    const action = load({
        api: {engraving: {cmd(name) {calls.push(name); state.shift();}}},
        require(name) {
            assert.equal(name, "MuseApi.NotationGestures");
            return {releaseOwnTool() {calls.push("release-own");}};
        }
    });
    action();
    assert.deepEqual(calls, ["release-own", "escape", "escape", "escape"]);
    assert.deepEqual(state, []);
});
test("keeps stock Escape semantics when the optional scoped bridge is unavailable", () => {
    const calls = [];
    load({api: {engraving: {cmd(name) {calls.push(name);}}}, require() {return undefined;}})();
    assert.deepEqual(calls, ["escape", "escape", "escape"]);
});
test("remains inert when the engraving capability isn't available", () => {
    load({api: {}, require() {assert.fail("should not acquire bridge without engraving");}})();
});

test("native note-entry transition releases pointer leases without synthesizing Escape", () => {
    const root = path.resolve(__dirname, "../../../..");
    const view = fs.readFileSync(path.join(root, "src/notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.cpp"), "utf8");
    const bridge = fs.readFileSync(path.join(root, "reprise/bridge/reprisebridgemodule.cpp"), "utf8");
    assert.match(view, /noteInput\(\)->stateChanged\(\)\.onNotify[\s\S]*?onNoteInputStateChanged\(\)/);
    assert.match(view, /void AbstractNotationPaintView::onNoteInputStateChanged\(\)[\s\S]*?m_inputHook->noteEntryModeChanged\(/);
    assert.match(bridge, /const bool entering = active && !m_nativeNoteEntry;[\s\S]*?if \(entering && m_state->ordinaryPointer\)[\s\S]*?router\.suspend\(\)[\s\S]*?if \(release\) release\(\)/);
    assert.match(bridge, /m_nativeNoteEntry && m_state->ordinaryPointer/);
    const release = bridge.match(/manifest\.contributes\.find\("pointerOnNoteInput"\);([\s\S]*?)\n\s*const auto offer/)[1];
    assert.match(release, /state\.ordinaryPointer/);
    assert.match(release, /QStringLiteral\("release"\)/);
    assert.match(release, /self->m_activeUri != owner/);
    assert.match(release, /self->m_script != script/);
    assert.match(release, /!self->m_extensions->isEnabled\(owner\)/);
    assert.match(release, /closeInlinePanel\(\)/);
    assert.match(release, /disarm\(\)/);
    assert.doesNotMatch(release, /CANCEL_COMMAND|dispatch\(/);
});