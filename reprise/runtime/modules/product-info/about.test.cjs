// SPDX-License-Identifier: GPL-3.0-only
const { strict: assert } = require("node:assert");
const { readFileSync } = require("node:fs");
const { join } = require("node:path");
const test = require("node:test");
const vm = require("node:vm");

const qml = readFileSync(join(__dirname, "About.qml"), "utf8");

test("standalone plugin Info has complete text without native translation globals", () => {
    assert.doesNotMatch(qml, /\bqsTrc\s*\(/);
    const localeBinding = qml.match(/property string languageTag:\s*(.+)/)[1];
    const italianBinding = qml.match(/readonly property bool italian:\s*(.+)/)[1];
    const word = qml.match(/function word\([^)]*\)\s*\{[^}]+\}/)[0];
    const bindings = [...qml.matchAll(/^\s*(?:text|label):\s*(root\.word\(.+\))$/gm)].map(match => match[1]);
    assert.equal(bindings.length, 8);

    function evaluate(name) {
        const context = vm.createContext({ Qt: { locale: () => ({ name }) } });
        const languageTag = vm.runInContext(localeBinding, context);
        const italian = vm.runInContext(italianBinding, vm.createContext({ languageTag }));
        const translated = vm.createContext({ italian });
        translated.root = { word: vm.runInContext("(" + word + ")", translated) };
        return bindings.map(binding => vm.runInContext(binding, translated));
    }

    assert.deepEqual(evaluate("it_IT"), [
        "Plugin Reprise Notation", "Strumenti di scrittura ispirati a Finale",
        "Configura strumenti e Metatools", "Preferenze \u2192 Reprise Notation",
        "Attiva o disattiva il plugin", "Estensioni \u2192 Gestisci estensioni",
        "Manuale utente", "Manuale per sviluppatori"
    ]);
    const english = [
        "Reprise Notation Plugin", "Finale-inspired notation tools",
        "Configure tools and Metatools", "Preferences \u2192 Reprise Notation",
        "Enable or disable the plugin", "Extensions \u2192 Manage extensions",
        "User guide", "Developer guide"
    ];
    assert.deepEqual(evaluate("en_US"), english);
    assert.deepEqual(evaluate("fr_FR"), english);
    assert.match(qml, /\/blob\/main\/reprise\/docs\/user-guide\/README\.md/);
    assert.match(qml, /\/blob\/main\/reprise\/docs\/developers\/README\.md/);
});
