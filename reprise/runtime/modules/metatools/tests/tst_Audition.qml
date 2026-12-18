// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Tools

Item {
    width: 520
    height: 300
    QtObject {
        id: port
        property int count: 0
        property var request: []
        property bool available: true
        function auditionSelectedOnset(staffOnly, ms) {
            request = [staffOnly, ms]
            count++
            return available
        }
    }
    Tools.Audition { id: editor; anchors.fill: parent; scoreEdits: port; storage: ({}); languageTag: "it_IT" }
    TestCase {
        name: "AuditionOnset"
        when: windowShown
        function test_usesBoundedAuditionWithoutStartingOnOpen() {
            const single = findChild(editor, "auditionSelectedStaff")
            const all = findChild(editor, "auditionVisibleStaves")
            compare(port.count, 0)
            compare(editor.bundleDialogTitle, "Ascolta l’attacco")
            compare(single.text, "Rigo selezionato")
            mouseClick(single)
            compare(port.request, [true, 160])
            verify(editor.played)
            port.available = false
            mouseClick(all)
            compare(port.request, [false, 160])
            verify(editor.attempted && !editor.played)
        }
    }
}
