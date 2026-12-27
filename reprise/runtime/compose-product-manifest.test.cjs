// SPDX-License-Identifier: GPL-3.0-only
"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const os = require("node:os");
const path = require("node:path");
const test = require("node:test");
const { composePlan } = require("./compose-product-manifest.cjs");
const source = path.join(__dirname, "modules");

function fixture(t) {
    const root = fs.mkdtempSync(path.join(os.tmpdir(), "reprise-manifest-"));
    t.after(() => {
        const resolved = fs.realpathSync(root);
        assert.equal(path.dirname(resolved), fs.realpathSync(os.tmpdir()));
        assert.match(path.basename(resolved), /^reprise-manifest-[a-zA-Z0-9]+$/);
        fs.rmSync(resolved, { recursive: true, force: true });
    });
    fs.cpSync(source, root, { recursive: true });
    return root;
}

function alter(root, module, edit) {
    const filename = path.join(root, module, "manifest.json");
    const manifest = JSON.parse(fs.readFileSync(filename, "utf8"));
    edit(manifest);
    fs.writeFileSync(filename, JSON.stringify(manifest), "utf8");
}

test("one identity, distinct action codes and one included settings contribution", () => {
    const { manifest, settingsSections, preferencesUi } = composePlan(source);
    assert.equal(manifest.uri, "extension://reprise/product");
    assert.deepEqual(manifest.contributes.initialActivation, [{enabled: true}]);
    assert.equal(manifest.category, undefined, "Do not repeat the bundle title as a menu category");
    assert.equal(new Set(manifest.actions.map(a => a.code)).size, manifest.actions.length);
    for (const name of ["clef", "meter", "key", "volta"]) {
        const action = manifest.actions.find(a => a.code === name + "-picker-choose");
        assert.ok(action);
        assert.equal(action.type, "macros");
    }
    for (const filter of ["articulations", "dynamics", "both"]) {
        const action = manifest.actions.find(a => a.code === "mark-copy-" + filter);
        assert.equal(action?.path, "mark-copy/" + filter + ".js");
        assert.equal(action?.show_on_toolbar, undefined);
    }
    const reflow = manifest.actions.find(a => a.code === "speed-entry-duration-reflow");
    assert.equal(reflow?.path, "speed-entry/duration-reflow.js");
    assert.equal(reflow?.show_on_toolbar, false);
    assert.equal(manifest.actions[0].code, "normal-mode");
    assert.equal(manifest.actions[0].type, "macros");
    assert.equal(manifest.actions[0].show_on_toolbar, true);
    assert.equal(manifest.actions[1].code, "about");
    assert.deepEqual(manifest.actions.filter(action => action.show_on_appmenu).map(action => action.code), ["about"]);
    assert.equal(manifest.actions[1].title, "Reprise Notation Plugin: Info");
    assert.ok(manifest.contributes.pointerDispatch.some(offer =>
        offer.code === "clef-picker-edit-selection" && offer.source === "clef-picker/measure-gesture.js"));
    assert.deepEqual(manifest.contributes.pointerDispatch.filter(offer => offer.source === "product-info/finale-pointer.js").map(row => row.code), [
        "clef-picker-edit-selection", "key-picker-edit-selection", "meter-picker-edit-selection",
        "metatools-articulation-picker", "metatools-expression-picker",
        "metatools-select-articulation-tool", "metatools-select-expression-tool", "smart-slur-select-tool"
    ]);
    assert.equal(manifest.actions[1].type, "form");
    assert.equal(manifest.actions[1].modal, true);
    assert.equal(manifest.actions[1].ui_context, "Any");
    assert.equal(settingsSections[0].component, "metatools/PreferencesSection.qml");
    assert.equal(preferencesUi.component, "product-info/ProductPreferences.qml");
    assert.deepEqual(preferencesUi.storageBindings, {
        metatoolsStorage: "extension://reprise/metatools",
        speedEntryStorage: "extension://reprise/speed-entry",
        productStorage: "extension://reprise/product"
    });
    assert.equal(manifest.preferences, undefined, "Unbound shared preferences must not be installed");
    assert.ok(!manifest.actions.some(a => a.path.includes("finale-reader")));
    const buttons = manifest.actions.filter(action => action.show_on_toolbar);
    assert.deepEqual(buttons.map(action => action.title), [
        "Selection", "Clef", "Meter", "Key", "Speed Entry", "Smart Shape", "Articulations", "Expressions", "Repeats"
    ]);
    assert.deepEqual(manifest.contributes.toolbarIcons.map(icon => icon.code), buttons.map(action => action.code));
    assert.deepEqual(manifest.contributes.toolbarLayout, [{style: "stacked", density: "compact"}]);
    for (const button of ["left", "right"]) {
        const field = button + "RectangleSelection";
        assert.deepEqual(manifest.contributes[field], [{behavior: "rectangle", setting: "finaleBehaviors." + field}]);
    }
    assert.deepEqual(manifest.contributes.toolEscape, [{behavior: "release-and-clear", setting: "finaleBehaviors.escapeToSelection"}]);
    assert.deepEqual(manifest.contributes.pointerOnNoteInput, [{behavior: "exclusive", setting: "finaleBehaviors.exclusiveNoteInput"}]);
    assert.deepEqual(manifest.contributes.noteInputMarkTarget, [{behavior: "previous", setting: "finaleBehaviors.noteMarksOnPrevious"}]);
    assert.deepEqual(manifest.contributes.toolbarVisibility, [{
        hideAllKey: "hideRepriseToolbar", actionOverridesKey: "toolbarButtonOverrides", moduleHiddenActionsKey: "hiddenToolbarActions"
    }]);
    assert.deepEqual(manifest.contributes.toolbarDividers.map(item => item.before),
        ["speed-entry-computer-keyboard-toolbar", "smart-slur-toggle"]);
    assert.deepEqual(manifest.contributes.toolbarLabels.map(({code, locale, text}) => [code, locale, text]),
        buttons.map((button, index) => [button.code, "it", [
            "Seleziona", "Chiave", "Metro", "Tonalità", "Speed Entry", "Smart Shape", "Articolazioni", "Espressioni", "Ripetizioni"
        ][index]]));
    assert.deepEqual(manifest.contributes.measureContextMenu.map(item => item.code),
        ["quick-simple", "quick-pair", "quick-start", "quick-end", "quick-end-start", "quick-custom", "edit-selection"]
            .map(code => "volta-picker-" + code));
    const [contextPolicy] = manifest.contributes.measureContextPolicy;
    assert.equal(contextPolicy.whenTool, "volta-picker/gesture.js");
    assert.equal(contextPolicy.setting, "volta-picker-edit-selection");
    assert.equal(contextPolicy.replaceDefault, true);
    assert.equal(contextPolicy["span:it"], "Battute {first}–{last}");
    assert.equal(contextPolicy["single:default"], "Measure {first}");
    const pair = manifest.contributes.measureContextMenu.find(item => item.code === "volta-picker-quick-pair");
    assert.equal(pair["title:default"], "Create first and second endings");
    assert.equal(pair["with-next:it"], "Crea prima e seconda volta (Battuta {next})");
    assert.deepEqual(manifest.contributes.measureContextMenu.filter(item => item.requiresNext).map(item => item.code),
        ["volta-picker-quick-pair", "volta-picker-quick-end-start"]);
    assert.equal(manifest.contributes.measureContextMenu.at(-1).separatorBefore, true);
    assert.deepEqual(manifest.contributes.toolbarState[0], {code: "normal-mode", when: "selection-mode"});
    assert.equal(manifest.contributes.toolbarState.filter(state => state.when === "tool-active").length, 8);
    assert.ok(manifest.contributes.toolbarState.some(state =>
        state.code === "smart-slur-toggle" && state.script === "smart-slur/gesture.js"));
    assert.ok(manifest.contributes.toolbarState.some(state => state.code === "volta-picker-choose" && state.script === "volta-picker/gesture.js"));
});

