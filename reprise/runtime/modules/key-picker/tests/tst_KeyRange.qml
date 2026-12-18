// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as KeyPicker

Item {
    width: 480
    height: 395
    QtObject {
        id: port
        property int count: 2
        property bool available: true
        property var calls: []
        property string status: "applied"
        function stockPaletteIcon(palette, id, appearance) {
            if (palette !== "key-signatures") return ({})
            const names = { "2": "Re maggiore / Si minore", "0": "Do maggiore / La minore", "atonal": "Aperta / Atonale" }
            return { name: names[id] || "" }
        }
        function changeSelectedAtonalKey() { return "applied" }
        function keyMeasureCount() { return count }
        function canTransposeSelectedKey() { return available }
        function changeSelectedConcertKey(fifths, transpose) {
            calls.push([fifths, transpose])
            return status
        }
    }
    KeyPicker.Picker { id: picker; anchors.fill: parent; scoreEdits: port; storage: ({}); languageTag: "it_IT" }
    SignalSpy { id: done; target: picker; signalName: "finished" }

    TestCase {
        name: "BoundedKeyPicker"
        when: windowShown
        function init() {
            port.count = 2
            port.available = true
            port.calls = []
            port.status = "applied"
            picker.selected = 14
            picker.status = ""
            findChild(picker, "keyTranspose").checked = false
            done.clear()
        }

        function test_explanationIsVisibleBeforeEnablingSingleMeasureTranspose() {
            port.count = 1
            compare(picker.implicitHeight, 344)
            const option = findChild(picker, "keyTranspose")
            const explanation = findChild(picker, "keyTransposeExplanation")
            verify(option.enabled && !option.checked && explanation.visible)
            verify(explanation.text.includes("prossimo cambio di tonalità"))
            option.forceActiveFocus()
            keyClick(Qt.Key_Space)
            verify(option.checked && explanation.visible)
            keyClick(Qt.Key_Space)
            verify(!option.checked && explanation.visible)
        }

        function test_rangeTranspositionIsOptIn() {
            const option = findChild(picker, "keyTranspose")
            const apply = findChild(picker, "keyApply")
            const cancel = findChild(picker, "keyCancel")
            const target = findChild(picker, "keyFifths_2")
            compare(picker.bundleDialogTitle, "Cambia tonalità")
            compare(target.text, "Re maggiore / Si minore")
            compare(findChild(picker, "keyFifths_0").text, "Do maggiore / La minore")
            compare(findChild(picker, "keyAtonal").text, "Aperta / Atonale")
            verify(option.visible && option.enabled && !option.checked)
            verify(findChild(picker, "keyTransposeExplanation").visible)
            tryVerify(() => target.visible && target.enabled && target.width > 0 && target.height > 0)
            waitForRendering(picker)
            mouseClick(target, target.width / 2, target.height / 2)
            tryCompare(picker, "selected", picker.choices.indexOf(2))
            mouseClick(cancel, cancel.width / 2, cancel.height - 2)
            compare(done.signalArguments[0][0], false)
            compare(port.calls.length, 0)
            done.clear()

            port.status = "boundary-tie"
            option.forceActiveFocus()
            keyClick(Qt.Key_Space)
            verify(option.checked)
            verify(findChild(picker, "keyTransposeExplanation").visible)
            mouseClick(apply, apply.width / 2, apply.height - 2)
            compare(port.calls[0], [2, true])
            compare(done.count, 0)
            tryVerify(() => findChild(picker, "keyFailure").text.includes("legatura"))
            port.available = false
            verify(!option.enabled)
            port.status = "applied"
            waitForRendering(picker)
            mouseClick(apply, apply.width / 2, apply.height - 2)
            compare(port.calls[1], [2, false])
            compare(done.signalArguments[0][0], true)
        }
    }
}
