// SPDX-License-Identifier: GPL-3.0-only
const tool = "gesture.js";

function refused() {
    api.interactive.info("Repeats", "This repeat cannot be applied to the selected measures.");
}

function boundaries(startBefore, endAfter, startAfter) {
    const tools = require("MuseApi.NotationGestures");
    if (!tools || !tools.setSelectedMeasureSpanRepeatBoundaries(tool, startBefore, endAfter, startAfter)) refused();
}

function pairedEndings() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools || !tools.insertSelectedPairedRepeatEndings(tool)) refused();
}

function customEnding() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools || !tools.openSelectedWholeMeasureEditor("CustomEnding.qml", "Repeats")) refused();
}

exports = { boundaries, pairedEndings, customEnding };
