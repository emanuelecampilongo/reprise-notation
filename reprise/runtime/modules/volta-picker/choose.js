// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools) return;
    if (tools.openSelectedRepeatEndingEditor("Picker.qml", "Repeats")) return;
    if (tools.openSelectedWholeMeasureEditor("Picker.qml", "Repeats")) return;
    api.interactive.info("Repeats", "Select one note or rest, a range of complete measures, or an existing repeat ending line.");
}
