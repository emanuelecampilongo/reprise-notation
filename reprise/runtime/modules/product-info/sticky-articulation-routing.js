// SPDX-License-Identifier: GPL-3.0-only
const {createStickyArticulation} = require("./sticky-articulation-policy.js");
const {assignedKeys, canonical} = require("./score-shortcuts.js");
const meta = require("../metatools/policy.js");

let port = null;
const sticky = createStickyArticulation({
    active: () => port !== null && port.active(),
    acquire: code => port !== null && port.acquire(code),
    release: () => port !== null && port.release(),
    assignment: key => {
        if (!port) return null;
        const overrides = meta.assignmentOverrides(port.settings("metatools"));
        return meta.usesAssignedKeys("A", overrides) ? meta.marking("A", key, overrides) : null;
    },
    openChooser: id => port !== null && port.openChooser(id, "StickyArticulationPicker.qml", "Persistent articulation")
});

function key(host, event) {
    port = host;
    try {
        const keys = assignedKeys(event.settings, "stickyArticulation", "score");
        const isTrigger = keys.some(sequence => canonical(sequence) === canonical(event.sequence));
        return sticky.key({
            eligible: event.noteNameInput && event.regularStaff,
            phase: event.phase, isTrigger, key: event.key, plain: event.plain,
            keypad: event.keypad, repeat: event.repeat
        });
    } finally { port = null; }
}

function choice(host, id, code) {
    port = host;
    try {
        if (code) sticky.acceptChooser(id, code);
        else sticky.cancelChooser(id);
    } finally { port = null; }
}

function reset() { sticky.reset(); }

exports = {key, choice, reset};
