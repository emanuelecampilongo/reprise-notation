// SPDX-License-Identifier: GPL-3.0-only
const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const read = file => fs.readFileSync(path.resolve(__dirname, "../..", file), "utf8");
const scene = "src/notationscene/qml/MuseScore/NotationScene/";
const view = read(scene + "abstractnotationpaintview.cpp");
const bridge = read("reprise/bridge/reprisebridgemodule.cpp");

test("polish replaces the view snapshot and paint never consults the input hook", () => {
    const paint = view.slice(view.indexOf("void AbstractNotationPaintView::paint("), view.indexOf("void AbstractNotationPaintView::onNotationSetup"));
    assert.match(view, /polish\(\);\s*update\(updateRect\)/);
    assert.match(view, /updatePolish\(\)[\s\S]*m_presentation = \{\};[\s\S]*NoteInputPresentation::capture[\s\S]*m_presentation = std::move/);
    assert.match(paint, /frame.input.headOnly[\s\S]*paintView[\s\S]*paintOverlay\(painter, frame.input\)[\s\S]*m_noteInputCursor->paint/);
    assert.doesNotMatch(paint, /m_inputHook|uiConfiguration|notationSelection|QJS/);
    const cursor = read(scene + "noteinputcursor.cpp").split("bool NoteInputCursor::paintOverlay")[1].split("void NoteInputCursor::paint(")[0];
    assert.match(cursor, /presentation.marks.empty[\s\S]*fillRect/);
    assert.doesNotMatch(cursor, /hook|currentNoteInput|QJS/);
});

test("both custom cursor names use the same validated overlay and native remains the default", () => {
    assert.match(bridge, /customInputOverlay = cursorPresentation == QStringLiteral\("plugin-overlay"\) \|\| cursorPresentation == QStringLiteral\("measure-frame"\)/);
    assert.match(bridge, /cursorPresentation != QStringLiteral\("native"\) && !customInputOverlay/);
    assert.match(bridge, /tool && m_state->customInputOverlay \? tool->renderInputOverlay/);
});

test("span and rectangle paint consume GUI-mapped endpoints after a view transform", () => {
    const source = read("reprise/bridge/scriptedpointertool.cpp");
    const span = source.slice(source.indexOf("class SpanPreview final"), source.indexOf("GestureHost::GestureHost"));
    const paint = span.slice(span.indexOf("void paint("), span.indexOf("private:"));
    assert.match(span, /matrixChanged[\s\S]*refreshGeometry/);
    assert.match(paint, /m_viewStart[\s\S]*m_viewEnd/);
    assert.doesNotMatch(paint, /m_view\.|width\(\)|QJS/);
});
