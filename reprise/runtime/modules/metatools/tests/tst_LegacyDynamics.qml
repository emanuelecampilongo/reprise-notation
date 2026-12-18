// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Metatools

Item {
    width: 640
    height: 520
    QtObject {
        id: store
        property int writes: 0
        property var saved: ({ "A:S": "A" })
        function read() { return { revision: "start", value: saved } }
        function compareAndSet(revision, value) {
            if (revision !== "start")
                return false
            saved = value
            writes++
            return true
        }
    }
    Metatools.Assignments {
        id: editor
        anchors.fill: parent
        storage: store
    }
    TestCase {
        name: "MetatoolsLegacyDynamics"
        when: windowShown
        function test_extraChoicesFollowTheExpressionsContext() {
            const expressionsTab = findChild(editor, "metatoolsExpressionsTab")
            const id = "dynamic:sffz"
            verify(!editor.availableMarks.some(mark => mark.key === id))
            expressionsTab.clicked()
            verify(expressionsTab.accentButton)
            verify(editor.availableMarks.some(mark => mark.key === id && mark.label === "sffz"))
            verify(editor.session.assign("E", "U", id))
            editor.refresh()
            verify(editor.visibleRows.some(row => row.key === "U" && row.marking.code === "sffz"))
            compare(store.writes, 0)
            findChild(editor, "metatoolsAccept").clicked()
            compare(store.writes, 1)
            compare(store.saved["E:U"], id)
            compare(store.saved["A:S"], "A")
        }
    }
}
