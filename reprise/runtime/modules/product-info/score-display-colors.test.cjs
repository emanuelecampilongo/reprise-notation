// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");
const {categories, defaultEnabled, isEnabled, normalizedColor, colorFor, rules} = require("./score-display-colors.js");
const {composePlan} = require("../../compose-product-manifest.cjs");
const root = path.resolve(__dirname, "../../../..");

test("Finale defaults are grouped by category; ties are not Smart Shapes", () => {
    const rows = new Map(categories.map(row => [row.id, row]));
    assert.equal(rows.size, categories.length);
    assert.equal(rows.get("expressions").color, "#34705C");
    assert.equal(rows.get("shapes").color, "#AB1F37");
    assert.equal(rows.get("repeats").color, "#2E558B");
    assert.equal(rows.get("articulations").color, "#000000");
    assert.deepEqual(["voice1","voice2","voice3","voice4"].map(id => rows.get(id).color),
        ["#000000","#AB1F37","#34705C","#2E558B"]);
    assert.ok(rows.get("shapes").types.includes("SlurSegment"));
    assert.ok(!rows.get("shapes").types.includes("TieSegment"));
    assert.ok(rules().filter(row => row.voice).every(row => row.types.includes("TieSegment")));
    assert.ok(!rows.get("repeats").barlines.includes("normal"));
});

test("Finale colors are on by default and an explicit choice wins", () => {
    assert.equal(defaultEnabled, true);
    assert.equal(isEnabled({}), true);
    assert.equal(isEnabled({colors:{shapes:"#ABCDEF"}}), true);
    assert.equal(isEnabled({enabled:true}), true);
    assert.equal(isEnabled({enabled:false}), false);
    assert.equal(isEnabled({enabled:"true"}), false);
    assert.equal(isEnabled({enabled:null}), false);
});

test("valid customization is opaque and reset falls back independently", () => {
    assert.equal(normalizedColor("#80345678"), "#345678");
    assert.equal(normalizedColor("#abC123"), "#ABC123");
    for (const bad of [null, {}, "red", "#0f6", "not a color"])
        assert.equal(normalizedColor(bad), "");
    assert.equal(colorFor("shapes", {shapes:"#abcdef"}), "#ABCDEF");
    assert.equal(colorFor("shapes", {}), "#AB1F37");
    assert.equal(colorFor("shapes", {shapes:"bad"}), "#AB1F37");
    assert.equal(colorFor("expressions", {shapes:"#ABCDEF"}), "#34705C");
    assert.equal(colorFor("missing", {missing:"#ABCDEF"}), "");
});

test("module manifest uses only valid, supported selectors from the plugin catalog", () => {
    const compiled = composePlan(path.join(root, "reprise/runtime/modules")).manifest;
    assert.deepEqual(compiled.contributes.scoreDisplayColors, rules());
    assert.deepEqual(compiled.contributes.scoreDisplayColorsDefault, [{enabled:true}]);
    const types = fs.readFileSync(path.join(root, "src/engraving/types/typesconv.cpp"), "utf8");
    const colorSelectors = new Set();
    for (const row of rules()) {
        for (const type of row.types) {
            assert.match(types, new RegExp('ElementType::[A-Z_]+, "' + type + '"'));
            const selector = (row.voice || 0) + ":" + type;
            assert.ok(!colorSelectors.has(selector), "duplicate selector " + selector);
            colorSelectors.add(selector);
        }
        for (const child of row.children || [])
            assert.match(types, new RegExp('ElementType::[A-Z_]+, "' + child + '"'));
    }
});

test("editing-only paint contract never replaces selection, literal colors or export ink", () => {
    const item = fs.readFileSync(path.join(root, "src/engraving/dom/engravingitem.cpp"), "utf8");
    const view = fs.readFileSync(path.join(root, "src/notationscene/qml/MuseScore/NotationScene/abstractnotationpaintview.cpp"), "utf8");
    const painting = fs.readFileSync(path.join(root, "src/notation/internal/notationpainting.cpp"), "utf8");
    const prefs = fs.readFileSync(path.join(__dirname, "IntegratedPreferences.qml"), "utf8");
    assert.match(item, /if \(opt\.isPrinting\) \{[\s\S]*?return normalColor;[\s\S]*?if \(selected\(\) \|\| marked\)[\s\S]*?if \(!isVisible\)[\s\S]*?normalColor == configuration\(\)->defaultColor\(\)[\s\S]*?opt\.overrideDefaultItemColor\(/);
    const polish = view.slice(view.indexOf("void AbstractNotationPaintView::updatePolish()"), view.indexOf("void AbstractNotationPaintView::paint("));
    assert.match(polish, /!isMainView.*readonly.*publishMode[\s\S]*automationMode[\s\S]*m_inputHook->scoreDisplayColors/);
    assert.match(view, /editDecorations = isMainView\(\) && !readonly\(\) && !isPrinting && !isAutomation[\s\S]*editDecorations \? frame.colors/);
    assert.match(painting, /if \(!isPrinting && !isAutomation\) \{\s*opt\.overrideDefaultItemColor = itemColors;/);
    assert.match(prefs, /ScoreDisplayColors\.isEnabled\(scoreDisplayColors\)/);
    assert.match(prefs, /visible: root\.scoreDisplayColorsEnabled/);
    assert.match(prefs, /onClicked: root\.updateDisplayColors\(true, \(\{\}\)\)/);
});
