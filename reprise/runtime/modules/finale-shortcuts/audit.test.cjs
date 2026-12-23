// SPDX-License-Identifier: GPL-3.0-only
"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const fs = require("node:fs");
const crypto = require("node:crypto");
const {audit, read, profilePath, nativeWindowsPath} = require("./audit.cjs");
const historical = read(profilePath);
const stock = read(nativeWindowsPath);

test("data is the exact normalized Git blob from the documented 1.2.86 source", () => {
    const original = Buffer.from(fs.readFileSync(profilePath, "utf8").replace(/\r\n/g, "\n"), "utf8");
    const id = crypto.createHash("sha1").update("blob " + original.length + "\0").update(original).digest("hex");
    assert.equal(id, "1be38363b2c76f7206860efed9edffaad6679781");
});

test("stock and historical bindings account for both sides of the keypad handover", () => {
    const savedStock = JSON.stringify(stock), savedHistory = JSON.stringify(historical);
    const [longa, tie, grace, triplet] = audit(historical, stock);
    assert.deepEqual([longa.targetCount, tie.targetCount, grace.targetCount, triplet.targetCount], [1,1,1,1]);
    assert.deepEqual(longa.removes, ["Num+9"]);
    assert.deepEqual(tie.adds, ["Num+/"]);
    assert.deepEqual(grace.removes, ["Num+/"]);
    assert.deepEqual(triplet.adds, ["Num+9"]);
    assert.ok(tie.collisions.some(c => c.scope === "NOTATION_SELECTION" && c.sequence === "Num+/"
        && c.wouldRemainAfterWholeDelta === false));
    assert.ok(triplet.collisions.some(c => c.command.endsWith("/longa") && c.sequence === "Num+9"
        && c.wouldRemainAfterWholeDelta === false));
    assert.ok(longa.collisions.some(c => c.scope === "NOTATION_TAB" && c.preexisting && c.wouldRemainAfterWholeDelta));
    assert.ok(triplet.collisions.some(c => c.scope === "NOTATION_TEXT_EDITING" && c.preexisting && c.wouldRemainAfterWholeDelta));
    assert.equal(JSON.stringify(stock), savedStock);
    assert.equal(JSON.stringify(historical), savedHistory);
});

test("the active Finale preset binds keypad 9 to selected duration without rebinding Ctrl+3", () => {
    const current = read(require("node:path").join(__dirname, "finale27-1.3.json"));
    const command = "command://notation/add-triplet-in-selected-duration";
    const delta = audit(current, stock);
    const triplet = delta.find(row => row.command === command);
    assert.equal(triplet.scope, "NOTATION_SELECTION");
    assert.equal(triplet.targetCount, 1);
    assert.deepEqual(triplet.adds, ["Num+9"]);
    assert.deepEqual(delta.find(row => row.command.endsWith("/longa")).removes, ["9","Num+9"]);
    assert.ok(triplet.collisions.some(c => c.command.endsWith("/longa")
        && c.sequence === "Num+9" && !c.wouldRemainAfterWholeDelta));
    assert.ok(!delta.some(row => row.command === "command://notation/add-triplet"));
    const native = stock.find(g => g.scope === "NOTATION_SELECTION").shortcuts;
    assert.deepEqual(native.find(row => row.command === command).sequences, []);
    assert.deepEqual(native.find(row => row.command === "command://notation/add-triplet").sequences, ["Ctrl+3"]);
});

test("a caller's custom same-scope sequence or chord prefix is reported, not overwritten", () => {
    const snapshot = JSON.parse(JSON.stringify(stock));
    snapshot.find(g => g.scope === "NOTATION_SELECTION").shortcuts.push({
        command: "command://notation/review-custom", sequences: ["Num+9, X"]
    });
    const row = audit(historical, snapshot).find(r => r.command.endsWith("/add-triplet"));
    assert.deepEqual(row.collisions.filter(r => r.sameScope), [{
        sequence: "Num+9", other: "Num+9, X", relation: "prefix",
        command: "command://notation/review-custom", scope: "NOTATION_SELECTION",
        sameScope: true, preexisting: false, wouldRemainAfterWholeDelta: true
    }]);
});

