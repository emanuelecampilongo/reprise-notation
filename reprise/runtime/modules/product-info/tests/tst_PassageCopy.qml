// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest

Item {
    width: 510
    height: 410
    QtObject {
        id: port
        property bool filtered: true
        property var writes: []
        function markingsOnly() { return filtered }
        function copyLimits() { return { following: 3, below: 1 } }
        function copyFiltered(articulations, dynamics) { writes.push([articulations, dynamics]); return "applied" }
        function copyMultiple(down, count) { writes.push([down, count]); return "applied" }
    }
    Loader {
        id: dialog
        anchors.fill: parent
        function open() {
            setSource("", {})
            setSource(Qt.resolvedUrl("../PassageCopy.qml"), {scoreEdits: port, storage: ({}), languageTag: "en"})
        }
    }
    SignalSpy { id: completion; target: dialog.item; signalName: "finished" }

    TestCase {
        name: "PassageCopyDialog"
        when: windowShown

        function test_filteredDefaults() {
            port.filtered = true
            port.writes = []
            dialog.open()
            verify(dialog.item)
            completion.clear()
            compare(dialog.item.bundleDialogTitle, "Copy selected markings")
            findChild(dialog.item, "confirmTargetCopy").clicked()
            compare(port.writes.length, 1)
            compare(port.writes[0][0], true)
            compare(port.writes[0][1], true)
            compare(completion.count, 1)
        }

        function test_multipleDirectionChangesCapacity() {
            port.filtered = false
            port.writes = []
            dialog.open()
            verify(dialog.item)
            completion.clear()
            compare(dialog.item.capacity, 3)
            findChild(dialog.item, "targetCopyDirection").activated(1, true)
            compare(dialog.item.capacity, 1)
            findChild(dialog.item, "targetCopyCount").valueEdited(15)
            compare(dialog.item.effectiveCopies, 1)
            compare(port.writes.length, 0)
            findChild(dialog.item, "confirmTargetCopy").clicked()
            compare(port.writes.length, 1)
            compare(port.writes[0][0], true)
            compare(port.writes[0][1], 1)
            compare(completion.count, 1)
        }
    }
}
