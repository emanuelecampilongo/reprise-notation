// SPDX-License-Identifier: GPL-3.0-only
function selectTool() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools) return;
    if (typeof tools.showInlineTool === "function" && tools.showInlineTool("InlineCatalog.qml", "Smart Shape", "gesture.js", "catalog", true)) return;
    tools.arm("gesture.js", "catalog");
}
function main() {
    const tools = require("MuseApi.NotationGestures");
    if (!tools) return;
    if (typeof tools.showInlineTool === "function" && tools.showInlineTool("InlineCatalog.qml", "Smart Shape", "gesture.js", "catalog", true)) return;
    if (tools.openEditor("Catalog.qml", "Smart Shape")) {
        tools.arm("gesture.js", "catalog");
    }
}