test("targets missing or ambiguous in an incomplete snapshot are never claimed as working", () => {
    assert.ok(audit(historical, []).every(r => r.targetCount === 0));
    const duplicated = [{scope:"NOTATION", shortcuts:[
        {command:"command://notation/toggle-tie",sequences:["T"]},
        {command:"command://notation/toggle-tie",sequences:["R"]}
    ]}];
    assert.equal(audit(historical, duplicated).find(r => r.command.endsWith("/toggle-tie")).targetCount, 2);
    assert.throws(() => audit(historical, {}), TypeError);
});
test("the added Finale aliases target existing native commands with no literal stock collisions", () => {
    const current = read(require("node:path").join(__dirname, "finale27-1.3.json"));
    const snapshot = structuredClone(stock);
    const notation = snapshot.find(group => group.scope === "NOTATION").shortcuts;
    const commands = ["open-tuplet-configure-for-entry"];
    assert.ok(!current.flatMap(group => group.shortcuts).some(row => row.command.endsWith("/add-beam-begin")));
    const expected = [["Alt+9", "Alt+Num+9"]];
    const registrations = fs.readFileSync(require("node:path").resolve(__dirname,
        "../../../../src/notationscene/internal/notationcommandsregister.cpp"), "utf8");
    for (const suffix of commands) {
        const name = suffix.toUpperCase().replaceAll("-", "_") + "_COMMAND";
        assert.ok(registrations.includes(name + ","));
        const command = "command://notation/" + suffix;
        assert.ok(!snapshot.some(group => group.shortcuts.some(row => row.command === command)));
        notation.push({command, sequences: []}); // Native registry derives NOTATION for unbound commands.
    }
    const report = audit(current, snapshot);
    commands.forEach((suffix, index) => {
        const row = report.find(entry => entry.command === "command://notation/" + suffix);
        assert.equal(row.targetCount, 1);
        assert.deepEqual(row.adds, expected[index]);
        assert.ok(row.collisions.every(claim => !claim.wouldRemainAfterWholeDelta));
    });
});
test("Finale preset moves shadowed stock keys as a complete paired delta", () => {
    const current = read(require("node:path").join(__dirname, "finale27-1.3.json"));
    const snapshot = structuredClone(stock);
    snapshot.find(group => group.scope === "NOTATION").shortcuts.push(
        {command:"command://notation/add-beam-begin", sequences:[]},
        {command:"command://notation/open-tuplet-configure-for-entry", sequences:[]},
        {command:"command://notation/view/zoom-to-page-width", sequences:[]},
        {command:"command://notation/view/zoom-to-whole-page", sequences:[]});
    const result = audit(current, snapshot);
    const forCommand = suffix => result.find(row => row.command.endsWith(suffix));
    assert.deepEqual(forCommand("/toggle-mixer").adds, ["Ctrl+Shift+M"]);
    assert.deepEqual(forCommand("/toggle-mmrest").adds, ["Alt+Shift+M"]);
    assert.deepEqual(forCommand("/add-interval-plus9").adds, ["Ctrl+Shift+9"]);
    assert.deepEqual(forCommand("/enharmonic-spell-current").adds, ["Alt+E"]);
    assert.deepEqual(forCommand("/add-acciaccatura").removes, ["/", "Num+/"]);
    assert.equal(forCommand("/add-interval-plus8"), undefined);
    assert.equal(forCommand("/add-interval-minus8"), undefined);
    assert.deepEqual(forCommand("/toggle-tie").adds, ["Num+/"]);
    assert.deepEqual(forCommand("/toggle-visible").adds, ["H", "O", "Ctrl+H"]);
    assert.deepEqual(forCommand("/next-chord/b").removes, ["H"]);
    assert.deepEqual(forCommand("/enter-fret-7").removes, ["H"]);
    assert.deepEqual(forCommand("/toggle-percussion").removes, ["O"]);
    assert.deepEqual(forCommand("/repitch").adds, ["Ctrl+R"]);
    assert.deepEqual(forCommand("/add-slur").removes, ["S"]);
    assert.deepEqual(forCommand("/reset-shapes-and-positions").removes, ["Ctrl+R"]);
    assert.deepEqual(forCommand("/apply-system-lock").adds, ["Ctrl+L"]);
    assert.deepEqual(forCommand("/add-lyrics").removes, ["Ctrl+L"]);
    assert.deepEqual(forCommand("/zoom-to-page-width").adds, ["Ctrl+]"]);
    assert.deepEqual(forCommand("/zoom-to-whole-page").adds, ["Ctrl+["]);
    assert.ok(result.every(row => row.targetCount === 1 &&
        row.collisions.every(claim => claim.preexisting || !claim.wouldRemainAfterWholeDelta)));
    assert.ok(!result.some(row => row.command.endsWith("/add-beam-auto")));
});

test("Finale selection extends to the score ends; system commands remain distinct", () => {
    const current = read(require("node:path").join(__dirname, "finale27-1.3.json"));
    const report = audit(current, stock);
    for (const [command, key] of [
        ["begin-score", "Shift+Home"], ["end-score", "Shift+End"],
        ["begin-system", "Ctrl+Shift+Home"], ["end-system", "Ctrl+Shift+End"]
    ]) {
        const row = report.find(item => item.command.endsWith("/add-to-selection/" + command));
        assert.equal(row.scope, "NOTATION_SELECTION");
        assert.equal(row.targetCount, 1);
        assert.deepEqual(row.adds, [key]);
        assert.ok(row.collisions.every(claim => !claim.wouldRemainAfterWholeDelta));
    }
});

test("Finale reserves Ctrl+Shift+A for its focused score route, not native chord insertion or global Cancel", () => {
    const current = read(require("node:path").join(__dirname, "finale27-1.3.json"));
    const report = audit(current, stock);
    const insert = report.find(row => row.command.endsWith("/add-note/insert-chord/a"));
    assert.deepEqual(insert.removes, ["Ctrl+Shift+A"]);
    assert.equal(insert.scope, "NOTATION");
    assert.ok(!current.flatMap(group => group.shortcuts).some(row => row.sequences.includes("Ctrl+Shift+A")));
    assert.equal(report.find(row => row.command === "command://notation/cancel"), undefined);
});
