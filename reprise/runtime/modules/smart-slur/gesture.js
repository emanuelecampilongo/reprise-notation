// SPDX-License-Identifier: GPL-3.0-only
const dragThreshold = 4;
let startX = 0;
let startY = 0;
let dragged = false;

function begin(host, x, y) {
    startX = x;
    startY = y;
    dragged = false;
    return host.captureStart(x, y);
}

function move(host, x, y) {
    if (!dragged) {
        dragged = Math.abs(x - startX) + Math.abs(y - startY) >= dragThreshold;
    }
    if (dragged) {
        host.showSlurPreview(x, y);
    }
}

function finish(host, x, y) {
    host.clearPreview();
    if (dragged) {
        host.commitSlur(x, y);
    }
    dragged = false;
}

exports = { begin, move, finish };
