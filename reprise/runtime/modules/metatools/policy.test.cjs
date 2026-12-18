// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const script = { exports: {} };
vm.runInNewContext(fs.readFileSync(path.join(__dirname, "policy.js"), "utf8"), script);
const p = script.exports;
const json = value => JSON.parse(JSON.stringify(value));
function store(start = {}) {
    let value = start;
    let revision = 0;
    let writes = 0;
    return {
        read: () => ({ value, revision }),
        compareAndSet(expected, next) {
            if (expected !== revision) return false;
            value = next;
            ++revision;
            ++writes;
            return true;
        },
        writes: () => writes
    };
}
test("factory maps, free slots and context-isolated identifiers", () => {
    assert.equal(p.rows("A", {}, true).length, 13);
    assert.equal(p.rows("E", {}, true).length, 11);
    assert.equal(p.rows("A", {}, false).length, 36);
    assert.equal(p.marking("A", "F", {}).kind, "fermata");
    assert.equal(p.marking("E", "F", {}).code, "fp");
    assert.equal(p.marking("A", "1", {}), null);
    assert.equal(p.effectiveSlot("A", "S", { "A:S": "A", "A:A": "" }), "A");
    assert.equal(p.marking("A", "S", { "A:S": "A", "A:A": "" }).code, "articAccentAbove");
    assert.equal(p.validOverrides({ "A:S": "1" }), false);
});
test("presentation fields do not invalidate or reset assignments", () => {
    const hiddenToolbarActions = { articulations: true };
    const db = store({ "A:S": "A", "!E": false, hiddenToolbarActions });
    const assignments = p.assignmentOverrides(db.read().value);
    assert.deepEqual(json(assignments), { "A:S": "A", "!E": false });
    assert.equal(p.marking("A", "S", assignments).code, "articAccentAbove");
    assert.equal(p.usesAssignedKeys("E", assignments), false);
    const editor = p.editSession(db);
    editor.restoreDefaults();
    assert.equal(editor.apply(), true);
    assert.deepEqual(json(db.read().value), { "!E": false, hiddenToolbarActions });
    assert.deepEqual(json(p.assignmentOverrides({ "A:S": "invalid", hiddenToolbarActions })), {});
});

test("editing, reset and Cancel are staged; Apply persists atomically", () => {
    const db = store({ "A:S": "A" });
    const first = p.editSession(db);
    first.restoreDefaults();
    first.assign("E", "5", "");
    assert.equal(db.writes(), 0);
    first.cancel();
    assert.equal(first.apply(), false);
    assert.deepEqual(db.read().value, { "A:S": "A" });
    const second = p.editSession(db);
    second.assign("A", "S", "");
    second.assign("A", "1", "J");
    assert.equal(second.apply(), true);
    assert.deepEqual(json(db.read().value), { "A:S": "", "A:1": "J" });
    assert.equal(db.writes(), 1);
    const stale = p.editSession(db);
    stale.restoreDefaults();
    const newer = p.editSession(db);
    newer.assign("E", "A", "F");
    assert.equal(newer.apply(), true);
    assert.equal(stale.apply(), false);
    assert.equal(db.writes(), 2);
    const reset = p.editSession(db);
    reset.restoreDefaults();
    assert.equal(reset.apply(), true);
    assert.deepEqual(json(db.read().value), {});
    assert.equal(p.editSession(db).apply(), true);
    assert.equal(db.writes(), 3);  // no write for unchanged preferences
});
test("moving a Metatool preserves the function, protects occupied keys, and writes once", () => {
    const db = store({ "!E": false, unrelated: 42 });
    const edit = p.editSession(db);
    assert.equal(edit.move("A", "A", "E", "A"), false);
    assert.equal(edit.move("A", "A", "1", "A"), true);
    assert.equal(db.writes(), 0);
    assert.equal(edit.apply(), true);
    assert.equal(db.writes(), 1);
    assert.equal(db.read().value["A:1"], "A");
    assert.equal(db.read().value["A:A"], "");
    assert.equal(db.read().value.unrelated, 42);
    assert.equal(db.read().value["!E"], false);
});
test("plain contextual hold and click: nonnative gesture is taken only in the active tool", () => {
    const tool = p.holdSession(), calls = [];
    const key = (phase, value, options = {}) => ({ phase, key: value, plain: true, repeat: false, ...options });
    const pointer = (phase, options = {}) => ({ phase, x: 11, y: 7, primary: true, plain: true, ...options });
    const host = { applyMarkAt: (...args) => { calls.push(args); return false; } };
    assert.equal(tool.key(key("press", "F"), {}), false);
    tool.select("A");
    assert.equal(tool.key(key("override", "F"), {}), true);
    assert.equal(tool.pointer(pointer("press"), host), false);
    assert.equal(tool.key(key("press", "F"), {}), true);
    assert.equal(tool.pointer(pointer("press"), host), true);
    assert.equal(tool.pointer(pointer("double"), host), true);
    assert.deepEqual(calls, [[11, 7, "fermata", "fermataAbove"]]);
    assert.equal(tool.key(key("release", "F", { repeat: true }), {}), true);
    assert.equal(tool.pointer(pointer("press", { plain: false }), host), false);
    tool.select("E");
    assert.equal(tool.pointer(pointer("press"), host), false);
    assert.equal(tool.key(key("press", "1", { keypad: true }), {}), false);
    assert.equal(tool.key(key("press", "F"), {}), true);
    assert.equal(tool.pointer(pointer("press"), host), true);
    assert.deepEqual(calls[1], [11, 7, "dynamic", "fp"]);
    assert.equal(tool.key(key("release", "F"), {}), true);
    assert.equal(tool.pointer(pointer("press"), host), false);
    tool.key(key("press", "F"), {});
    tool.clear();
    assert.equal(tool.pointer(pointer("press"), host), false);
});

