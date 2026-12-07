// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents
import Reprise.Product as Reprise

StyledDialogView {
    id: root
    objectName: "RepeatDialog"
    title: qsTrc("reprise/repeats", "Repeats")
    resizable: true
    margins: 16
    contentWidth: 690
    contentHeight: 466
    property bool modelReady: false
    property string selectedKey: ""
    property string errorMessage: ""
    readonly property bool custom: selectedKey === "custom"
    readonly property var graphicsOptions: modelReady ? bridge.repeatOptions(true) : []
    readonly property var textOptions: modelReady ? bridge.repeatOptions(false) : []
    readonly property bool textSelected: selectedKey.startsWith("jump:") || selectedKey.startsWith("marker:")
    readonly property string selectedLabel: {
        const options = textSelected ? textOptions : graphicsOptions
        for (const option of options) {
            if (option.id === selectedKey) {
                return option.label
            }
        }
        return ""
    }

    function selectOption(key) {
        selectedKey = key
        errorMessage = ""
    }
    component RepeatTile: ListItemBlank {
        id: tile
        required property var repeatOption
        readonly property string key: repeatOption.id
        readonly property var previewSources: repeatOption.preview ?? []
        property bool previewFailed: false
        onPreviewSourcesChanged: previewFailed = false
        hint: tile.repeatOption.label
        objectName: tile.repeatOption.label
        navigation.accessible.name: tile.repeatOption.label
        enabled: tile.repeatOption.enabled !== false
        isSelected: root.selectedKey === tile.key
        background.border.width: 0

        onClicked: root.selectOption(tile.key)

        Row {
            id: artwork
            anchors.centerIn: parent
            spacing: 3
            visible: tile.previewSources.length > 0 && !tile.previewFailed
            readonly property real availableWidth: Math.max(0, tile.width - 10 - spacing * (tile.previewSources.length - 1))
            function slotWidth(index) {
                // In the combined sign, give both volta brackets more room than the barline.
                if (tile.key === "pair" && tile.previewSources.length === 3) {
                    return availableWidth * (index === 1 ? 0.14 : 0.43)
                }
                return availableWidth / Math.max(1, tile.previewSources.length)
            }

            Repeater {
                model: tile.previewSources

                Image {
                    required property url modelData
                    required property int index
                    readonly property real available: artwork.slotWidth(index)
                    source: modelData
                    height: 39
                    width: Math.min(available, sourceSize.height > 0 ? height * sourceSize.width / sourceSize.height : available)
                    fillMode: Image.PreserveAspectFit
                    smooth: true
                    onStatusChanged: {
                        if (status === Image.Error) {
                            tile.previewFailed = true
                        }
                    }
                }
            }
        }

        StyledTextLabel {
            anchors.fill: parent
            anchors.margins: 4
            visible: !artwork.visible
            text: tile.key === "custom" ? qsTrc("reprise/repeats", "Custom\nending") : tile.repeatOption.label
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
        }
    }
    component RepeatSection: Column {
        id: group
        required property string title
        required property int navigationOrder
        required property var options
        property bool expanded: true
        readonly property int headerHeight: Math.max(34, ui.theme.defaultButtonSize)
        spacing: 0

        NavigationPanel {
            id: groupNavigation
            name: group.title
            section: root.navigationSection
            order: group.navigationOrder
            direction: NavigationPanel.Both
        }

        FlatButton {
            id: header
            width: parent.width
            height: group.headerHeight
            transparent: true
            text: group.title
            navigation.panel: groupNavigation
            navigation.row: 0
            navigation.column: 0
            onClicked: group.expanded = !group.expanded

            contentItem: Item {
                width: header.width
                height: header.height

                StyledIconLabel {
                    width: 20
                    height: parent.height
                    iconCode: group.expanded ? IconCode.SMALL_ARROW_DOWN : IconCode.SMALL_ARROW_RIGHT
                }

                StyledTextLabel {
                    anchors.fill: parent
                    anchors.leftMargin: 24
                    anchors.rightMargin: 6
                    font: ui.theme.bodyBoldFont
                    text: header.text
                    horizontalAlignment: Text.AlignLeft
                }
            }
        }

        Item {
            id: sectionBody
            width: parent.width
            property real openedHeight: group.expanded && group.options.length > 0 ? Math.ceil(group.options.length / tiles.columns) * tiles.cellHeight + 2 : 0
            height: openedHeight
            visible: height > 0
            enabled: group.expanded
            clip: true

            Behavior on height {
                NumberAnimation { duration: 135; easing.type: Easing.InOutQuad }
            }

            Rectangle {
                anchors.fill: parent
                color: ui.theme.textFieldColor
                border.color: ui.theme.strokeColor
            }

            Item {
                id: tiles
                anchors.fill: parent
                anchors.margins: 1
                readonly property int columns: Math.max(1, Math.floor(width / 108))
                readonly property int cellHeight: 48

                Repeater {
                    model: group.options

                    delegate: RepeatTile {
                        id: optionTile
                        required property var modelData
                        required property int index
                        readonly property int rowIndex: Math.floor(index / tiles.columns)
                        readonly property int columnIndex: index % tiles.columns
                        readonly property int rightEdge: Math.round((columnIndex + 1) * tiles.width / tiles.columns)
                        repeatOption: modelData
                        x: Math.round(columnIndex * tiles.width / tiles.columns)
                        y: rowIndex * tiles.cellHeight
                        width: rightEdge - x
                        height: tiles.cellHeight
                        navigation.panel: groupNavigation
                        navigation.row: rowIndex + 1
                        navigation.column: columnIndex
                        onNavigationActivated: root.ensureVisible(optionTile)
                    }
                }

                Repeater {
                    model: tiles.columns - 1
                    Rectangle {
                        required property int index
                        x: Math.round((index + 1) * tiles.width / tiles.columns)
                        width: 1
                        height: tiles.height
                        color: ui.theme.strokeColor
                    }
                }

                Repeater {
                    model: Math.max(0, Math.ceil(group.options.length / tiles.columns) - 1)
                    Rectangle {
                        required property int index
                        y: (index + 1) * tiles.cellHeight
                        width: tiles.width
                        height: 1
                        color: ui.theme.strokeColor
                    }
                }
            }
        }
    }

    function ensureVisible(item) {
        const y = item.mapToItem(body, 0, 0).y
        if (y < scroll.contentY) {
            scroll.contentY = y
        } else if (y + item.height > scroll.contentY + scroll.height) {
            scroll.contentY = Math.max(0, y + item.height - scroll.height)
        }
    }

    Reprise.ClefToolModel {
        id: bridge
    }

    Component.onCompleted: {
        bridge.init()
        root.modelReady = true
        if (bridge.repeatCustom()) {
            root.selectedKey = "custom"
        }
    }

    StyledTextLabel {
        id: targetLabel
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        horizontalAlignment: Text.AlignLeft
        text: root.modelReady ? bridge.repeatTargetLabel() : ""
    }

    StyledFlickable {
        id: scroll
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: targetLabel.bottom
        anchors.topMargin: 8
        anchors.bottom: footer.top
        anchors.bottomMargin: 8
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: width
        contentHeight: body.implicitHeight

        ColumnLayout {
            id: body
            width: scroll.width
            spacing: 8

            RepeatSection {
                Layout.fillWidth: true
                title: qsTrc("reprise/repeats", "Barlines and endings")
                navigationOrder: 0
                options: root.graphicsOptions
            }

            RepeatSection {
                Layout.fillWidth: true
                title: qsTrc("reprise/repeats", "Jumps and markers")
                navigationOrder: 1
                options: root.textOptions
            }
        }
    }

    NavigationPanel {
        id: controlsNavigation
        name: "RepeatControls"
        section: root.navigationSection
        order: 2
        direction: NavigationPanel.Both
    }

    ColumnLayout {
        id: footer
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        spacing: 8

        StyledTextLabel {
            Layout.fillWidth: true
            visible: text.length > 0
            horizontalAlignment: Text.AlignLeft
            text: root.selectedLabel
            wrapMode: Text.WordWrap
        }

        RowLayout {
            visible: root.custom
            StyledTextLabel {
                text: qsTrc("reprise/repeats", "Passes (e.g. 1,3):")
            }
            TextInputField {
                id: passesInput
                Layout.preferredWidth: 88
                currentText: "1"
                onTextEdited: function(value) { currentText = value }
                navigation.panel: controlsNavigation
                navigation.row: 0
                navigation.column: 0
            }
            CheckBox {
                id: openEnd
                onClicked: openEnd.checked = !openEnd.checked
                text: qsTrc("reprise/repeats", "Open ending")
                navigation.panel: controlsNavigation
                navigation.row: 0
                navigation.column: 1
            }
        }

        StyledTextLabel {
            visible: root.textSelected || root.selectedKey === "pair" || root.errorMessage.length > 0
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: root.errorMessage.length > 0 ? root.errorMessage
                : !root.textSelected ? qsTrc("reprise/repeats", "The selection becomes the first ending; the next measure becomes the second.")
                  : qsTrc("reprise/repeats", "Segno and Coda go at the start of the selection; jumps and end markers go at the end. For playback, add any markers the jump requires.")
        }

        RowLayout {
            Layout.fillWidth: true

            Item { Layout.fillWidth: true }

            FlatButton {
                text: qsTrc("global", "Cancel")
                navigation.panel: controlsNavigation
                navigation.row: 1
                navigation.column: 0
                onClicked: root.reject()
            }

            FlatButton {
                text: qsTrc("global", "OK")
                enabled: root.selectedKey.length > 0
                accentButton: true
                navigation.panel: controlsNavigation
                navigation.row: 1
                navigation.column: 1
                onClicked: {
                    root.errorMessage = bridge.applyRepeat(root.selectedKey, passesInput.currentText, openEnd.checked)
                    if (root.errorMessage.length === 0) {
                        root.accept()
                    }
                }
            }
        }
    }
}
