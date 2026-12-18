// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const { readFileSync } = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const bundle = path.join(__dirname, "../runtime/modules/speed-entry/session.js");
const source = readFileSync(bundle, "utf8");

function harness(options = {}) {
    const sandbox = { exports: {} };
    vm.runInNewContext(source, sandbox, { filename: bundle });
    const context = {
        active: true, eligible: true, scope: "view-a:score-1", entryToken: "entry-1",
        windows: true, finaleProfile: true, capsLock: true, midiOptIn: true, midiInputEnabled: true,
        insertionMode: false, ...options
    };
    const timers = new Map(), writes = [];
    let now = 0, serial = 0, acceptWrites = true;
    const host = {
        inputContext: () => ({ ...context }),
        armTimer(ms, callback) {
            if (context.forceTimerRefusal) return null;
            const id = ++serial;
            timers.set(id, { at: now + ms, callback });
            return id;
        },
        cancelTimer: id => timers.delete(id),
        requestEntry(entryToken, entry) {
            writes.push({ entryToken, ...JSON.parse(JSON.stringify(entry)) });
            return acceptWrites;
        }
    };
    const session = sandbox.exports.createSession(host);
    const key = (key, extra = {}) => session.onKey({ phase: "down", key, ...extra });
    const midi = (pitch, velocity = 70, channel = 0, kind = "note-on") => session.onMidi({ kind, pitch, velocity, channel });
    function tick(ms) {
        const finish = now + ms;
        while (true) {
            const next = Array.from(timers.entries()).sort((a, b) => a[1].at - b[1].at)[0];
            if (!next || next[1].at > finish) {
                break;
            }
            now = next[1].at;
            timers.delete(next[0]);
            next[1].callback();
        }
        now = finish;
    }
    return { session, context, timers, writes, key, midi, tick, refuseWrites() { acceptWrites = false; } };
}

test("arming the contextual fixed duration does not edit; override and auto-repeat do not arm", () => {
    const h = harness();
    assert.equal(h.key("5", { phase: "shortcut-override" }), true);
    assert.equal(h.key("5", { repeat: true }), true);
    assert.equal(h.midi(60), false);
    assert.equal(h.key("5", { keypad: true }), true);
    assert.deepEqual(h.writes, []);
    assert.equal(h.midi(60), true);
    h.tick(35);
    assert.deepEqual(h.writes, [{
        entryToken: "entry-1", duration: { numerator: 1, denominator: 4, dots: 0 },
        kind: "single-note", notes: [{ pitch: 60, velocity: 70 }]
    }]);
});

test("supports all historical latch durations and the shortest Ctrl+0", () => {
    for (const [digit, num, den] of [
        ["1", 1, 64], ["2", 1, 32], ["3", 1, 16], ["4", 1, 8],
        ["5", 1, 4], ["6", 1, 2], ["7", 1, 1], ["8", 2, 1], ["0", 1, 128], ["%", 1, 4]
    ]) {
        const h = harness();
        assert.equal(h.key(digit, { ctrl: digit === "0" }), true);
        assert.equal(h.midi(61), true);
        h.tick(35);
        assert.deepEqual(h.writes[0].duration, { numerator: num, denominator: den, dots: 0 });
    }
});

test("the 35 ms window starts at the first note, with one write and cross-channel deduplication", () => {
    const h = harness();
    h.key("4");
    h.midi(67, 55);
    h.tick(20);
    h.midi(60, 35, 1);
    h.midi(60, 85, 2);
    h.midi(64, 87);
    assert.equal(h.midi(64, 0), true);
    assert.equal(h.midi(67, 55, 0, "note-off"), true);
    h.tick(14);
    assert.equal(h.writes.length, 0);
    h.tick(1);
    assert.deepEqual(h.writes[0].notes, [{ pitch: 60, velocity: 85 }, { pitch: 64, velocity: 87 }, { pitch: 67, velocity: 55 }]);
    assert.equal(h.writes[0].kind, "chord");
    assert.equal(h.midi(72, 81), true);
    h.tick(35);
    assert.equal(h.writes.length, 2);
    assert.equal(h.writes[1].kind, "single-note");
});

test("three distinct adjacent pitches are a rest; a triad or four adjacent pitches are chords", () => {
    for (const [pitches, kind] of [
        [[60, 61, 62, 61], "rest"], [[60, 64, 67], "chord"], [[60, 61, 62, 63], "chord"]
    ]) {
        const h = harness();
        h.key("5");
        pitches.forEach((pitch, channel) => h.midi(pitch, 100, channel));
        h.tick(35);
        assert.equal(h.writes[0].kind, kind);
        if (kind === "rest") {
            assert.deepEqual(h.writes[0].notes, []);
        }
    }
});

