// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as Native

Rectangle {
    id: root
    property bool italian: false
    property bool editable: true
    property var rows: []
    property string rowPrefix: "preferenceRow_"
    property string selectedKey: ""
    signal selected(string token)
    signal editRequested(string token)
    signal actionRequested(string action, string token)
    readonly property real keyWidth: Math.min(140, width * 0.26)
    readonly property real contextWidth: Math.min(210, width * 0.35)
    readonly property real inset: 9
    color: ui.theme.backgroundPrimaryColor
    border.color: ui.theme.strokeColor
    implicitHeight: 224

    RowLayout {
        id: header
        anchors { top: parent.top; left: parent.left; right: parent.right; margins: 1 }
        height: 34
        spacing: 0
        Header { Layout.fillWidth: true; text: root.italian ? "Funzione" : "Function" }
        Header { Layout.preferredWidth: root.keyWidth; text: root.italian ? "Tasto" : "Key" }
        Header { Layout.preferredWidth: root.contextWidth; text: root.italian ? "Quando è attivo" : "When active" }
    }
    component Header: Native.StyledTextLabel {
        leftPadding: root.inset
        horizontalAlignment: Text.AlignLeft
        font.bold: true
    }
    Native.StyledListView {
        id: list
        anchors { top: header.bottom; bottom: parent.bottom; left: parent.left; right: parent.right; leftMargin: 1; rightMargin: 1; bottomMargin: 1 }
        clip: true
        model: root.rows
        ScrollBar.vertical: Native.StyledScrollBar {}
        delegate: Native.ListItemBlank {
            id: row
            required property var modelData
            required property int index
            objectName: root.rowPrefix + modelData.token
            width: ListView.view.width
            height: Math.max(34, cells.implicitHeight + 8)
            activeFocusOnTab: true
            isSelected: root.selectedKey === modelData.token
            normalColor: index % 2 ? ui.theme.backgroundPrimaryColor : ui.theme.backgroundSecondaryColor
            background.border.width: 0
            navigation.accessible.name: [modelData.label, modelData.key, modelData.context, modelData.warning].filter(Boolean).join(", ")
            onClicked: { root.selected(modelData.token); forceActiveFocus(); }
            onDoubleClicked: if (root.editable) root.editRequested(modelData.token)
            Keys.onReturnPressed: if (root.editable) root.editRequested(modelData.token)
            Keys.onEnterPressed: if (root.editable) root.editRequested(modelData.token)
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier)) {
                    menu.show(Qt.point(0, row.height));
                    event.accepted = true;
                }
            }

            RowLayout {
                id: cells
                anchors.fill: parent
                spacing: 0
                Native.StyledTextLabel {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    leftPadding: root.inset
                    rightPadding: root.inset
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                    text: row.modelData.label
                }
                RowLayout {
                    Layout.preferredWidth: root.keyWidth
                    Layout.maximumWidth: root.keyWidth
                    spacing: 2
                    Native.StyledTextLabel {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        leftPadding: root.inset
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.Wrap
                        text: row.modelData.key
                    }
                    Native.StyledIconLabel {
                        id: warning
                        visible: !!row.modelData.warning
                        iconCode: IconCode.WARNING_SMALL
                        Accessible.name: row.modelData.warning || ""
                        HoverHandler {
                            onHoveredChanged: if (hovered) ui.tooltip.show(warning, row.modelData.warning); else ui.tooltip.hide(warning)
                        }
                    }
                }
                Native.StyledTextLabel {
                    Layout.preferredWidth: root.contextWidth
                    Layout.maximumWidth: root.contextWidth
                    leftPadding: root.inset
                    rightPadding: root.inset
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                    text: row.modelData.context
                }
            }

            TapHandler { acceptedButtons: Qt.RightButton; onTapped: point => menu.show(point.position) }
            Native.ContextMenuLoader {
                id: menu
                items: [
                    {id: "edit", title: root.italian ? "Modifica" : "Edit", enabled: root.editable},
                    {id: "restore", title: root.italian ? "Ripristina predefinita" : "Restore default", enabled: root.editable && !!row.modelData.modified},
                    {id: "remove", title: root.italian ? "Rimuovi" : "Remove", icon: IconCode.MINUS, enabled: root.editable && !!row.modelData.removable}
                ]
                onHandleMenuItem: action => {
                    const token = row.modelData.token;
                    if (action === "edit") Qt.callLater(root.editRequested, token);
                    else Qt.callLater(root.actionRequested, action, token);
                }
            }
        }
    }
}
