// SPDX-License-Identifier: GPL-3.0-only
const {create, createSelectionPointer, profileSelectionActivation, profileNoteKey, profileEntryCommand, profileNoteInputPointer, profileNoteInputPreview, behaviorEnabled, profilePlaybackKeys, profilePlaybackBinding,
    profileSelectionActivationKeys, profileSelectionEntrySequences} = require("./finale-pointer-policy.js");
const inputArticulation = require("./sticky-articulation-routing.js");
let host = null;
let release = null;
let deferred = "";
let lastOnset = "";
const selection = createSelectionPointer();
function portSettings(port) { return typeof port.storedSettings === "function" ? port.storedSettings() : {}; }
const policy = create({
    nativePlayback(command) { deferred = command; },
    previewPlayback(x, y) {
        const anchor = host.sampleOnset(x, y);
        return anchor && anchor.onset ? {x, y} : null;
    },
    previewCopy(x, y, action) {
        const settings = portSettings(host);
        if (!behaviorEnabled(settings, "measureCopyGestures")) return null;
        const accepted = action === "copy"
            ? host.previewNativeAlignedCopyAt(x, y, behaviorEnabled(settings, "partialCtrlClickCopy"), true)
            : action === "filtered" ? host.previewFilteredRangeCopyAt(x, y) : host.previewRangeCopyAt(x, y);
        return accepted ? {x, y} : null;
    },
    sameDestination(target, x, y) {
        // Copy rechecks the exact destination inside commitNativeAlignedCopyAt.
        // Playback uses the still-live onset captured on press.
        return Math.abs(x-target.x) + Math.abs(y-target.y) < host.platformDragDistance();
    },
    copy() { host.commitNativeAlignedCopyAt(release.x, release.y); },
    copyDialog(action) {
        host.requestPassageCopyEditor(release.x, release.y, "PassageCopy.qml", "Passage copy", action === "filtered");
    },
    play(target, staffOnly) { host.playFromSampledOnset(staffOnly); },
    scrub(x, y, staffOnly, isHover) {
        const anchor = host.sampleOnset(x, y);
        if (!anchor || !anchor.onset || (staffOnly && !isHover && !anchor.sameStaff)) {
            stopScrub();
            return;
        }
        const identity = staffOnly ? anchor.onset + ":" + anchor.staff : anchor.onset;
        if (identity !== lastOnset) {
            host.holdSampledOnset(staffOnly);
            lastOnset = identity;
        }
    }
});

function stopScrub() {
    if (lastOnset) host.stopHeldAudition();
    lastOnset = "";
}

function profileKey(port, input) {
    host = port;
    deferred = "";
    const wasTracking = policy.tracksPointer();
    const consume = policy.key(Object.assign({}, input, {settings: portSettings(port)}));
    const trackPointer = policy.tracksPointer();
    if (wasTracking && !trackPointer) stopScrub();
    return {consume, fallback:deferred, trackPointer};
}
function profilePointerPosition(port, input) {
    host = port;
    if (!policy.hover(input)) stopScrub();
}
function event(port, phase, x, y, doublePress, modifiers, noteEntry) {
    host = port;
    if (phase === "press" && !policy.tracksPointer()) lastOnset = "";
    if (phase === "release") release = {x, y};
    const answered = policy.pointer({active:true, phase, x, y, doublePress, modifiers, noteEntry, primary:true,
                                      synthetic:false, dragDistance:port.platformDragDistance()});
    release = null;
    return answered;
}
function begin(port, x, y, doublePress, option, modifiers, noteEntry) {
    return event(port, "press", x, y, doublePress, modifiers, noteEntry)
        || (!noteEntry && selection.begin(port, x, y, doublePress, modifiers));
}
function move(port, x, y, doublePress, option, modifiers, noteEntry) {
    return (!noteEntry && selection.move(port, x, y, modifiers))
        || event(port, "move", x, y, doublePress, modifiers, noteEntry);
}
function finish(port, x, y, doublePress, option, modifiers, noteEntry) {
    return (!noteEntry && selection.finish(port, x, y, modifiers))
        || event(port, "release", x, y, doublePress, modifiers, noteEntry);
}
function inputReset() {
    inputArticulation.reset();
    policy.reset();
    selection.reset();
    host = null;
    release = null;
    lastOnset = "";
    deferred = "";
}
exports = {profileKey, profilePointerPosition, profileSelectionActivation, profileNoteKey, profileEntryCommand, profileNoteInputPointer, profileNoteInputPreview, profilePlaybackKeys, profilePlaybackBinding, profileSelectionActivationKeys,
    profileSelectionEntrySequences, begin, move, finish, inputReset,
    profileNativeInputKey:inputArticulation.key, profileNativeInputChoice:inputArticulation.choice};