test("Ctrl+Shift+duration requests an undotted rest only in the owning context", () => {
    const h = harness({ capsLock: false, midiOptIn: false });
    assert.equal(h.key("5", { ctrl: true, shift: true, phase: "shortcut-override" }), true);
    assert.equal(h.key("5", { ctrl: true, shift: true, repeat: true }), true);
    assert.equal(h.key("5", { ctrl: true, shift: true, keypad: true }), false);
    assert.equal(h.key("8", { ctrl: true, shift: true }), false);
    assert.equal(h.key("%", { ctrl: true, shift: true }), true);
    assert.deepEqual(h.writes[0], {
        entryToken: "entry-1", duration: { numerator: 1, denominator: 4, dots: 0 }, kind: "rest", notes: []
    });
    h.context.active = false;
    assert.equal(h.key("5", { ctrl: true, shift: true }), false);
    assert.equal(h.writes.length, 1);
});

test("focus, popup, Caps Lock, profile, MIDI permission and scope changes prevent deferred writes", () => {
    for (const change of [
        { eligible: false }, { active: false }, { scope: "view-b:score-1" }, { capsLock: false },
        { midiOptIn: false }, { midiInputEnabled: false }, { finaleProfile: false }, { windows: false }
    ]) {
        const h = harness();
        h.key("5");
        h.midi(60);
        Object.assign(h.context, change);
        h.tick(35);
        Object.assign(h.context, {
            eligible: true, active: true, scope: "view-a:score-1", capsLock: true,
            midiOptIn: true, midiInputEnabled: true, finaleProfile: true, windows: true
        });
        assert.deepEqual(h.writes, []);
        assert.equal(h.midi(60), false);
    }
});

test("target changes, insertion mode, other keys and port changes drop only the in-flight batch", () => {
    for (const interrupt of [
        h => { h.context.entryToken = "entry-2"; }, h => { h.context.insertionMode = true; },
        h => assert.equal(h.key("F", { ctrl: true }), false), h => h.session.onInputReset("port-change"),
        h => h.session.onInputReset("pointer"), h => h.session.onInputReset("entry-moved")
    ]) {
        const h = harness();
        h.key("5");
        h.midi(60);
        const oldCallback = [...h.timers.values()][0].callback;
        interrupt(h);
        h.tick(35);
        h.context.insertionMode = false;
        assert.deepEqual(h.writes, []);
        assert.equal(h.midi(61), true);
        oldCallback(); // A cancelled queue event from the previous batch is harmless.
        h.tick(35);
        assert.equal(h.writes.length, 1);
        assert.equal(h.writes[0].entryToken, h.context.entryToken);
        assert.equal(h.writes[0].notes[0].pitch, 61);
    }
});

test("all notes off cancels the batch; rejecting an occupied or stale entry does not retry or fall back", () => {
    const h = harness();
    h.key("5");
    h.midi(60);
    assert.equal(h.session.onMidi({ kind: "control-change", channel: 0, controller: 123 }), true);
    h.tick(35);
    assert.deepEqual(h.writes, []);
    h.refuseWrites();
    assert.equal(h.midi(62), true);
    h.tick(350);
    assert.equal(h.writes.length, 1);
});

test("unrelated shortcuts, invalid MIDI and disabled or closed sessions never own native events", () => {
    const h = harness();
    assert.equal(h.key("5", { alt: true }), false);
    assert.equal(h.key("5", { altGraph: true, ctrl: true }), false);
    assert.equal(h.key("5", { meta: true }), false);
    assert.equal(h.key("A", { ctrl: true }), false);
    assert.equal(h.key("5", { phase: "up" }), false);
    assert.equal(h.midi(60), false);
    h.key("5");
    for (const [pitch, velocity, channel] of [[-1, 50, 0], [60, 128, 0], [60, 50, 16], [1.5, 50, 0]]) {
        assert.equal(h.midi(pitch, velocity, channel), false);
    }
    h.midi(60);
    h.session.onInputReset("focus-lost");
    h.tick(35);
    assert.equal(h.midi(61), false);
    h.key("5");
    h.midi(62);
    h.session.close();
    h.tick(35);
    assert.equal(h.key("5"), false);
    assert.equal(h.midi(63), false);
    assert.deepEqual(h.writes, []);
});

test("an unavailable host timer leaves MIDI native and creates no stale pending batch", () => {
    const h = harness({ forceTimerRefusal: true });
    assert.equal(h.key("5"), true);
    assert.equal(h.midi(60), false);
    assert.equal(h.timers.size, 0);
    h.tick(35);
    assert.deepEqual(h.writes, []);
    h.context.forceTimerRefusal = false;
    assert.equal(h.midi(61), true);
    h.tick(35);
    assert.deepEqual(h.writes[0].notes, [{ pitch: 61, velocity: 70 }]);
});
