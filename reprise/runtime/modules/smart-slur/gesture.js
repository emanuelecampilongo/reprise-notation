// SPDX-License-Identifier: GPL-3.0-only
const catalog = require("./catalog.js");
// Distances below are view pixels, independent of the score zoom.
const snapRadius = 9;
const heldSnapRadius = 14;
let startX = 0;
let startY = 0;
let minimumDrag = 0;
let shape = "";
let snapped = false;
let held = "";
// Only documented slots whose Reprise spans preserve the intended notation.
const metatools = Object.freeze({
    "1":"fifteenth-above", "8":"octave-above", S:"slur", P:"pedal", T:"trill",
    A:"accelerando", R:"ritardando", I:"diminuendo-line", J:"crescendo-line",
    M:"palm-mute", L:"plain-line"
});
function assigned(key) {
    return Object.prototype.hasOwnProperty.call(metatools, key) ? metatools[key] : "";
}
function key(phase, logicalKey, plain, keypad, repeat) {
    if (phase === "release") {
        if (held !== logicalKey) return false;
        if (!repeat) held = "";
        return true;
    }
    if (phase !== "override" && phase !== "press") return false;
    const matches = plain && !keypad && !!assigned(logicalKey);
    if (phase === "press" && !repeat) held = matches ? logicalKey : "";
    return matches;
}
function inputReset() { held = ""; shape = ""; snapped = false; }

function isNoteLine(kind) { return kind === "glissando" || kind === "wavy-glissando"; }

function begin(host, x, y, doublePress, option) {
    shape = "";
    snapped = false;
    // Snapshot the override at the second press. Releasing the key during
    // the drag must not swap the shape; the catalog selection is unchanged.
    const selected = assigned(held) || (option === "catalog" ? catalog.choice(host.storedSettings()) : option);
    if (!doublePress || !catalog.supported(selected)) {
        return false;
    }
    if (!host.captureStart(x, y, snapRadius, !isNoteLine(selected))) {
        return false;
    }
    startX = x;
    startY = y;
    minimumDrag = host.platformDragDistance();
    shape = selected;
    return true;
}

function validTarget(target, kind) {
    return target && target.later === true && target.sameStaff === true
        && (!isNoteLine(kind) || (target.sameTrack === true && target.exactNotes === true));
}

function move(host, x, y) {
    if (!shape) {
        return;
    }
    snapped = validTarget(host.sampleTarget(x, y, snapped ? heldSnapRadius : snapRadius, !isNoteLine(shape)), shape);
    if (snapped || shape === "slur") {
        host.showSpanPreview(shape, x, y, snapped);
    } else {
        host.clearPreview();
    }
}

function finish(host, x, y) {
    host.clearPreview();
    const selectedShape = shape;
    shape = "";
    if (selectedShape && Math.abs(x - startX) + Math.abs(y - startY) >= minimumDrag) {
        const target = host.sampleTarget(x, y, snapped ? heldSnapRadius : snapRadius, !isNoteLine(selectedShape));
        if (validTarget(target, selectedShape)) {
            host.commitSpan(selectedShape);
        }
    }
    snapped = false;
}

exports = { begin, move, finish, key, inputReset };
