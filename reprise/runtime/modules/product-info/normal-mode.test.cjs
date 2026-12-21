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

test("exclusive pointer activation exits note input only after authorizing a new ordinary lease", () => {
    const root = path.resolve(__dirname, "../../../..");
    const bridge = fs.readFileSync(path.join(root, "reprise/bridge/reprisebridgemodule.cpp"), "utf8");
    const activation = bridge.match(/bool activate\(([\s\S]*?)\n\s*bool releaseOwnTool/)[1];
    assert.match(activation, /if \(!asset[\s\S]*?return false;[\s\S]*?if \(m_activeUri == uri[\s\S]*?return !toggle;/);
    assert.match(activation, /inputSource == ScriptInputSource::Pointer[\s\S]*?== PointerNoteInputPolicy::Exclusive[\s\S]*?input->isNoteInputMode\(\)[\s\S]*?input->endNoteInput\(\);[\s\S]*?m_activeUri = uri;/);
    assert.doesNotMatch(activation, /CANCEL_COMMAND|dispatch\(/);
});

test("native note-entry transition releases pointer leases without synthesizing Escape", () => {
    const root = path.resolve(__dirname, "../../../..");
    const view = fs.readFileSync(path.join(root, "src/notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.cpp"), "utf8");
    const bridge = fs.readFileSync(path.join(root, "reprise/bridge/reprisebridgemodule.cpp"), "utf8");
    assert.match(view, /noteInput\(\)->stateChanged\(\)\.onNotify[\s\S]*?onNoteInputStateChanged\(\)/);
    assert.match(view, /void AbstractNotationPaintView::onNoteInputStateChanged\(\)[\s\S]*?m_inputHook->noteEntryModeChanged\(/);
    assert.match(bridge, /const bool entering = active && !m_nativeNoteEntry;[\s\S]*?if \(entering && m_state->ordinaryPointer\)[\s\S]*?router\.suspend\(\)[\s\S]*?if \(release\) release\(\)/);
    assert.match(bridge, /m_nativeNoteEntry && m_state->ordinaryPointer/);
    const release = bridge.match(/Only the already-authorized active lease may request release\.([\s\S]*?)\n\s*const auto offer/)[1];
    assert.match(release, /state\.ordinaryPointer/);
    assert.match(release, /pointerNoteInputPolicy\(manifest\) != PointerNoteInputPolicy::Native/);
    assert.match(release, /self->m_activeUri != owner/);
    assert.match(release, /self->m_script != script/);
    assert.match(release, /!self->m_extensions->isEnabled\(owner\)/);
    assert.match(release, /closeInlinePanel\(\)/);
    assert.match(release, /disarm\(\)/);
    assert.doesNotMatch(release, /CANCEL_COMMAND|dispatch\(/);
});
test("Finale return-to-Selection is a focused score transition, not a global override", () => {
    const manifest = JSON.parse(fs.readFileSync(path.join(__dirname, "manifest.json"), "utf8"));
    assert.equal(manifest.profilePointer.profile, "finale27");
    assert.equal(manifest.profilePointer.cancelShortcut, "Ctrl+Shift+A");
    assert.equal(manifest.actions.find(a => a.code === manifest.profilePointer.cancelAction).path, "normal-mode.js");
    const bridge = fs.readFileSync(path.resolve(__dirname, "../../../..", "reprise/bridge/reprisebridgemodule.cpp"), "utf8");
    const hook = bridge.match(/bool handleProfileCancel\([^]*?\n    \}/u)[0];
    assert.match(hook, /hasActiveFocus\(\)[^]*?modalWindow\(\)[^]*?isTextEditingStarted\(\)[^]*?isGripEditStarted\(\)[^]*?isDragStarted\(\)/u);
    const route = bridge.match(/state\.profileCancel = \[live[^]*?\n                \};/u)[0];
    assert.match(route, /!= key \|\| !live\(\)/u);
    assert.match(route, /!binding->shortcutsForSequence\(sequence\)\.empty\(\)\) return false/u);
    assert.match(route, /QKeySequence::PartialMatch[^]*?return false/u);
    assert.match(route, /KeyPress && !event\.isAutoRepeat\(\)[^]*?perform\(uri, action\)/u);
});
