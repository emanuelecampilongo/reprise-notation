// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools || !tools.openSelectedMeasureEditor("Picker.qml", "Change clef")) {
        api.interactive.info("Change clef", "Select one note or rest, or at least two complete measures on one staff, then reopen the clef picker.");
    }
}
