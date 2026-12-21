// SPDX-License-Identifier: GPL-3.0-only
// Return to the default interaction mode using the host's native Escape semantics.
function main() {
    const engraving = api.engraving;
    if (!engraving || typeof engraving.cmd !== "function") return;
    const tools = require("MuseApi.NotationGestures");
    if (tools && typeof tools.releaseOwnTool === "function") tools.releaseOwnTool();
    // Native Escape leaves note entry or direct text/grip editing before
    // clearing selection. Bound the sequence; none of these writes the score.
    for (let i = 0; i < 3; ++i) engraving.cmd("escape");
}
