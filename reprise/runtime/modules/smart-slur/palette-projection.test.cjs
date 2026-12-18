// SPDX-License-Identifier: GPL-3.0-only
const { strict: assert } = require("node:assert")
const { readFileSync } = require("node:fs")
const { test } = require("node:test")
const vm = require("node:vm")
const ctx = vm.createContext({})
vm.runInContext(readFileSync(__dirname + "/catalog.js", "utf8"), ctx)
const groups = JSON.parse(JSON.stringify(ctx.paletteGroups()))
const byKey = Object.fromEntries(groups.map(group => [group.key, group]))
test("default and master placements are palette-specific and cover every supported shape", () => {
    assert.deepEqual(groups.map(group => group.key), ["tempo","pitch","dynamics","articulations","text","piano","repeats","ornaments","phrasing","guitar","lines"])
    for (const group of groups) {
        const ids = [...group.primary, ...group.extra]
        assert.equal(new Set(ids).size, ids.length)
        for (const id of ids) assert.equal(ctx.supported(id), true)
    }
    assert.deepEqual([...new Set(groups.flatMap(group => [...group.primary, ...group.extra]))].sort(), [...ctx.all()].sort())
    assert.equal(byKey.piano.primary.includes("pedal-end-angle"), true)
    assert.equal(byKey.lines.extra.includes("pedal-end-angle"), true)
    assert.equal(byKey.pitch.primary.includes("fifteenth-below"), true)
    assert.equal(byKey.lines.extra.includes("fifteenth-below"), true)
    assert.equal(byKey.repeats.primary.length, 0)
    assert.deepEqual(byKey.dynamics.primary, ["crescendo-line","diminuendo-line","crescendo","diminuendo"])
    assert.deepEqual(byKey.tempo.primary, ["accelerando","allargando","rallentando","ritardando"])
})
test("old pilot groups migrate deterministically, deduplicating aliases and ignoring unknowns", () => {
    const saved = {0:"dynamics",1:"lines",2:"pedals",3:"octave",4:"articulations",5:"bad",length:6}
    assert.deepEqual([...ctx.visiblePaletteKeys(saved)], ["dynamics","lines","piano","guitar","pitch","articulations"])
    assert.deepEqual([...ctx.visiblePaletteKeys({length:256})], [])
})
