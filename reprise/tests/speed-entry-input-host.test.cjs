// SPDX-License-Identifier: GPL-3.0-only
"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const { createMidiRoute } = require("./fixtures/input-host/midi-route.cjs");
const { createEntryGateway } = require("./fixtures/input-host/entry-gateway.cjs");

const event = (kind, pitch, velocity = 80, channel = 0) => ({ kind, pitch, velocity, channel });
const on = (pitch, channel) => event("note-on", pitch, 72, channel);
const off = (pitch, channel) => event("note-off", pitch, 0, channel);
function router() {
    const native = [], plugin = [], resets = [];
    let idle = true;
    const owner = { onMidi: e => (plugin.push(e), true), onInputReset: r => resets.push(r) };
    const route = createMidiRoute(raw => (native.push(raw), "stock"), () => idle);
    return { route, native, plugin, resets, owner, setIdle: value => { idle = value; } };
}

test("unleased native handling is bit-for-bit by identity; held stock note and output block lease", () => {
    const { route, owner, native, setIdle } = router();
    const raw = { frame: [1, 2, 3, 4], midi2: true };
    assert.equal(route.route(raw, on(60)), "stock");
    assert.equal(native[0], raw);
    assert.equal(route.acquire(owner), false);
    route.route(raw, off(60));
    setIdle(false);
    assert.equal(route.acquire(owner), false);
    setIdle(true);
    assert.equal(route.acquire(owner), true);
});

test("stock note-off never switches owner, including velocity-zero and unmatched", () => {
    const { route, owner, native, plugin } = router();
    owner.onMidi = e => (plugin.push(e), false);
    route.acquire(owner);
    route.route("on", on(60));
    owner.onMidi = () => { throw Error("must not offer stock release"); };
    route.route("zero", event("note-on", 60, 0));
    route.route("unknown", off(61));
    assert.deepEqual(native, ["on", "zero", "unknown"]);
    assert.equal(plugin.length, 1);
});

test("captured releases remain suppressed after revoke, do not reach a replacement lease", () => {
    const { route, owner, native, plugin } = router();
    route.acquire(owner);
    assert.equal(route.route("on", on(60)), "captured");
    route.revoke("focus");
    route.acquire(owner); // Even reusing the same callback cannot inherit the prior lease.
    route.route("repeat-held", on(60));
    route.route("off", off(60));
    assert.equal(plugin.length, 1);
    assert.deepEqual(native, []);
    route.route("new-on", on(60));
    assert.equal(plugin.length, 2);
});

test("decline or throw passes new onsets once; off drains stock and panic controllers still reach stock", () => {
    const { route, owner, native, resets } = router();
    owner.onMidi = () => { throw Error("broken session"); };
    route.acquire(owner);
    assert.equal(route.route("on", on(62)), "stock");
    assert.equal(route.acquire(owner), false);
    route.route("panic", { kind: "control-change", channel: 0, controller: 123 });
    route.route("off", off(62));
    assert.deepEqual(native, ["on", "panic", "off"]);
    assert.deepEqual(resets, ["callback-error"]);
});

test("separate channel/pitch owners; panic cancels both tool batches and preserves off ownership", () => {
    const { route, owner, native, resets } = router();
    route.acquire(owner);
    route.route("capture", on(61));
    owner.onMidi = e => e.channel === 0;
    route.route("native-other-channel", on(61, 1));
    route.route("panic", { kind: "control-change", channel: 0, controller: 120 });
    route.route("capture-off", off(61));
    route.route("native-off", off(61, 1));
    assert.deepEqual(native, ["native-other-channel", "panic", "native-off"]);
    assert.deepEqual(resets, ["native-fallback", "all-notes-off"]);
});

test("port handover cannot be rearmed without end-of-epoch and native drain confirmation", () => {
    const { route, owner, native } = router();
    route.acquire(owner);
    route.route("capture", on(70));
    assert.equal(route.replacePort(false), false);
    assert.equal(route.acquire(owner), false);
    route.route("old-off", off(70));
    assert.deepEqual(native, []);
    assert.equal(route.replacePort(true), true);
    assert.equal(route.acquire(owner), true);
});

