// SPDX-License-Identifier: GPL-3.0-only
let active = false;
let staffOnly = false;
let last = "";

function reset() {
    active = false;
    last = "";
}

function visit(host, x, y) {
    const sample = host.sampleOnset(x, y);
    if (!sample || !sample.onset) {
        if (last) host.stopHeldAudition();
        last = "";
        return false;
    }
    if (staffOnly && !sample.sameStaff) {
        if (last) host.stopHeldAudition();
        last = "";
        return false;
    }
    if (last !== sample.onset) {
        last = sample.onset;
        host.holdSampledOnset(staffOnly);
    }
    // A valid but silent onset is a valid scrub position.
    return true;
}

function begin(host, x, y, doublePress, option) {
    reset();
    if (doublePress || (option !== "all" && option !== "staff")) return false;
    staffOnly = option === "staff";
    active = visit(host, x, y);
    return active;
}

function move(host, x, y) {
    if (active) visit(host, x, y);
}

function finish() { reset(); }
function inputReset() { reset(); }
exports = { begin, move, finish, inputReset };