test("rejects invalid toolbar density, unsafe localization or localization of hidden actions", t => {
    const root = fixture(t);
    const original = JSON.parse(fs.readFileSync(path.join(root, "product-info", "manifest.json"), "utf8")).contributes;
    function fails(change, error) {
        alter(root, "product-info", manifest => {
            manifest.contributes = JSON.parse(JSON.stringify(original));
            change(manifest.contributes);
        });
        assert.throws(() => composePlan(root), error);
    }
    fails(contributes => { contributes.toolbarVisibility[0].hideAllKey = "../foreign"; }, /Invalid toolbar visibility key/);
    fails(contributes => { contributes.toolbarVisibility[0].hideAllKey = "hideAll\n"; }, /Invalid toolbar visibility key/);
    fails(contributes => { contributes.toolbarVisibility[0].hideAllKey = true; }, /Invalid toolbar visibility key/);
    fails(contributes => { contributes.toolbarVisibility[0].moduleHiddenActionsKey = "hideRepriseToolbar"; }, /Invalid toolbar visibility key/);
    fails(contributes => { contributes.toolbarVisibility[0].storageId = "foreign"; }, /Invalid toolbar visibility fields/);
    fails(contributes => { contributes.pointerOnNoteInput = [{behavior: "take-input"}]; }, /Invalid pointer note-input transition/);
    fails(contributes => { contributes.noteInputMarkTarget = [{behavior: "invalid"}]; }, /Invalid note-input mark target declaration/);
    fails(contributes => { contributes.noteInputMarkTarget = [{behavior: "next", path: "other.js"}]; }, /Invalid note-input mark target declaration/);
    fails(contributes => { contributes.pointerOnNoteInput = [{behavior: "release", path: "other.js"}]; }, /Invalid pointer note-input transition/);
    fails(contributes => { contributes.measureContextMenu[0].code = "normal-mode"; }, /existing contextual macro/);
    fails(contributes => { contributes.measureContextMenu.push(contributes.measureContextMenu[0]); }, /Duplicate measure action/);
    fails(contributes => { contributes.measureContextPolicy[0].whenTool = "../other.js"; }, /Invalid active tool path/);
    fails(contributes => { contributes.measureContextPolicy[0].whenTool = "clef-picker/measure-gesture.js"; }, /same module/);
    fails(contributes => { contributes.measureContextPolicy[0]["span:it"] = "Battute {first}"; }, /Invalid measure context template/);
    fails(contributes => { contributes.measureContextMenu[1]["with-next:it"] = "{first}"; }, /Invalid measure context template/);
    fails(contributes => { contributes.measureContextMenu[1]["title:it"] = "<b>unsafe"; }, /Invalid measure menu text/);
    fails(contributes => { contributes.toolbarLayout[0].density = "tiny"; }, /compact stacked-toolbar/);
    fails(contributes => { contributes.toolbarLabels.pop(); }, /title for every/);
    fails(contributes => { contributes.toolbarLabels[0].code = "about"; }, /target a product toolbar action/);
    fails(contributes => { contributes.toolbarLabels[0].locale = "IT-it"; }, /Italian overrides/);
    fails(contributes => { contributes.toolbarLabels[0].text = "Seleziona\u202e"; }, /Invalid localized toolbar title/);
    fails(contributes => { contributes.toolbarLabels[0].script = "other.js"; }, /Unexpected toolbar title fields/);
    fails(contributes => { contributes.toolbarLabels[1] = contributes.toolbarLabels[0]; }, /Duplicate localized/);
});

