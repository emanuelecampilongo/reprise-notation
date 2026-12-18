// SPDX-License-Identifier: GPL-3.0-only
// Run with QML_XHR_ALLOW_FILE_READ=1 and qmltestrunner -input this file.
// Runs local, checked-in extension files in Qt's interpreter (Node accepts
// syntax and built-ins that the extension interpreter does not).
import QtQuick
import QtTest
import "../../runtime/modules/shared-ui/MeasureMetaPolicy.js" as Meta

TestCase {
    name: "RepriseQtScriptCompatibility"

    function load(path) {
        const base = path.slice(0, path.lastIndexOf("/") + 1);
        const xhr = new XMLHttpRequest();
        xhr.open("GET", Qt.resolvedUrl("../../runtime/modules/" + path), false);
        xhr.send();
        verify(xhr.responseText.length > 0, path + " read");
        const evaluate = new Function("require", "exports", xhr.responseText + "\nreturn exports;");
        return evaluate(relative => load(base + relative.slice(2)), {});
    }

    function test_speedyLoadsAndRetimesRest() {
        const script = load("speed-entry/computer-keyboard.js");
        verify(typeof script.rhythmKey === "function");
        const snapshot = {windows:true, capsLock:false, generation:"current", entryIsRest:true,
                          entryDots:0, entryBaseNumerator:1, entryBaseDenominator:4};
        const edit = script.rhythmKey("press", "4", true, false, false, true, "token", {}, false, snapshot);
        compare(edit.kind, "shorten-entry");
        compare(edit.duration.denominator, 8);
        const stem = script.rhythmKey("press", "L", true, false, false, true, "token", {}, false,
            Object.assign({}, snapshot, {entryStemUp:true}));
        compare(stem.kind, "set-entry-appearance");
        compare(stem.stem, "down");
    }

    function test_speedyMidiModeDotDoesNotNeedMidiNotes() {
        const script = load("speed-entry/computer-keyboard.js");
        const snapshot = {windows:true, heldMidiMode:true, entryIsChord:true, entryDots:0,
                          entryBaseNumerator:1, entryBaseDenominator:4, heldMidiPitches:[]};
        compare(script.rhythmKey("override", ".", true, false, false, true, "", {}, false, snapshot), true);
        const dotted = script.rhythmKey("press", ".", true, false, false, true, "dot", {}, false, snapshot);
        compare(dotted.kind, "lengthen-entry-over-rests");
        compare(dotted.duration.dots, 1);
        snapshot.entryDots = 1;
        const undotted = script.rhythmKey("press", ".", true, false, false, true, "dot", {}, false, snapshot);
        compare(undotted.kind, "shorten-entry");
        compare(undotted.duration.dots, 0);
        compare(script.rhythmKey("press", ".", false, true, false, true, "dot", {}, false, snapshot), false);
    }

    function test_speedyHeldMidiAccidentalsTargetTheWrittenEntry() {
        const script = load("speed-entry/computer-keyboard.js");
        const snapshot = {windows:true, heldMidiMode:true, capsLock:true, entryIsChord:true, heldMidiPitches:[]};
        const issue = (phase,key) => script.rhythmKey(phase,key,true,false,false,true,"note",{},false,snapshot);
        compare(issue("override","S"), true);
        compare(issue("press","S").accidental, "sharp");
        const natural = issue("press","N");
        compare(natural.kind, "set-accidental");
        compare(natural.omitRedundantNatural, true);
        snapshot.entryIsChord = false;
        compare(issue("press","S"),false);
    }

    function test_speedyRestReplacementDoesNotStealPitchRegisterR() {
        const script = load("speed-entry/computer-keyboard.js");
        const snapshot = {windows:true, capsLock:false, generation:"current", entryIsChord:true};
        const rest = script.rhythmKey("press", "R", true, false, false, true, "token", {}, false, snapshot);
        compare(rest.kind, "replace-cursor-chord-with-rest");
        compare(rest.mode, "entire-chord");
        const backspace = script.rhythmKey("press", "Backspace", true, false, false, true, "token", {}, false, snapshot);
        compare(backspace.mode, "singleton-chord");
        snapshot.capsLock = true;
        compare(script.rhythmKey("press", "R", true, false, false, true, "token", {}, false, snapshot), true);
    }

    function test_meterCatalogLoadsAndKeepsGroupedMetersUnassigned() {
        compare(Meta.boundId("meter", "1", {}), "1/4");
        compare(Meta.boundId("meter", "C", {}), "common");
        compare(Meta.boundId("meter", "T", {}), "");
        verify(Meta.options("meter", true).some(x => x.value === "5/8"));
    }
}
