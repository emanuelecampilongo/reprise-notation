// SPDX-License-Identifier: GPL-3.0-only
function main() {
    const tools = require("MuseApi.RepriseTools");
    if (tools && tools.toggle("gesture.js")) {
        api.log.info("Smart Slur on. Drag from one note to a later note.");
    }
}
