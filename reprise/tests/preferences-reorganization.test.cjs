// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const root = path.join(__dirname, "..");
const hostSource = fs.readFileSync(path.join(root, "bridge/ScopedPreferencesPage.qml"), "utf8");
const editorSource = fs.readFileSync(path.join(root, "runtime/modules/product-info/IntegratedPreferences.qml"), "utf8");
const legacyDir = process.env.REPRISE_201_MODULES;
const legacy = legacyDir ? fs.readFileSync(path.join(legacyDir, "product-info/IntegratedPreferences.qml"), "utf8") : null;

// Extract only the real top-level QML JS functions. This tests the real host
// draft/apply code and storage contract without a private Windows profile or QML engine.
function method(source, name) {
    const start = source.search(new RegExp("^    function " + name + "\\(", "m"));
    assert.notEqual(start, -1, name);
    const rest = source.slice(start);
    const end = rest.search(/^    }\s*$/m);
    assert.notEqual(end, -1, name);
    return rest.slice(0, end + 5).trim();
}

function createEditor(source, ports) {
    const context = {...ports, state:{}, meta:{}, speed:{}, measureSettings:{}, conflict:false, editable:true};
    vm.createContext(context);
    const names = ["refresh", "write", "setScoreShortcut", "setSpeedEntryOption", "setFinaleBehavior",
        "setMeasureContextAction", "setMeasurePreference", "showButton", "updateDisplayColors", "shown"];
    vm.runInContext(names.map(name => method(source, name)).join("\n"), context);
    context.refresh();
    return context;
}

function fixtures() {
    return {
        productStorage: {hideRepriseToolbar:true, toolbarButtonOverrides:{"key-picker-choose":false,"normal-mode":true},
            finaleSimpleLaptop:true, finaleTabExtendedFrets:true, finaleTabKeypad:false, finaleImportEnabled:false,
            hideNativeClefs:true, hideNativeMeters:false, hideNativeKeys:true,
            hideDuplicateDynamics:true, hideDuplicateShapes:false, hideDuplicateArticulations:true, hideDuplicateRepeats:false,
            measureContextActions:{"volta-picker-edit-selection":false},
            finaleBehaviors:{filteredMarkSelection:false,leftRectangleSelection:false,rightRectangleSelection:false,
                singleArticulationClick:true,slurDoubleClickNextEntry:false,writtenDurationDot:false,shortenExistingChord:false,
                exclusiveNoteInput:false,rangeMarkDoubleClick:false,selectionDoubleClick:false,measureCopyGestures:false,
                partialCtrlClickCopy:true,escapeToSelection:false,clickPlayback:false,cursorScrub:false},
            scoreDisplayColors:{enabled:false,colors:{expressions:"#206740"}},
            scoreShortcuts:{accidentalParentheses:"Ctrl+J",backwardTie:""}, unrelated:{versioned:true}},
        metatoolsStorage: {"A:S":"A","E:P":"","!E":false,hiddenToolbarActions:{articulations:true}, unrelated:"meta"},
        speedEntryStorage: {hiddenToolbarActions:{"computer-keyboard-toolbar":true}, useHeldMidiPitches:false,
            measureNavigation:false,cursorOnlyPointer:false,pitchCursorOverlay:false, unrelated:"speed"},
        clefStorage: {useSelectedMeasures:false,measureMetatools:{Z:"F"}, unrelated:"clef"},
        meterStorage: {useSelectedMeasures:true,measureMetatools:{Z:"3/4"}, unrelated:"meter"},
        keyStorage: {useSelectedMeasures:false,cancellationNaturals:false,doubleBarline:false,
            measureMetatools:{Z:"1"},measureMetatoolsEnabled:false,unrelated:"key"}
    };
}
const clone = value => JSON.parse(JSON.stringify(value));
function pluginPolicy(file) {
    const env = {exports:{}, require:()=>assert.fail("Unexpected policy dependency")};
    vm.runInNewContext(fs.readFileSync(path.join(root, "runtime/modules", file), "utf8"), env);
    return env.exports;
}

