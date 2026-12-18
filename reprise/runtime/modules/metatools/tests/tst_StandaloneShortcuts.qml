// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Metatools

Item {
    width: 660
    height: 520
    QtObject {
        id: store
        property int writes: 0
        function read() { return { revision: "start", value: { "A:U": "S" } } }
        function compareAndSet() { writes++; return true }
    }
    Metatools.Assignments {
        id: editor
        anchors.fill: parent
        storage: store
    }
    SignalSpy { id: requests; target: editor; signalName: "shortcutsRequested" }

    TestCase {
        name: "MetatoolsStandaloneShortcuts"
        when: windowShown
        function test_onlyGrantedUnmodifiedEditorCanNavigate() {
            const shortcuts = findChild(editor, "metatoolsStandaloneShortcuts")
            const defaults = findChild(editor, "metatoolsRestoreDefaults")
            verify(!shortcuts.visible)
            shortcuts.clicked()
            compare(requests.count, 0)
            editor.shortcutNavigationAvailable = true
            verify(shortcuts.visible)
            verify(shortcuts.enabled)
            shortcuts.forceActiveFocus()
            keyClick(Qt.Key_Space)
            compare(requests.count, 1)
            compare(store.writes, 0)
            defaults.clicked()
            compare(editor.draftChanged, true)
            verify(!shortcuts.enabled)
            shortcuts.clicked()
            compare(requests.count, 1)
            compare(store.writes, 0)
        }
    }
}
