// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const scope = {};
require("node:vm").runInNewContext(require("node:fs").readFileSync(require("node:path").join(__dirname, "gesture.js"), "utf8"), scope);
const gesture = scope.exports;

for (const [mode, flags] of [["both", [true, true]], ["articulations", [true, false]], ["dynamics", [false, true]]]) {
    test(mode + " requires distinct clicks and passes only the selected families", () => {
        let held = false;
        const calls = [];
        const host = {
            captureStart: (x, y, radius, rests) => x !== 0 && radius === 9 && rests === false,
            platformDragDistance: () => 10,
            hasChordAnchor: () => held,
            storeChordAnchor: (x, y) => { held = true; calls.push(["source", x, y]); },
            copyMarkingsTo: (x, y, a, d) => { held = false; calls.push(["copy", x, y, a, d]); }
        };
        assert.equal(gesture.begin(host, 0, 20, false, mode), false);
        assert.equal(gesture.begin(host, 10, 20, true, mode), false);
        assert.equal(gesture.begin(host, 10, 20, false, mode), true);
        gesture.finish(host, 10, 20);
        assert.equal(gesture.begin(host, 40, 20, false, mode), true);
        gesture.finish(host, 80, 20);
        assert.equal(gesture.begin(host, 40, 20, false, mode), true);
        gesture.finish(host, 40, 20);
        assert.deepEqual(calls, [["source", 10, 20], ["copy", 40, 20, ...flags]]);
    });
}


const pointScope = {};
require("node:vm").runInNewContext(require("node:fs").readFileSync(require("node:path").join(__dirname, "range-at-point.js"), "utf8"), pointScope);
test("click-to-copy only commits the previewed simple click; drag, invalid target and reset do not write", () => {
    const tool = pointScope.exports;
    const calls = [];
    const host = {
        previewRangeCopyAt: (x, y) => x > 0 && y > 0,
        platformDragDistance: () => 10,
        commitRangeCopyAt: (x, y) => calls.push([x, y])
    };
    assert.equal(tool.begin(host, 0, 10, false), false);
    assert.equal(tool.begin(host, 60, 10, true), false);
    assert.equal(tool.begin(host, 60, 10, false), true);
    tool.move(host, 80, 10);
    tool.finish(host, 60, 10);
    assert.equal(tool.begin(host, 60, 10, false), true);
    tool.inputReset();
    tool.finish(host, 60, 10);
    assert.equal(tool.begin(host, 60, 10, false), true);
    tool.finish(host, 60, 10);
    tool.finish(host, 60, 10);
    assert.deepEqual(calls, [[60, 10]]);
});
