// SPDX-License-Identifier: GPL-3.0-only
const { strict: assert } = require("node:assert")
const { readFileSync } = require("node:fs")
const { test } = require("node:test")
const vm = require("node:vm")
const ctx = vm.createContext({})
vm.runInContext(readFileSync(__dirname + "/PaletteOrder.js", "utf8"), ctx)
const { mergeOrder, moveOrder, transferPlacement } = ctx
test("moves a batch once in visible source order without touching other grids", () => {
    const orders = {"clef:more": ["C4", "C3"], "other": ["x"]}
    const promoted = transferPlacement(entries, 2, {}, orders, "clef", ["C3", "bad", "C4", "C3"], true, key)
    assert.deepEqual(read(promoted), {overrides: {C4: true, C3: true},
        orders: {"clef:more": [], "clef:primary": ["G", "F", "C4", "C3"], other: ["x"]}})
    const demoted = transferPlacement(entries, 2, promoted.overrides, promoted.orders, "clef", ["C4"], false, key)
    assert.deepEqual(read(demoted.overrides), {C3: true})
    assert.equal(transferPlacement(entries, 2, {}, orders, "clef", ["G"], true, key), null)
})
const read = items => JSON.parse(JSON.stringify(items))
const key = entry => entry.id
const entries = ["G", "F", "C3", "C4"].map(id => ({ id }))
test("preview displaces the same cells that the release will move", () => {
    const preview = (origin, destination, insert) =>
        entries.map((_, index) => ctx.previewIndex(index, origin, destination, insert))
    assert.deepEqual(preview(0, 3, false), [0, 0, 1, 2])
    assert.deepEqual(preview(3, 0, false), [1, 2, 3, 3])
    assert.deepEqual(preview(0, -1, false), [0, 1, 2, 3])
    assert.deepEqual(preview(-1, 1, true), [0, 2, 3, 4])
    const promoted = transferPlacement(entries, 2, {}, {}, "clef", ["C3"], true, key, "F")
    assert.deepEqual(read(promoted.orders["clef:primary"]), ["G", "C3", "F"])
})
test("applies known IDs once and appends newly available stock cells", () => {
    assert.deepEqual(read(mergeOrder(entries, ["C4", "obsolete", "G", "C4", null], key).map(key)),
        ["C4", "G", "F", "C3"])
})
test("moves a semantic ID to the destination without changing the catalog", () => {
    assert.deepEqual(read(moveOrder(entries, "G", "C3", key)), ["F", "C3", "G", "C4"])
    assert.deepEqual(read(moveOrder(entries, "C4", "F", key)), ["G", "C4", "F", "C3"])
    assert.deepEqual(entries.map(key), ["G", "F", "C3", "C4"])
})
test("rejects a same-cell, unknown-cell, or action drop", () => {
    for (const target of ["G", "more", "percussion", ""])
        assert.equal(moveOrder(entries, "G", target, key), null)
})

test("accepts a bounded indexable Qt list without requiring a JavaScript Array", () => {
    const qtList = {0: "C3", 1: "F", length: 2}
    assert.deepEqual(read(mergeOrder(entries, qtList, key).map(key)), ["C3", "F", "G", "C4"])
    assert.deepEqual(read(mergeOrder(entries, {0: "C3", length: 257}, key).map(key)), ["G", "F", "C3", "C4"])
})

test("promotes and demotes only live entries without affecting group or catalog order", () => {
    const split = ctx.splitPlacement(entries, 2, {"C3": true, "G": false, "F": "bad", "obsolete": true}, key)
    assert.deepEqual(read(split.primary.map(key)), ["F","C3"])
    assert.deepEqual(read(split.extra.map(key)), ["G","C4"])
    assert.deepEqual(entries.map(key), ["G","F","C3","C4"])
})
