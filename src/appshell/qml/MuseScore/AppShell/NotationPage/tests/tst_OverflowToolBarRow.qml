// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQml.Models
import QtTest
import ".." as Shell

Item {
    id: screen
    width: 1400
    height: 100

    property real viewportWidth: 1166
    // Measured control widths are supplied by the production neighboring
    // docks; this fixture intentionally leaves space for every native dock
    // independently of the extension model or its labels.
    readonly property int reservedWidth: 123 + 435 + 274 + 78 + 48
    property var commands: []
    property string invoked: ""

    Component {
        id: fixture
        Item {
            width: screen.viewportWidth
            height: 36
            readonly property alias toolbar: row
            readonly property alias undo: undoIndicator
            Item {
                id: undoIndicator
                width: 78
                anchors.right: parent.right
            }
            Shell.OverflowToolBarRow {
                id: row
                anchors.right: undoIndicator.left
                availableWidth: Math.max(overflowButtonWidth, screen.viewportWidth - screen.reservedWidth)
                actions: screen.commands
                actionComponent: Component {
                    Button {
                        objectName: "action_" + parent.actionData.id
                        implicitWidth: parent.actionData.width
                        text: parent.actionData.title
                        enabled: parent.actionData.enabled
                        onClicked: screen.invoked = parent.actionData.id
                    }
                }
                overflowComponent: Component {
                    Button {
                        id: more
                        property var hiddenActions: parent.overflowActions
                        property alias popup: popup
                        objectName: "more"
                        text: "More"
                        onClicked: popup.open()
                        Menu {
                            id: popup
                            Instantiator {
                                model: more.hiddenActions
                                onObjectAdded: (index, item) => popup.insertItem(index, item)
                                onObjectRemoved: (index, item) => popup.removeItem(item)
                                delegate: MenuItem {
                                    required property var modelData
                                    objectName: "menu_" + modelData.id
                                    enabled: modelData.enabled
                                    text: modelData.title
                                    onTriggered: screen.invoked = modelData.id
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    TestCase {
        name: "ExtensionToolbarOverflow"
        when: windowShown
        function init() {
            screen.viewportWidth = 1166
            screen.invoked = ""
            screen.commands = [
                {id:"clef",title:"Clef",width:64,enabled:true},
                {id:"meter",title:"Meter",width:75,enabled:true},
                {id:"key",title:"Key",width:65,enabled:true},
                {id:"smart",title:"Smart Shape",width:112,enabled:true},
                {id:"repeat",title:"Repeats",width:98,enabled:false}
            ]
        }
        function test_1166_preserves_native_undo_and_opens_suffix_by_keyboard() {
            const window = createTemporaryObject(fixture, screen)
            tryCompare(window.toolbar, "visibleCount", 2)
            verify(window.toolbar.width <= window.toolbar.availableWidth)
            compare(window.undo.x + window.undo.width, 1166)
            compare(window.toolbar.overflowActions.map(x => x.id).join(","), "key,smart,repeat")
            const more = findChild(window, "more")
            verify(more && more.visible)
            more.forceActiveFocus()
            tryVerify(() => more.activeFocus)
            keyClick(Qt.Key_Space)
            tryVerify(() => more.popup.opened)
            tryCompare(more.popup, "count", 3)
            const item = more.popup.itemAt(1)
            const disabled = more.popup.itemAt(2)
            compare(item.objectName, "menu_smart")
            compare(disabled.objectName, "menu_repeat")
            verify(disabled && !disabled.enabled)
            item.triggered()
            compare(screen.invoked, "smart")
        }
        function test_960_all_fit_the_overflow_only_and_live_changes_repartition() {
            const window = createTemporaryObject(fixture, screen)
            screen.viewportWidth = 960
            tryCompare(window.toolbar, "visibleCount", 0)
            compare(window.toolbar.width, 36)
            compare(window.toolbar.overflowActions.length, 5)
            compare(window.undo.x + window.undo.width, 960)
            screen.viewportWidth = 1500
            tryCompare(window.toolbar, "visibleCount", 5)
            compare(window.toolbar.overflowActions.length, 0)
            screen.commands = screen.commands.slice(0, 3)
            tryCompare(window.toolbar, "visibleCount", 3)
            screen.commands = []
            tryCompare(window.toolbar, "width", 0)
        }
    }
}
