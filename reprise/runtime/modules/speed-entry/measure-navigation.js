// SPDX-License-Identifier: GPL-3.0-only
// Bundle policy: previous/next measure without changing staff or voice.
function bracketRequest(phase, key, plain, keypad, repeat, eligible, token, settings, layoutBracket) {
    if (!eligible || keypad || (phase !== "override" && phase !== "press")
        || (key !== "[" && key !== "]")) return false;
    if ((!plain && layoutBracket !== true) || (settings && settings.measureNavigation === false)) return false;
    if (phase === "override" || repeat) return true;
    if (typeof token !== "string" || !token) return false;
    return { token, kind: "measure-move", direction: key === "[" ? "previous" : "next" };
}
// Finale's modified arrows are aliases for bracket navigation while the rhythmic
// tool owns note input. Ctrl+Left moves to the start of the current
// measure; Ctrl+Right is *not* an alias for the next measure.
function cursorArrowRequest(phase, key, plain, keypad, repeat, eligible, token, settings, layoutBracket, snapshot) {
    if (!eligible || keypad || layoutBracket || !snapshot || snapshot.windows !== true
        || snapshot.alternateModifier
        || (phase !== "override" && phase !== "press")) return false;
    let direction;
    let kind = "measure-move";
    if (plain && !snapshot.ctrl && !snapshot.shift && (key === "Left" || key === "Right")) {
        kind = "entry-move";
        direction = key === "Left" ? "previous" : "next";
    } else if (snapshot.navigationOnly || (settings && settings.measureNavigation === false)) {
        return false;
    } else if (!snapshot.ctrl && snapshot.shift && (key === "Left" || key === "Right")) {
        direction = key === "Left" ? "previous" : "next";
    } else if (!snapshot.ctrl && snapshot.shift && (key === "Up" || key === "Down")) {
        kind = "staff-move";
        direction = key === "Up" ? "up" : "down";
    } else if (snapshot.ctrl && !snapshot.shift && key === "Left") {
        direction = "current";
    } else if (!snapshot.ctrl && !snapshot.shift && plain && key === "0" && !snapshot.heldMidiMode) {
        direction = "current"; // Retain Reprise's historical computer-only alias.
    } else {
        return false;
    }
    if (phase === "override" || repeat) return true;
    if (typeof token !== "string" || !token) return false;
    return { token, kind, direction };
}
exports = { bracketRequest, cursorArrowRequest };
