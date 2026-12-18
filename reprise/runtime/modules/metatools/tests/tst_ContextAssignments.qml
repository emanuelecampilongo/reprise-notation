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
        function read() {
            const overrides = {}
            for (const key of "AESWZQXGJKTOF")
                overrides["A:" + key] = ""
            return { revision: "start", value: overrides }
        }
        function compareAndSet() { writes++; return true }
    }
    Metatools.Assignments {
        id: editor
        anchors.fill: parent
        storage: store
        strings: ({ "No assigned keys in this tool.": "Nessun tasto assegnato per questo strumento." })
    }
    TestCase {
        name: "MetatoolsContextAssignments"
        when: windowShown
        function test_emptyContextCanAssignWithoutChangingOtherContext() {
            const expressionsTab = findChild(editor, "metatoolsExpressionsTab")
            const articulationsTab = findChild(editor, "metatoolsArticulationsTab")
            const empty = findChild(editor, "metatoolsNoAssignedKeys")
            const assign = findChild(editor, "metatoolsAssignFreeKey")
            compare(editor.context, "A")
            tryCompare(empty, "visible", true)
            compare(empty.text, "Nessun tasto assegnato per questo strumento.")
            assign.clicked()
            verify(editor.editing)
            compare(editor.selectedKey, "A")
            expressionsTab.clicked()
            verify(expressionsTab.accentButton)
            compare(editor.context, "E")
            compare(editor.selectedKey, "7")
            verify(!editor.editing)
            tryCompare(empty, "visible", false)
            compare(editor.draft["A:A"], "")
            articulationsTab.clicked()
            verify(articulationsTab.accentButton)
            compare(editor.selectedKey, "")
            tryCompare(empty, "visible", true)
            findChild(editor, "metatoolsCancel").clicked()
            compare(store.writes, 0)
        }
    }
}
