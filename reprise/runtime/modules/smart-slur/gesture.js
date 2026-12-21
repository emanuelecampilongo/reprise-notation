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
let selecting = false;
let selectionDragged = false;
let selectionDeleted = false;
let useMarkMarquee = false;
let shiftGesture = false;
const shapeTypes = ["SlurSegment", "HairpinSegment", "OttavaSegment", "TrillSegment", "LetRingSegment",
    "VibratoSegment", "PalmMuteSegment", "TextLineSegment", "PedalSegment", "GlissandoSegment",
    "GradualTempoChangeSegment"];
// Only documented slots whose Reprise spans preserve the intended notation.
const metatools = Object.freeze({
    "1":"fifteenth-above", "8":"octave-above", S:"slur", P:"pedal", T:"trill",
    A:"accelerando", R:"ritardando", I:"diminuendo-line", J:"crescendo-line",
    M:"palm-mute", L:"plain-line"
});
function assigned(key) {
    return Object.prototype.hasOwnProperty.call(metatools, key) ? metatools[key] : "";
}
function behavior(host, setting) {
    return typeof host.bundlePreferenceEnabled !== "function" || host.bundlePreferenceEnabled("finaleBehaviors." + setting);
}
function filterEnabled(host) { return behavior(host, "filteredMarkSelection"); }
function acceptsModifiedPointer(host, modifier) {
    return modifier === "shift" && behavior(host, "leftRectangleSelection") && filterEnabled(host);
}
function key(phase, logicalKey, plain, keypad, repeat, host) {
    if (host && filterEnabled(host) && typeof host.deleteFilteredSelection === "function" && plain && !keypad
        && ["Delete", "Del"].includes(logicalKey)) {
        if (phase === "press" && !repeat && !shape && (!selecting || selectionDragged) && !selectionDeleted) {
            host.deleteFilteredSelection(shapeTypes);
            selectionDeleted = selecting;
        }
        return true;
    }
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
function inputReset() { held = ""; shape = ""; snapped = selecting = selectionDragged = selectionDeleted = shiftGesture = false; }

function isNoteLine(kind) { return kind === "glissando" || kind === "wavy-glissando"; }

function begin(host, x, y, doublePress, option, modifiers) {
    shape = "";
    snapped = false;
    selecting = selectionDragged = selectionDeleted = useMarkMarquee = false;
    shiftGesture = modifiers === "shift";
    // Shift belongs to selection, even if a Smart Shape MetaTool is held.
    if (shiftGesture && doublePress) return false;
    if (!doublePress && (!held || shiftGesture) && behavior(host, "leftRectangleSelection") && filterEnabled(host)
        && ((typeof host.beginMarkMarquee === "function"
            && (useMarkMarquee = host.beginMarkMarquee(x, y, shapeTypes, shiftGesture)))
            || (typeof host.beginMarkMarquee !== "function" && typeof host.beginElementRectangle === "function"
                && host.beginElementRectangle(x, y, shapeTypes)))) {
        startX = x;
        startY = y;
        minimumDrag = host.platformDragDistance();
        selecting = true;
        return true;
    }
    // The native view owns editing and grips on an existing shape. Do not
    // treat a coincident rhythm as a request to add a second shape there.
    if (doublePress && filterEnabled(host) && typeof host.hitMarkExactly === "function"
        && host.hitMarkExactly(x, y, shapeTypes)) return false;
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
    if (selecting) {
        selectionDragged = selectionDragged || Math.abs(x - startX) + Math.abs(y - startY) >= minimumDrag;
        if (selectionDragged && !selectionDeleted) host.previewElementRectangle(x, y);
        return;
    }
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
    if (selecting) {
        selectionDragged = selectionDragged || Math.abs(x - startX) + Math.abs(y - startY) >= minimumDrag;
        selecting = false;
        if (selectionDeleted) return undefined;
        if (selectionDragged) {
            if (useMarkMarquee) host.selectMarkMarquee(x, y, false, false, false);
            else host.selectElementRectangle(x, y);
            return undefined;
        }
        if (useMarkMarquee) return host.selectMarkMarqueeClick(x, y, shiftGesture) ? true : undefined;
        return typeof host.selectFilteredMeasureAt === "function"
            && host.selectFilteredMeasureAt(x, y, shapeTypes) ? true : undefined;
    }
    host.clearPreview();
    const selectedShape = shape;
    shape = "";
    if (selectedShape && Math.abs(x - startX) + Math.abs(y - startY) >= minimumDrag) {
        const target = host.sampleTarget(x, y, snapped ? heldSnapRadius : snapRadius, !isNoteLine(selectedShape));
        if (validTarget(target, selectedShape)) host.commitSpan(selectedShape);
    } else if (selectedShape === "slur" && behavior(host, "slurDoubleClickNextEntry")
        && typeof host.commitSpanToNextEntry === "function") {
        host.commitSpanToNextEntry(selectedShape, false);
    }
    snapped = false;
}

exports = { begin, move, finish, key, inputReset, acceptsModifiedPointer };