test("installed macro entry points load their own gesture and use the persisted assignment", () => {
    const dir = __dirname;
    const manifest = JSON.parse(fs.readFileSync(path.join(dir, "manifest.json")));
    const toolRequests = [];
    const dialogRequests = [];
    const definitions = script.exports;
    function module(file) {
        const sandbox = { exports: {}, require(name) {
            if (name === "./policy.js") return definitions;
            if (name === "./gesture.js") return module("gesture.js");
            if (name === "MuseApi.NotationGestures") return {
                toggle(name, option) { toolRequests.push([name, option]); },
                openEditor(file, title) { dialogRequests.push([file, title]); },
                openSelectedStaffEditor(file, title) { dialogRequests.push([file, title]); return true; },
                openSelectedAnnotationEditor(file, title) { dialogRequests.push([file, title]); return true; },
                openSelectedMarkEditor(file, title) { dialogRequests.push([file, title]); return true; }
            };
            throw new Error("Unexpected module: " + name);
        } };
        vm.runInNewContext(fs.readFileSync(path.join(dir, file), "utf8"), sandbox);
        return sandbox;
    }
    for (const action of manifest.actions) {
        module(action.path)[action.func]();
    }
    assert.deepEqual(toolRequests, [["articulations.js", undefined], ["expressions.js", undefined],
        ["play-from-point.js", "all"], ["play-from-point.js", "staff"],
        ["scrub-audition.js", "all"], ["scrub-audition.js", "staff"]]);
    assert.deepEqual(dialogRequests, [["ArticulationsPicker.qml", "Articulations"], ["ExpressionsPicker.qml", "Expressions"],
        ["Audition.qml", "Audition onset"], ["PreferencesSection.qml", "Configure Metatools"]]);
    let stored = {};
    const marks = [];
    const host = { storedSettings: () => stored, applyMarkAt: (...mark) => { marks.push(mark); } };
    const articulation = module(toolRequests[0][0]).exports;
    const expression = module(toolRequests[1][0]).exports;
    assert.equal(articulation.key("press", "S", true, false, false, host), true);
    assert.equal(articulation.begin(host, 10, 12), true);
    assert.deepEqual(marks.pop(), [10, 12, "articulation", "articStaccatoAbove"]);
    articulation.inputReset();
    assert.equal(articulation.begin(host, 10, 12), false);
    stored = { "A:S": "", "A:Q": "S", hiddenToolbarActions: { articulations: true, expressions: true } };
    assert.equal(articulation.key("press", "S", true, false, false, host), false);
    assert.equal(articulation.key("press", "Q", true, false, false, host), true);
    assert.equal(articulation.begin(host, 10, 12), true);
    assert.deepEqual(marks.pop(), [10, 12, "articulation", "articStaccatoAbove"]);
    assert.equal(expression.key("press", "F", true, false, false, host), true);
    assert.equal(expression.begin(host, 15, 20), true);
    assert.deepEqual(marks.pop(), [15, 20, "dynamic", "fp"]);
    // Saving a pause after the press and before a click must revoke the held key.
    assert.equal(articulation.key("press", "Q", true, false, false, host), true);
    stored["!A"] = false;
    assert.equal(articulation.begin(host, 10, 12), false);
    delete stored["!A"];
    assert.equal(articulation.begin(host, 10, 12), false);
    assert.deepEqual(marks, []);
});

