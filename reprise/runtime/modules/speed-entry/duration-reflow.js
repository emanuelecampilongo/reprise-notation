// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.openSelectedMarkEditor("DurationReflow.qml", "Extend across barlines");
}