test("rejects duplicate module actions", t => {
    const root = fixture(t);
    alter(root, "clef-picker", m => m.actions.push(m.actions[0]));
    assert.throws(() => composePlan(root), /Duplicate consolidated action code/);
});

test("rejects an entry point outside its module", t => {
    const root = fixture(t);
    alter(root, "clef-picker", m => { m.actions[0].path = "../product-info/About.qml"; });
    assert.throws(() => composePlan(root), /Expected a local QML or JS basename/);
});

test("fails closed when module adds undeclared contributions", t => {
    const root = fixture(t);
    alter(root, "clef-picker", m => { m.contributes = { future: [] }; });
    assert.throws(() => composePlan(root), /separate explicit review/);
});

test("plans the one plugin-owned Finale 27 profile but does not publish an unwired native preset", () => {
    const {manifest, shortcutPresets} = composePlan(source);
    assert.deepEqual(shortcutPresets, [{
        id: "finale27", title: "Finale 27", asset: "finale27-1.3.json", initialDefault: true,
        source: "finale-shortcuts/finale27-1.3.json", destination: "finale27-1.3.json"
    }]);
    assert.equal(manifest.shortcutPresets, undefined);
});

test("rejects duplicate IDs, unsafe labels and paths, and declarations from internal modules", t => {
    const root = fixture(t);
    const original = JSON.parse(fs.readFileSync(path.join(root, "product-info", "manifest.json"), "utf8"))
        .shortcutPresets[0];
    const restore = () => alter(root, "product-info", m => m.shortcutPresets = [{...original}]);
    alter(root, "product-info", m => {
        const {initialDefault, ...duplicate} = m.shortcutPresets[0];
        m.shortcutPresets.push(duplicate);
    });
    assert.throws(() => composePlan(root), /Duplicate shortcut preset/);
    restore();
    alter(root, "product-info", m => m.shortcutPresets[0].asset = "../finale-shortcuts/finale27-1.2.86.json");
    assert.throws(() => composePlan(root), /local preset JSON basename/);
    restore();
    alter(root, "product-info", m => m.shortcutPresets[0].title = "Finale\u202e27");
    assert.throws(() => composePlan(root), /Invalid shortcut preset label/);
    restore();
    alter(root, "speed-entry", m => m.shortcutPresets = [{...original}]);
    assert.throws(() => composePlan(root), /Individual pilot modules cannot supply/);
});


test("requires exactly one initial activation declaration from the consolidated product", t => {
    const root = fixture(t);
    const reject = edit => {
        alter(root, "product-info", m => edit(m.contributes));
        assert.throws(() => composePlan(root), /Invalid initial activation declaration/);
    };
    reject(c => { delete c.initialActivation; });
    reject(c => { c.initialActivation = [{enabled: false}]; });
    reject(c => { c.initialActivation = [{enabled: "true"}]; });
    reject(c => { c.initialActivation = [{enabled: true, extra: true}]; });
    reject(c => { c.initialActivation = [{enabled: true}, {enabled: true}]; });
    alter(root, "product-info", m => { m.contributes.initialActivation = [{enabled: true}]; });
    alter(root, "clef-picker", m => { m.contributes = {initialActivation: [{enabled: true}]}; });
    assert.throws(() => composePlan(root), /separate explicit review/);
});
