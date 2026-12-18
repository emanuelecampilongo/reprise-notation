// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const scope = { exports: {} };
vm.runInNewContext(fs.readFileSync(path.join(__dirname, "catalog.js"), "utf8"), scope);
const catalog = scope.exports;
const array = values => Array.from(values);

test("favorite movement is bounded, non-mutating and never changes membership", () => {
    const initial = ["slur", "trill", "crescendo"];
    assert.deepEqual(array(catalog.moveFavorite(initial, "trill", -1)), ["trill", "slur", "crescendo"]);
    assert.deepEqual(array(catalog.moveFavorite(initial, "trill", 1)), ["slur", "crescendo", "trill"]);
    assert.deepEqual(initial, ["slur", "trill", "crescendo"]);
    for (const [id, delta] of [["slur", -1], ["crescendo", 1], ["fifteenth-below", -1], ["trill", 2], ["trill", "1"]])
        assert.deepEqual(array(catalog.moveFavorite(initial, id, delta)), initial);
    assert.deepEqual(array(catalog.moveFavorite(["unknown", "slur", "slur", "trill"], "trill", -1)), ["trill", "slur"]);
    assert.deepEqual(array(catalog.moveFavorite([], "slur", 1)), []);
    assert.deepEqual(array(catalog.other(initial)), array(catalog.other(catalog.moveFavorite(initial, "trill", 1))));
});

test("drop moves only between favorites without changing source membership", () => {
    const initial = ["slur", "trill", "crescendo"];
    assert.deepEqual(array(catalog.placeFavorite(initial, "slur", "crescendo")), ["trill", "crescendo", "slur"]);
    assert.deepEqual(array(catalog.placeFavorite(initial, "crescendo", "slur")), ["crescendo", "slur", "trill"]);
    assert.deepEqual(array(catalog.placeFavorite(initial, "slur", "fifteenth-below")), initial);
    assert.deepEqual(array(catalog.placeFavorite(initial, "fifteenth-below", "slur")), initial);
    assert.deepEqual(array(catalog.placeFavorite(initial, "slur", "slur")), initial);
    assert.deepEqual(initial, ["slur", "trill", "crescendo"]);
});

test("every supported shape maps to a unique stock palette key, never a project element", () => {
    const ids = array(catalog.all());
    const requests = ids.map(id => array(catalog.stockRequest(id)));
    assert(requests.every(args => args.length === 2 && args.every(x => typeof x === "string" && x.length > 0)));
    assert.equal(new Set(requests.map(args => args.join("/"))).size, ids.length);
    assert.deepEqual(array(catalog.stockRequest("wavy-glissando")), ["arpeggios-glissandos", "glissando:1"]);
    assert.deepEqual(array(catalog.stockRequest("pedal-end-angle")), ["lines", "pedal:90:45:line"]);
    assert.deepEqual(array(catalog.stockRequest("toString")), []);
    assert.deepEqual(array(catalog.stockRequest("__proto__")), []);
});
