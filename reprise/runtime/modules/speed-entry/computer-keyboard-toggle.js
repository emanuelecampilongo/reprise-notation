// SPDX-License-Identifier: GPL-3.0-only
function toggleEntry(tools, source, option) {
    if (!tools) return false;
    if (typeof tools.toggleRhythmicToolWithCursor === "function") {
        const preferences = typeof tools.scopedToolPreferences === "function"
            ? tools.scopedToolPreferences("computer-keyboard.js") : null;
        const cursor = preferences?.pitchCursorOverlay === false ? "native" : "plugin-overlay";
        return tools.toggleRhythmicToolWithCursor("computer-keyboard.js", source, option, cursor);
    }
    return tools.toggleRhythmicTool("computer-keyboard.js", source, option);
}
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (toggleEntry(tools, "keyboard", "")) {
        api.log.info("Computer Speed Entry armed: click an eligible note or rest, or press N. Choose a pitch with Caps Lock and a letter, then press 1-8.");
    }
}
function toolbar() {
    const tools = require("MuseApi.NotationGestures");
    if (tools && typeof tools.hasCompatibleMidiInput === "function" && tools.hasCompatibleMidiInput()
        && typeof tools.scopedToolPreferences === "function"
        && tools.scopedToolPreferences("computer-keyboard.js")?.useHeldMidiPitches !== false) {
        heldMidi();
    } else {
        main();
    }
}

function heldMidi() {
    const tools = require("MuseApi.NotationGestures");
    if (toggleEntry(tools, "physical-midi", "held-midi")) {
        api.log.info("MIDI Speed Entry armed: click a note or rest to enter by duration. With Caps Lock off, hold MIDI notes and press a duration. With Caps Lock on, choose a fixed duration and then tap notes.");
    }
}
