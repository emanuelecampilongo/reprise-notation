// SPDX-License-Identifier: GPL-3.0-only
let intent = "";
let startX = 0;
let startY = 0;
let minimumDrag = 0;
let dragged = false;

function begin(host, x, y, doublePress, filter) {
    intent = "";
    dragged = false;
    if (doublePress || (filter !== "articulations" && filter !== "dynamics" && filter !== "both")
        || !host.captureStart(x, y, 9, false)) {
        return false;
    }
    startX = x;
    startY = y;
    minimumDrag = host.platformDragDistance();
    intent = filter;
    return true;
}

function move(host, x, y) {
    if (Math.abs(x - startX) + Math.abs(y - startY) >= minimumDrag)
        dragged = true;
}

function finish(host, x, y) {
    move(host, x, y);
    const filter = intent;
    intent = "";
    if (!filter || dragged)
        return;
    if (!host.hasChordAnchor()) {
        host.storeChordAnchor(startX, startY);
        return;
    }
    host.copyMarkingsTo(startX, startY, filter !== "dynamics", filter !== "articulations");
}

exports = { begin, move, finish };
