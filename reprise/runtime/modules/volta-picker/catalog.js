// SPDX-License-Identifier: GPL-3.0-only
// Only the navigation presets supported by the held-key workflow.
const metatools = Object.freeze({
    "1":["jump","dc-fine"], "2":["jump","dc-coda"],
    "3":["jump","ds-fine"], "4":["jump","ds-coda"],
    F:["marker","fine"], C:["marker","codab"], S:["marker","segno"]
});
function assigned(key) {
    return Object.prototype.hasOwnProperty.call(metatools, key) ? metatools[key] : null;
}
function shortcutFor(kind, id) {
    return Object.keys(metatools).filter(key => metatools[key][0] === kind && metatools[key][1] === id).join("/");
}
if (typeof exports !== "undefined") exports = {assigned, shortcutFor};
