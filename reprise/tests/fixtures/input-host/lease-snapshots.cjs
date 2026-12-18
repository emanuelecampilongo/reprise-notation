// SPDX-License-Identifier: GPL-3.0-only
"use strict";

// Reference host seam, not a global event filter. Construct once per view.
function createLeaseSnapshots() {
    let identity = null;
    let generation = 0n;
    let dispatched = null;
    function invalidate() { generation += 1n; dispatched = null; }
    function arm(opaqueScope) {
        if (typeof opaqueScope !== "string" || !opaqueScope) throw new TypeError("scope required");
        invalidate();
        identity = opaqueScope;
    }
    function end() { invalidate(); identity = null; }
    function capture(event, flags, sampleCapsLock) {
        dispatched = null;
        if (!event || !identity || !flags || flags.active !== true || flags.windows !== true
            || flags.finaleProfile !== true || flags.midiMode !== false
            || (event.phase !== "override" && event.phase !== "press")) return null;
        const capturedGeneration = generation;
        const capturedIdentity = identity;
        const capsLock = sampleCapsLock();
        if (capturedGeneration !== generation || capturedIdentity !== identity) return null;
        dispatched = Object.freeze({active:true, windows:true, finaleProfile:true, midiMode:false,
            scope:identity, generation:String(generation), capsLock:capsLock === true,
            token:event.phase === "press" && !event.repeat ? flags.token : undefined});
        return dispatched;
    }
    function closeEvent() { dispatched = null; }
    function current(snapshot) { return dispatched !== null && dispatched === snapshot; }
    return {arm,end,invalidate,capture,closeEvent,current};
}
module.exports = {createLeaseSnapshots};
