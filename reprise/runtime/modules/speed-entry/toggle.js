// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (tools && tools.toggleRhythmicTool("keyboard.js", "keyboard", "")) {
        api.log.info("Keyboard Entry Pilot armed. In ordinary note input: 5 = C4 quarter note, 4 = C major eighth-note chord, R = sixteenth rest.");
    }
}
