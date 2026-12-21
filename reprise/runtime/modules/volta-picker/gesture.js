// SPDX-License-Identifier: GPL-3.0-only
let press = null;
let remembered = false;
let held = "";
// Validated native equivalents only: no arbitrary playback destination.
const metatools = Object.freeze({
    "1":["jump","dc-fine"], "2":["jump","dc-coda"],
    "3":["jump","ds-fine"], "4":["jump","ds-coda"],
    F:["marker","fine"], C:["marker","codab"], S:["marker","segno"]
});
function assigned(key) {
    return Object.prototype.hasOwnProperty.call(metatools, key) ? metatools[key] : null;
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
function begin(host, x, y, doublePress) {
    press = null;
    const navigation = assigned(held);
    if (navigation && typeof host.capturedMeasureEdits === "function") {
        remembered = false;
        if (!host.captureStaffMeasureRhythm(x, y)) return false;
        press = {x, y, navigation, key: held};
        return true;
    }
    if (!doublePress) {
        remembered = host.rememberSelectedMeasureIntervalAt(x, y);
        return false;
    }
    const rhythm = host.captureStaffMeasureRhythm(x, y);
    const ending = !rhythm && host.hasSelectedRepeatEnding();
    press = rhythm || ending ? {x, y, ending} : null;
    return !!press;
}
function move(host, x, y) {
    if (press && Math.abs(press.x - x) + Math.abs(press.y - y) >= host.platformDragDistance())
        press = null;
}
function finish(host, x, y) {
    move(host, x, y);
    const target = press;
    const wasRemembered = remembered;
    press = null;
    remembered = false;
    if (!target) return undefined;
    if (target.navigation) {
        if (target.key !== held) return undefined;
        // Repeat placements are measure-local. Unlike the picker, an explicit
        // MetaTool click never targets a remembered selection on another bar.
        const edit = host.capturedMeasureEdits(false);
        if (!edit) return undefined;
        const [kind, preset] = target.navigation;
        if (edit.navigationMarkAvailability(kind, preset) === "available")
            edit.insertSelectedNavigationMark(kind, preset);
        return undefined;
    }
    const selected = target.ending ? host.hasSelectedRepeatEnding()
                     : wasRemembered ? host.selectRememberedMeasureInterval() : host.selectCapturedRhythm();
    return selected ? "edit-selection" : undefined;
}
function inputReset() { press = null; remembered = false; held = ""; }
exports = {begin, move, finish, inputReset, key};
