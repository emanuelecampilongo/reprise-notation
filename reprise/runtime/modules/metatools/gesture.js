// SPDX-License-Identifier: GPL-3.0-only
function create(context) {
    const policy = require("./policy.js");
    const hold = policy.holdSession();
    hold.select(context);
    let chooser = false;
    let x0 = 0;
    let y0 = 0;
    let dragged = false;

    function key(phase, logicalKey, plain, keypad, repeat, host) {
        const value = host.storedSettings();
        return hold.key({ phase, key: logicalKey, plain, keypad, repeat },
                        policy.assignmentOverrides(value));
    }

    function begin(host, x, y, doublePress) {
        chooser = false;
        dragged = false;
        const value = host.storedSettings();
        if (policy.usesAssignedKeys(context, policy.assignmentOverrides(value))) {
            if (hold.pointer({ phase: "press", plain: true, primary: true, x, y }, host)) return true;
        } else {
            hold.clear();
        }
        if (!doublePress || !host.captureStart(x, y, 7, context === "E")) return false;
        x0 = x;
        y0 = y;
        chooser = true;
        return true;
    }

    function inputReset() { hold.clear(); chooser = false; }
    function move(host, x, y) {
        if (chooser && Math.abs(x - x0) + Math.abs(y - y0) >= host.platformDragDistance()) dragged = true;
    }
    function finish(host, x, y) {
        move(host, x, y);
        const open = chooser && !dragged;
        chooser = false;
        return open ? (context === "A" ? "articulation-picker" : "expression-picker") : undefined;
    }
    return { key, begin, move, finish, inputReset };
}
exports = { create };