test("Smart Shape still captures only its second click; inactive Metatools cannot claim key events", () => {
    const source = fs.readFileSync(path.join(__dirname, "../smart-slur/gesture.js"), "utf8");
    const catalog = { exports: {} };
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "../smart-slur/catalog.js"), "utf8"), catalog);
    const smart = { exports: {}, require(name) {
        assert.equal(name, "./catalog.js");
        return catalog.exports;
    } };
    vm.runInNewContext(source, smart);
    const methods = smart.exports;
    const plugin = p.holdSession(); // no articulation/expression lease armed
    for (const phase of ["override", "press", "release"])
        assert.equal(plugin.key({ phase, key: "S", plain: true, repeat: false }, {}), false);

    for (const option of ["slur", "crescendo", "diminuendo"]) {
        const observed = [];
        const host = {
            captureStart(x, y, radius, includeRests) { observed.push(["capture", x, y, radius, includeRests]); return true; },
            platformDragDistance() { return 4; },
            sampleTarget() { return { sameStaff: true, later: true }; },
            showSpanPreview(kind) { observed.push(["preview", kind]); },
            clearPreview() {},
            commitSpan(kind) { observed.push(["commit", kind]); }
        };
        assert.equal(methods.begin(host, 10, 10, false, option), false);
        assert.deepEqual(observed, []);
        assert.equal(methods.begin(host, 10, 10, true, option), true);
        methods.move(host, 18, 12);
        methods.finish(host, 18, 12);
        assert.deepEqual(observed, [["capture", 10, 10, 9, true], ["preview", option], ["commit", option]]);
    }
});

test("historical sfz sffz sfp are assignable only in Expressions and never default keys", () => {
    const db = store({ "A:S": "A" });
    const extra = ["sfz", "sffz", "sfp"];
    const draft = p.editSession(db);
    for (const [i, code] of extra.entries()) {
        const id = "dynamic:" + code;
        const key = "UVW"[i];
        assert.equal(p.marking("E", key, {}), null);
        assert.equal(p.choices("E").some(choice => choice.key === id), true);
        assert.equal(p.choices("A").some(choice => choice.key === id), false);
        assert.equal(p.validOverrides({ ["A:" + key]: id }), false);
        assert.equal(draft.assign("A", key, id), false);
        assert.equal(draft.assign("E", key, id), true);
    }
    assert.equal(p.validOverrides({ "E:A": "constructor" }), false);
    assert.equal(p.validOverrides({ "E:A": "dynamic:invalid" }), false);
    assert.equal(draft.apply(), true);
    assert.equal(db.writes(), 1);
    assert.equal(db.read().value["A:S"], "A");
    const calls = [];
    const hold = p.holdSession();
    hold.select("E");
    for (const [i, code] of extra.entries()) {
        const key = "UVW"[i];
        assert.equal(p.editSession(db).snapshot()["E:" + key], "dynamic:" + code);
        assert.equal(hold.key({ phase: "press", key, plain: true }, db.read().value), true);
        assert.equal(hold.pointer({ phase: "press", plain: true, primary: true, x: 4, y: 7 }, {
            applyMarkAt: (...args) => calls.push(args)
        }), true);
        hold.key({ phase: "release", key });
    }
    assert.deepEqual(calls, extra.map(code => [4, 7, "dynamic", code]));
});

test("pausing a context preserves its assignments and returns keys to the native editor", () => {
    const db = store({ "A:S": "A", "E:1": "" });
    const cancel = p.editSession(db);
    cancel.setUsesAssignedKeys("A", false);
    assert.deepEqual(json(cancel.snapshot()), { "A:S": "A", "E:1": "", "!A": false });
    cancel.cancel();
    assert.equal(db.writes(), 0);
    const apply = p.editSession(db);
    assert.equal(apply.setUsesAssignedKeys("global", false), false);
    assert.equal(apply.setUsesAssignedKeys("E", "false"), false);
    assert.equal(apply.setUsesAssignedKeys("A", false), true);
    assert.equal(apply.apply(), true);
    const saved = db.read().value;
    assert.equal(p.validOverrides(saved), true);
    assert.equal(p.validOverrides({ "!A": true }), false);
    assert.equal(p.effectiveSlot("A", "S", saved), "A");
    const hold = p.holdSession(), calls = [];
    const key = (phase, value) => ({ phase, key: value, plain: true });
    const mouse = { phase: "press", primary: true, plain: true, x: 2, y: 1 };
    const host = { applyMarkAt: (...args) => calls.push(args) };
    hold.select("A");
    assert.equal(hold.key(key("override", "S"), saved), false);
    assert.equal(hold.key(key("press", "S"), saved), false);
    assert.equal(hold.pointer(mouse, host), false);
    assert.equal(hold.key(key("release", "S"), saved), false);
    hold.select("E");
    assert.equal(hold.key(key("press", "2"), saved), true);
    assert.equal(hold.pointer(mouse, host), true);
    assert.deepEqual(calls, [[2, 1, "dynamic", "fff"]]);
    const reset = p.editSession(db);
    reset.restoreDefaults();
    assert.deepEqual(json(reset.snapshot()), { "!A": false });
    assert.equal(reset.setUsesAssignedKeys("A", true), true);
    assert.equal(reset.apply(), true);
    assert.deepEqual(json(db.read().value), {});
});