const spec = (kind, notes) => ({ kind, duration: { numerator: 1, denominator: 4, dots: 0 }, notes });
const note = pitch => ({ pitch, velocity: 72 });

function scoreAdapter() {
    let token = "score1:view2:rev3";
    let blocked = "";
    const undo = [];
    let calls = 0;
    const gateway = createEntryGateway({
        applyAtomically(provided, snapshot) {
            ++calls;
            if (provided !== token) return { applied: false, reason: "stale" };
            if (blocked) return { applied: false, reason: blocked };
            undo.push(snapshot); // Mock models publication only after all guards.
            token += "+";
            return { applied: true };
        }
    });
    return { gateway, undo, block: reason => { blocked = reason; }, calls: () => calls };
}

test("invalid inputs never cross the atomic boundary", () => {
    const { gateway, undo, calls } = scoreAdapter();
    for (const bad of [spec("chord", [note(60), note(60)]), spec("rest", [note(60)]),
        spec("single-note", [note(128)]), spec("chord", [note(60), null]),
        { kind: "rest", duration: { numerator: 5, denominator: 8, dots: 0 }, notes: [] }]) {
        assert.equal(gateway.requestEntry("score1:view2:rev3", bad).applied, false);
    }
    assert.equal(calls(), 0);
    assert.equal(undo.length, 0);
});

test("stale, tied, tuplet, linked, full and occupied targets are refused by adapter with no Undo", () => {
    const { gateway, undo, block } = scoreAdapter();
    assert.equal(gateway.requestEntry("old", spec("rest", [])).reason, "stale");
    for (const reason of ["tied", "tuplet", "linked", "occupied", "bar-crossing", "readonly"]) {
        block(reason);
        assert.equal(gateway.requestEntry("score1:view2:rev3", spec("rest", [])).reason, reason);
        // In the mock the rejection reason stands in for not-yet-wired native checks.
        assert.equal(undo.length, 0);
    }
});

test("one owned chord call yields exactly one record and invalidates the old token", () => {
    const { gateway, undo, calls } = scoreAdapter();
    const input = spec("chord", [note(60), note(64), note(67)]);
    assert.equal(gateway.requestEntry("score1:view2:rev3", input).applied, true);
    input.notes[0].pitch = 128;
    assert.equal(undo[0].notes[0].pitch, 60);
    assert.equal(gateway.requestEntry("score1:view2:rev3", spec("rest", [])).reason, "stale");
    assert.equal(calls(), 2);
    assert.equal(undo.length, 1);
});

test("production policy, mock exclusive ingress and separate gateway compose without native replay", () => {
    const source = fs.readFileSync(path.join(__dirname, "../runtime/modules/speed-entry/session.js"), "utf8");
    const sandbox = { exports: {} };
    vm.runInNewContext(source, sandbox);
    const { gateway, undo, block } = scoreAdapter();
    const { route, native } = router();
    let callback;
    const ctx = { active: true, eligible: true, windows: true, finaleProfile: true,
        capsLock: true, midiOptIn: true, midiInputEnabled: true, scope: "scope1", entryToken: "score1:view2:rev3" };
    const session = sandbox.exports.createSession({
        inputContext: () => ctx,
        armTimer: (_, fn) => (callback = fn, 1),
        cancelTimer: () => {},
        requestEntry: gateway.requestEntry
    });
    route.acquire(session);
    session.onKey({ phase: "down", key: "5" });
    block("occupied");
    route.route("a", on(59));
    route.route("af", off(59));
    callback();
    assert.equal(undo.length, 0);
    assert.deepEqual(native, []);
    block("");
    route.route("b", on(60));
    route.route("c", on(64));
    route.route("d", on(67));
    callback();
    assert.equal(undo.length, 1);
    assert.equal(undo[0].kind, "chord");
    assert.deepEqual(native, []);
});
