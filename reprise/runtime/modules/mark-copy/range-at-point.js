// SPDX-License-Identifier: GPL-3.0-only
let origin = null;
let dragged = false;
function begin(host, x, y, doublePress) {
    origin = null;
    dragged = false;
    if (doublePress || !host.previewRangeCopyAt(x, y)) return false;
    origin = {x, y};
    return true;
}
function move(host, x, y) {
    if (origin && Math.abs(x - origin.x) + Math.abs(y - origin.y) >= host.platformDragDistance()) dragged = true;
}
function finish(host, x, y) {
    move(host, x, y);
    if (origin && !dragged) host.commitRangeCopyAt(x, y);
    origin = null;
}
function inputReset() { origin = null; }
exports = {begin, move, finish, inputReset};
