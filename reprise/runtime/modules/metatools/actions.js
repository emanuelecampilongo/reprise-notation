// SPDX-License-Identifier: GPL-3.0-only
function articulations() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggle("articulations.js");
}
function selectArticulationTool() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.arm("articulations.js", "");
}
function selectExpressionTool() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.arm("expressions.js", "");
}
function chooseArticulations() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.openSelectedMarkEditor("ArticulationsPicker.qml", "Articulations");
}
function expressions() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggle("expressions.js");
}
function configure() {
    const tools = require("MuseApi.NotationGestures");
    if (tools && !(typeof tools.openConfiguredPreferences === "function" && tools.openConfiguredPreferences()))
        tools.openEditor("PreferencesSection.qml", "Configure Metatools");
}

function auditionOnset() {
    const tools = require("MuseApi.NotationGestures");
    if (tools && !tools.openSelectedStaffEditor("Audition.qml", "Audition onset"))
        api.interactive.info("Audition onset", "Select one note or rest before opening the audition.");
}

function playFromPoint() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggle("play-from-point.js", "all");
}
function playStaffFromPoint() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggle("play-from-point.js", "staff");
}

function scrubAllStaves() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggle("scrub-audition.js", "all");
}
function scrubOneStaff() {
    const tools = require("MuseApi.NotationGestures");
    if (tools) tools.toggle("scrub-audition.js", "staff");
}

function chooseExpressions() {
    const tools = require("MuseApi.NotationGestures");
    if (tools && !tools.openSelectedAnnotationEditor("ExpressionsPicker.qml", "Expressions"))
        api.interactive.info("Expressions", "Select notes, rests or measures to add an expression, or select a tempo to edit it.");
}
