// SPDX-License-Identifier: GPL-3.0-only
let position = null;
let drag = false;
let staffOnly = false;

function begin(host, x, y, doublePress, option) {
    position = null;
    drag = false;
    if (doublePress || (option !== "all" && option !== "staff")) return false;
    const onset = host.sampleOnset(x, y);
    if (!onset || !onset.onset) return false;
    position = {x, y};
    staffOnly = option === "staff";
    return true;
}
function move(host, x, y) {
    if (position && Math.abs(x - position.x) + Math.abs(y - position.y) >= host.platformDragDistance()) drag = true;
}
function finish(host, x, y) {
    move(host, x, y);
    if (position && !drag) host.playFromSampledOnset(staffOnly);
    position = null;
}
function inputReset() { position = null; }
exports = {begin, move, finish, inputReset};