function scenario() {
    const stores = Object.fromEntries(Object.entries(fixtures()).map(([name, value]) => [name, {
        revision:"legacy-201", value, writes:0,
        read() { return {revision:this.revision,value:clone(this.value)}; },
        compareAndSetRevision(expected, next) {
            assert.equal(expected, this.revision);
            this.value = clone(next);
            return this.revision = "candidate-" + ++this.writes;
        }
    }]));
    const native = {preset:"reprise/product/finale27", shortcuts:{"command://notation/select/all":"F8"}};
    const snapshot = () => ({native:clone(native), bundles:Object.fromEntries(Object.entries(stores).map(
        ([name, store]) => [name, {...store.read(), writes:store.writes}]))});
    function open(source = editorSource) {
        const host = {drafts:[], problem:"", qsTr:message=>message};
        host.root = host;
        vm.createContext(host);
        vm.runInContext(["clone", "draftFor", "apply"].map(name => method(hostSource, name)).join("\n"), host);
        const ports = Object.fromEntries(Object.entries(stores).map(([name, store]) => [name, host.draftFor(store)]));
        return {host, ports, editor:createEditor(source, ports)};
    }
    return {snapshot, open};
}

test("note-mark target opt-out is a plugin-owned setting and preserves other preferences", () => {
    const {snapshot, open} = scenario();
    const before = snapshot();
    const {host, editor} = open();
    editor.setFinaleBehavior("noteMarksOnPrevious", false);
    assert.equal(host.apply(), true);
    const after = snapshot();
    assert.deepEqual(after.native, before.native);
    const expected = clone(before.bundles.productStorage.value);
    expected.finaleBehaviors.noteMarksOnPrevious = false;
    assert.deepEqual(after.bundles.productStorage.value, expected);
});

test("synthetic 1.3.201 profile survives view, Cancel and OK without edits", () => {
    const {snapshot, open} = scenario();
    const before = snapshot();
    if (legacy) {
        const previous = open(legacy);
        assert.equal(previous.editor.shown(["metatools-articulations","","","meta"]), false);
        assert.equal(previous.host.apply(), true);
        assert.deepEqual(snapshot(), before);
    }
    const viewed = open();
    for (let i = 0; i < 8; ++i) viewed.editor.refresh(); // Tab UI itself is exercised by the app smoke.
    assert.equal(viewed.editor.shown(["key-picker-choose","","",""]), false);
    assert.equal(viewed.editor.shown(["speed-entry-computer-keyboard-toolbar","","","speed"]), false);
    // Exercise the runtime aliases, not just byte-for-byte storage preservation.
    const score = pluginPolicy("product-info/score-shortcuts.js");
    assert.equal(score.assignedShortcut(viewed.editor.state.value, "accidentalParentheses"), "Ctrl+J");
    assert.equal(score.assignedShortcut(viewed.editor.state.value, "backwardTie"), "");
    const meta = pluginPolicy("metatools/policy.js");
    const assignments = meta.assignmentOverrides(viewed.editor.meta);
    assert.equal(meta.effectiveSlot("A", "S", assignments), "A");
    assert.equal(meta.usesAssignedKeys("E", assignments), false);
    const measures = pluginPolicy("shared-ui/MeasureMetaPolicy.js");
    assert.equal(measures.boundId("clef","Z",viewed.editor.measureSettings.clef.value), "F");
    assert.equal(measures.boundId("meter","Z",viewed.editor.measureSettings.meter.value), "3/4");
    assert.equal(measures.boundId("key","Z",viewed.editor.measureSettings.key.value), "");
    const colors = require("../runtime/modules/product-info/score-display-colors.js");
    assert.equal(colors.colorFor("expressions",viewed.editor.state.value.scoreDisplayColors.colors), "#206740");
    assert.deepEqual(snapshot(), before);
    assert.equal(viewed.host.apply(), true);
    assert.deepEqual(snapshot(), before);

    const cancelled = open();
    cancelled.editor.setScoreShortcut("accidentalParentheses", "Ctrl+K");
    cancelled.editor.setSpeedEntryOption("measureNavigation", true);
    cancelled.editor.setMeasurePreference("key", true, "cancellationNaturals");
    assert.equal(cancelled.host.drafts.filter(draft => draft.dirty).length, 3);
    assert.deepEqual(snapshot(), before); // Dismissing Preferences never calls apply().
    assert.deepEqual(clone(open().editor.state.value), before.bundles.productStorage.value);
});

test("one explicit edit commits one revision and preserves all unrelated personalized settings", () => {
    const {snapshot, open} = scenario();
    const before = snapshot();
    const {host, editor} = open();
    editor.setFinaleBehavior("clickPlayback", true);
    assert.deepEqual(snapshot(), before);
    assert.equal(host.apply(), true);
    const expected = clone(before);
    const store = expected.bundles.productStorage;
    store.revision = "candidate-1";
    store.writes = 1;
    delete store.value.finaleBehaviors.clickPlayback; // True is the existing absent-key default.
    assert.deepEqual(snapshot(), expected);
    assert.equal(host.apply(), true);
    assert.deepEqual(snapshot(), expected);
});
