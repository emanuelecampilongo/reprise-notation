// SPDX-License-Identifier: GPL-3.0-only
import QtTest
import "../score-shortcuts.js" as ScoreShortcuts

TestCase {
    name: "RepriseScoreShortcutMap"

    function test_contextsAliasesAndConflicts() {
        compare(ScoreShortcuts.resolveShortcut({}, "\u00f9", "score"), "beamToggle")
        compare(ScoreShortcuts.resolveShortcut({}, "B", "speedy"), "beamToggle")
        compare(ScoreShortcuts.resolveShortcut({}, "B", "score"), "")
        compare(ScoreShortcuts.resolveShortcut({}, "/", "speedy"), "beamToggle")
        compare(ScoreShortcuts.resolveShortcut({}, "/", "score"), "")
        compare(ScoreShortcuts.resolveShortcut({}, "Num+/", "speedy"), "")
        compare(ScoreShortcuts.resolveShortcut({}, "Shift+/", "speedy"), "")
        compare(ScoreShortcuts.resolveShortcut({}, "Num+*", "speedy"), "accidentalVisibility")
        compare(ScoreShortcuts.resolveShortcut({}, "Num+*", "score"), "")
        compare(ScoreShortcuts.resolveShortcut({}, "Shift+M", "speedy"), "beamFlatten")
        compare(ScoreShortcuts.resolveShortcut({}, "Shift+M", "score"), "")
        compare(ScoreShortcuts.duplicateAssignment({}, "flipTie", "Shift+M"), "beamFlatten")
        compare(ScoreShortcuts.resolveShortcut({}, "Ctrl+=", "speedy"), "backwardTie")
        compare(ScoreShortcuts.resolveShortcut({}, "Ctrl+=", "score"), "")
        compare(ScoreShortcuts.duplicateAssignment({}, "accidentalParentheses", "Ctrl+Num+/"), "backwardTie")
        compare(ScoreShortcuts.duplicateAssignment({}, "beamFlatten", "Shift+B"), "beamAutomatic")
        verify(ScoreShortcuts.isReserved("Ctrl+Shift+Space"))
    }
    function test_defaultCustomAndOff() {
        compare(ScoreShortcuts.defaultShortcut("accidentalParentheses"), "P")
        compare(ScoreShortcuts.assignedShortcut({}, "accidentalParentheses"), "P")
        compare(ScoreShortcuts.assignedShortcut({scoreShortcuts: {accidentalParentheses: "Ctrl+J"}}, "accidentalParentheses"), "Ctrl+J")
        compare(ScoreShortcuts.assignedShortcut({scoreShortcuts: {accidentalParentheses: ""}}, "accidentalParentheses"), "")
    }
}
