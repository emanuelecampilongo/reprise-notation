// SPDX-License-Identifier: GPL-3.0-only
const {create, profileNoteKey, profileEntryCommand} = require("./finale-pointer-policy.js");
const inputArticulation = require("./sticky-articulation-routing.js");
let host = null;
let release = null;
let deferred = "";
let lastOnset = "";
const policy = create({
    nativePlayback(command) { deferred = command; },
    previewPlayback(x, y) {
        const anchor = host.sampleOnset(x, y);
        return anchor && anchor.onset ? {x, y} : null;
    },
    previewCopy(x, y, action) {
        const accepted = action === "filtered" ? host.previewFilteredRangeCopyAt(x, y) : host.previewRangeCopyAt(x, y);
        return accepted ? {x, y} : null;
    },
    sameDestination(target, x, y) {
        // Copy rechecks the exact destination inside commitRangeCopyAt.
        // Playback uses the still-live onset captured on press.
        return Math.abs(x-target.x) + Math.abs(y-target.y) < host.platformDragDistance();
    },
    copy() { host.commitRangeCopyAt(release.x, release.y); },
    copyDialog(action) {
        host.requestPassageCopyEditor(release.x, release.y, "PassageCopy.qml", "Passage copy", action === "filtered");
    },
    play(target, staffOnly) { host.playFromSampledOnset(staffOnly); },
    scrub(x, y, staffOnly) {
        const anchor = host.sampleOnset(x, y);
        if (!anchor || !anchor.onset) { lastOnset = ""; return; }
        if (staffOnly && !anchor.sameStaff) return;
        if (anchor.onset !== lastOnset) {
            lastOnset = anchor.onset;
            host.auditionSampledOnset(staffOnly, 160);
        }
    }
});

function profileKey(port, input) {
    host = port;
    deferred = "";
    const consume = policy.key(input);
    return {consume, fallback:deferred};
}
function event(port, phase, x, y, doublePress, modifiers) {
    host = port;
    if (phase === "press") lastOnset = "";
    if (phase === "release") release = {x, y};
    const answered = policy.pointer({active:true, phase, x, y, doublePress, modifiers, primary:true,
                                      synthetic:false, dragDistance:port.platformDragDistance()});
    release = null;
    return answered;
}
function begin(port, x, y, doublePress, option, modifiers) {
    return event(port, "press", x, y, doublePress, modifiers);
}
function move(port, x, y, doublePress, option, modifiers) {
    return event(port, "move", x, y, doublePress, modifiers);
}
function finish(port, x, y, doublePress, option, modifiers) {
    return event(port, "release", x, y, doublePress, modifiers);
}
function inputReset() {
    inputArticulation.reset();
    policy.reset();
    host = null;
    release = null;
    lastOnset = "";
    deferred = "";
}
exports = {profileKey, profileNoteKey, profileEntryCommand, begin, move, finish, inputReset,
    profileNativeInputKey:inputArticulation.key, profileNativeInputChoice:inputArticulation.choice};
