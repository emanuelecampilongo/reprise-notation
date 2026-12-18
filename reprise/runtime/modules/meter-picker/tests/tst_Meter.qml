// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Meter

Item {
    width: 470
    height: 320
    QtObject {
        id: port
        property int count: 0
        property int forwardCalls: 0
        property var draft: ({n: 7, d: 4})
        function requestTimeSignature() { return draft }
        function changeMeterFromSelection(n, d, appearance, top, bottom, groups) {
            forwardCalls++
            return changeSelectedMeter(n, d)
        }
        property int measures: 2
        property var requested: []
        property string status: "incomplete"
        function meterMeasureCount() { return measures }
        function changeSelectedMeter(n, d) {
            count++
            requested = [n, d]
            return status
        }
        function changeSelectedMeterWithAppearance(n, d, appearance) {
            count++
            requested = [n, d, appearance]
            return status
        }
    }
    QtObject {
        id: store
        property var saved: ({useSelectedMeasures: false})
        function read() { return {revision: "test", value: saved}; }
        function compareAndSet(revision, value) {
            if (revision !== "test") return false;
            saved = value;
            return true;
        }
    }
    Meter.Picker { id: editor; anchors.fill: parent; scoreEdits: port; storage: store; languageTag: "it_IT" }
    SignalSpy { id: done; target: editor; signalName: "finished" }
    TestCase {
        name: "CustomMeter"
        when: windowShown
        function init() {
            store.saved = {useSelectedMeasures: false}
            editor.readPalette()
            editor.selected = 2
            editor.chosenExtra = null
            port.count = 0
            port.forwardCalls = 0
            editor.moreChoice = -1
            editor.result = ""
            port.measures = 2
            port.requested = []
            port.status = "incomplete"
            done.clear()
        }
        function test_symbolicChoicesKeepAppearanceSeparateFromNumericValues() {
            const common = findChild(editor, "meter_common")
            const cut = findChild(editor, "meter_cut")
            const ok = findChild(editor, "meterApply")
            verify(common && cut && ok)
            compare(common.text, "Tempo comune")
            compare(cut.text, "Tempo tagliato")
            common.clicked()
            const more = findChild(editor, "customMeter")
            const popup = findChild(editor, "meterMorePopup")
            more.clicked(null)
            tryCompare(popup, "isOpened", true)
            compare(editor.appearance, "common")
            more.clicked(null)
            tryCompare(popup, "isOpened", false)
            ok.clicked(null)
            compare(port.requested, [4, 4, "common"])
            cut.clicked()
            ok.clicked(null)
            compare(port.requested, [2, 2, "cut"])
            findChild(editor, "meter_2_2").clicked()
            ok.clicked(null)
            compare(port.requested, [2, 2])
        }
        function test_okAndTransfersOnOneBar() {
            port.measures = 1
            port.status = "applied"
            const rid = "2/4:numeric"
            editor.moveMeter(false, rid, editor.transferToMore)
            verify(!editor.orderedMeters.some(item => editor.meterOrderId(item) === rid))
            verify(editor.orderedExtras.some(item => editor.meterOrderId(item) === rid))
            editor.meterMenuAction("transfer", rid, true)
            verify(editor.orderedMeters.some(item => editor.meterOrderId(item) === rid))
            compare(port.count, 0)
            findChild(editor, "meter_2_4").clicked(null)
            const ok = findChild(editor, "meterApply")
            mouseClick(ok, ok.width / 2, ok.height / 2)
            compare(port.requested, [2, 4])
            compare(port.forwardCalls, 1)
            compare(port.count, 1)
            compare(done.count, 1)
            compare(done.signalArguments[0][0], true)
        }
        function test_useFromMoreAppliesAndFinishesWithoutOk() {
            port.measures = 1
            port.status = "applied"
            const popup = findChild(editor, "meterMorePopup")
            findChild(editor, "customMeter").clicked(null)
            tryCompare(popup, "isOpened", true)
            findChild(editor, "newMeter").clicked(null)
            findChild(editor, "meterExtraUse").clicked(null)
            tryCompare(popup, "isOpened", false)
            compare(port.requested, [7, 4])
            compare(port.forwardCalls, 1)
            compare(port.count, 1)
            compare(done.count, 1)
            compare(done.signalArguments[0][0], true)
        }
        function test_customAndRangeFeedback() {
            compare(editor.measureCount, 2)
            compare(editor.bundleDialogTitle, "Cambia indicazione metrica")
            const custom = findChild(editor, "customMeter")
            const notice = findChild(editor, "meterFailure")
            const ok = findChild(editor, "meterApply")

            compare(custom.text, "Altro")
            const popup = findChild(editor, "meterMorePopup")
            custom.clicked(null)
            tryCompare(popup, "isOpened", true)
            compare(editor.selected, 2)
            custom.clicked(null)
            tryCompare(popup, "isOpened", false)
            compare(editor.selected, 2)
            custom.clicked(null)
            tryCompare(popup, "isOpened", true)
            port.draft = {n: 7, d: 4}
            findChild(editor, "newMeter").clicked(null)
            const tile = findChild(editor, "extraMeter_7_4")
            verify(tile.visible)
            compare(tile.text, "7/4")
            verify(editor.meterMenu("7/4:numeric", true).some(action => action.id === "delete"))
            verify(!editor.meterMenu("2/4:numeric", false).some(action => action.id === "delete"))
            compare(store.saved.pinnedMeters, [{n: 7, d: 4}])
            verify(editor.availableExtras.some(meter => meter.appearance === "cut-bach"))
            verify(editor.availableExtras.some(meter => meter.appearance === "cut-triple"))
            findChild(editor, "meterExtraUse").clicked(null)
            tryCompare(popup, "isOpened", false)
            compare(editor.selected, -1)
            compare(store.saved.pinnedMeters, [{n: 7, d: 4}])
            compare(port.count, 1)
            compare(port.requested, [7, 4])
            compare(port.forwardCalls, 0)
            verify(notice.visible)
            compare(done.count, 0)
            verify(notice.text.includes("non si divide"))
            waitForRendering(editor)
            verify(notice.mapToItem(editor, 0, notice.height).y <= ok.mapToItem(editor, 0, 0).y)
            verify(ok.mapToItem(editor, 0, ok.height).y <= editor.height)
            custom.clicked(null)
            tryCompare(popup, "isOpened", true)
            port.draft = {n: 1, d: 8}
            findChild(editor, "newMeter").clicked(null)
            findChild(editor, "meterExtraAdd").clicked(null)
            verify(popup.isOpened)
            custom.clicked(null)
            tryCompare(popup, "isOpened", false)
            compare(store.saved.pinnedMeters, [{n: 7, d: 4}, {n: 1, d: 8}])
            compare(store.saved.useSelectedMeasures, false)
            port.status = "applied"
            mouseClick(ok, ok.width / 2, ok.height - 2)
            compare(port.requested, [1, 8])
            compare(done.signalArguments[0][0], true)
            editor.deleteCustomMeter("2/4:numeric")
            verify(editor.orderedMeters.some(item => editor.meterOrderId(item) === "2/4:numeric"))
            editor.deleteCustomMeter("7/4:numeric")
            verify(!editor.orderedExtras.some(item => editor.meterOrderId(item) === "7/4:numeric"))
            compare(store.saved.pinnedMeters, [{n: 1, d: 8}])
        }
    }
}
