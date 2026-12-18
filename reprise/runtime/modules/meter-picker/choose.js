// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools || !tools.openSelectedMeasureEditor("Picker.qml", "Change time signature")) {
        api.interactive.info("Change time signature", "Select one note or rest, or an interval of at least two complete measures without linked parts, then reopen Time signature.");
    }
}