test("plugin dictionary falls back to English and does not localize music data", () => {
    const dictionary = { exports: {} };
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "strings.js"), "utf8"), dictionary);
    const tr = dictionary.exports.tr;
    assert.equal(tr("it-IT", "Go to Shortcuts"), "Vai a Scorciatoie");
    assert.equal(tr("fr_FR", "Go to Shortcuts"), "Go to Shortcuts");
    assert.equal(tr("it_IT", "Go to Shortcuts", { "Go to Shortcuts": "Override" }), "Override");
    assert.equal(tr("it", "Andante"), "Andante");
    for (const choice of p.legacyTempoChoices())
        if (!choice.caption) assert.notEqual(tr("it", choice.label), choice.label);
});

test("audition scrub visits each onset once, locks its staff and releases the input lease", () => {
    const script = { exports: {} };
    vm.runInNewContext(fs.readFileSync(path.join(__dirname, "scrub-audition.js"), "utf8"), script);
    const scrub = script.exports, requests = [];
    let hit = {};
    const host = {
        sampleOnset: () => hit,
        auditionSampledOnset: (staffOnly, duration) => requests.push([hit.onset, staffOnly, duration])
    };
    assert.equal(scrub.begin(host, 0, 0, false, "staff"), false);
    hit = { onset: "0", sameStaff: true };
    assert.equal(scrub.begin(host, 0, 0, true, "staff"), false);
    assert.equal(scrub.begin(host, 0, 0, false, "staff"), true);
    scrub.move(host, 3, 0);
    hit = { onset: "80", sameStaff: false };
    scrub.move(host, 5, 5);
    hit = { onset: "80", sameStaff: true };
    scrub.move(host, 5, 0);
    scrub.finish();
    hit = { onset: "160", sameStaff: true };
    scrub.move(host, 9, 0);
    assert.equal(scrub.begin(host, 9, 0, false, "all"), true);
    hit = { onset: "200", sameStaff: false };
    scrub.move(host, 10, 5);
    scrub.inputReset();
    hit = { onset: "200", sameStaff: true };
    scrub.move(host, 10, 0);
    assert.deepEqual(requests, [["0", true, 160], ["80", true, 160], ["160", false, 160], ["200", false, 160]]);
});

test("historical Tempo options retain beat units, names and metric relations", () => {
    const choices = p.legacyTempoChoices();
    assert.equal(choices.length, 29);
    assert.deepEqual(json(choices.filter(choice => choice.restore).map(choice => [choice.restore, choice.caption])),
        [["previous", "a tempo"], ["initial", "tempo primo"]]);
    assert.deepEqual(json(choices[0]), { beat: "quarter", label: "Quarter note = 120 BPM", bpm: 120, caption: "", right: "" });
    assert.equal(choices.find(choice => choice.beat === "dotted-eighth" && !choice.right).bpm, 80);
    assert.equal(choices.find(choice => choice.caption === "Lento").bpm, 52.5);
    assert.equal(choices.filter(choice => choice.right.length > 0).length, 7);
    assert.deepEqual(json(choices.filter(choice => choice.right.length > 0).map(choice => [choice.beat, choice.right])),
        [["quarter", "dotted-quarter"], ["dotted-quarter", "quarter"], ["half", "quarter"], ["quarter", "half"],
            ["eighth", "eighth"], ["quarter", "quarter"], ["dotted-eighth", "quarter"]]);
});


test("configure opens the approved unified panel without opening the legacy fallback", () => {
    const source = fs.readFileSync(path.join(__dirname, "actions.js"), "utf8");
    for (const available of [true, false]) {
        const calls = [];
        const sandbox = { require(name) {
            assert.equal(name, "MuseApi.NotationGestures");
            return {
                openConfiguredPreferences(...args) {
                    assert.deepEqual(args, []);
                    calls.push("approved");
                    return available;
                },
                openEditor(file, title) { calls.push(file + ":" + title); }
            };
        } };
        vm.runInNewContext(source, sandbox);
        sandbox.configure();
        assert.deepEqual(calls, available ? ["approved"] : ["approved", "PreferencesSection.qml:Configure Metatools"]);
    }
});
