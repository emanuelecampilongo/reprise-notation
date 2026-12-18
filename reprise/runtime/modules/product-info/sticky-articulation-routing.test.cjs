// SPDX-License-Identifier: GPL-3.0-only
"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");

function load(file) {
    const env = vm.createContext({exports:{}, require(asset) { return load(path.resolve(path.dirname(file), asset)); }});
    vm.runInContext(fs.readFileSync(file, "utf8"), env);
    return env.exports;
}

function harness() {
    const routing = load(path.join(__dirname, "sticky-articulation-routing.js"));
    let active = "";
    const calls = [];
    const host = {
        active: () => active !== "",
        acquire(code) { active = code; calls.push(code); return true; },
        release() { active = ""; calls.push("released"); },
        settings: () => ({"A:S":"A"}), // The live custom MetaTool override, not a hardcoded S.
        openChooser(id, file, title) { calls.push([id, file, title]); return true; }
    };
    const key = input => routing.key(host,{phase:"press", sequence:"", key:"S", plain:true, keypad:false,
        noteNameInput:true, regularStaff:true, repeat:false,...input});
    return {routing,host,key,calls};
}

test("actual routing recognizes both independent aliases and the installed custom MetaTool", () => {
    const f = harness();
    assert.equal(f.key({sequence:"Ctrl+Num+*"}),true);
    assert.equal(f.key({sequence:"S"}),true);
    assert.deepEqual(f.calls,["articAccentAbove"]);
    assert.equal(f.key({sequence:"Ctrl+Alt+Shift+A"}),true);
    assert.deepEqual(f.calls,["articAccentAbove","released"]);
});

test("reassigned trigger reserves only its chosen stroke; otherwise remains inactive", () => {
    const f = harness(), settings={scoreShortcuts:{stickyArticulation:"Ctrl+G"}};
    assert.equal(f.key({sequence:"Ctrl+Num+*",settings}),false);
    assert.equal(f.key({sequence:"Ctrl+Alt+Shift+A",settings}),false);
    assert.equal(f.key({sequence:"Ctrl+G",settings, regularStaff:false}),false);
    assert.equal(f.key({sequence:"Ctrl+G",settings, noteNameInput:false}),false);
    assert.equal(f.key({sequence:"Ctrl+G",settings}),true);
    assert.equal(f.key({sequence:"Return",key:"Return",settings}),true);
    assert.deepEqual(f.calls,[[1,"StickyArticulationPicker.qml","Persistent articulation"]]);
    f.routing.choice(f.host,1,"articTenutoAbove");
    assert.equal(f.calls[1],"articTenutoAbove");
});
