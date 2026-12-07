// SPDX-License-Identifier: GPL-3.0-only

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents

Item {
    id: root

    required property var pickerModel
    required property var dialog
    property bool transposeRequested: false
    readonly property bool keySignature: pickerModel?.keySignature ?? false
    readonly property bool timeSignature: pickerModel?.timeSignature ?? false
    readonly property int tileWidth: keySignature ? 76 : 48
    readonly property int tileHeight: keySignature ? 52 : 65
    readonly property int columns: keySignature ? 4 : 8

    implicitWidth: columns * tileWidth
    implicitHeight: body.implicitHeight

    component ClefGrid: Item {
        id: layoutGrid

        required property NavigationPanel panel
        required property var entries
        property bool primary: false
        property int contextCell: -1
        property int extraSlots: 0
        property int navigationOffset: 0
        property int sourceIndex: -1
        property point pointerPosition
        property point pressOffset
        readonly property int count: entries.length
        readonly property int extraIndex: count + (count % root.columns + extraSlots > root.columns ? root.columns - count % root.columns : 0)
        readonly property int destination: {
            const point = pointerPosition;
            if (sourceIndex < 0 || point.x < 0 || point.x >= width || point.y < 0 || point.y >= height) {
                return -1;
            }
            return Math.min(count - 1, Math.floor(point.y / root.tileHeight) * root.columns + Math.floor(point.x / root.tileWidth));
        }

        implicitHeight: Math.ceil((extraIndex + extraSlots) / root.columns) * root.tileHeight

        function cellX(index: int): real { return (index % root.columns) * root.tileWidth; }
        function cellY(index: int): real { return Math.floor(index / root.columns) * root.tileHeight; }

        function previewIndex(index: int): int {
            if (destination < 0) {
                return index;
            }
            if (sourceIndex < index && index <= destination) {
                return index - 1;
            }
            if (destination <= index && index < sourceIndex) {
                return index + 1;
            }
            return index;
        }

        function endDrag(commit: bool) {
            const from = sourceIndex;
            const to = destination;
            const model = root.pickerModel;
            const isPrimary = primary;
            sourceIndex = -1;
            if (commit && from >= 0 && to >= 0 && from !== to) {
                Qt.callLater(function () {
                    if (model) {
                        model.moveClef(isPrimary, from, to);
                    }
                });
            }
        }

        function openCellMenu(index: int, point: point) {
            contextCell = index;
            const actions = [];
            if (layoutGrid.primary && !root.keySignature) {
                actions.push({ id: "remove", title: qsTrc("palette", "Delete"), icon: IconCode.DELETE_TANK });
            }
            actions.push({ id: "properties", title: qsTrc("palette", "Properties…") });
            cellMenu.open(actions, point.x, point.y);
        }

        StyledMenuLoader {
            id: cellMenu
            menuAnchorItem: layoutGrid
            onHandleMenuItem: function (id) {
                const model = root.pickerModel;
                const index = layoutGrid.contextCell;
                Qt.callLater(function () {
                    if (model && id === "remove") {
                        model.removeFromPrimary(index);
                    } else if (model && id === "properties") {
                        model.editProperties(index);
                    }
                });
            }
        }

        Rectangle {
            visible: layoutGrid.destination >= 0
            x: layoutGrid.cellX(Math.max(0, layoutGrid.destination))
            y: layoutGrid.cellY(Math.max(0, layoutGrid.destination))
            width: root.tileWidth
            height: root.tileHeight
            color: ui.theme.textFieldColor
            border.color: ui.theme.strokeColor
        }

        Repeater {
            model: layoutGrid.entries

            ClefTile {
                required property var modelData
                required property int index
                grid: layoutGrid
                clef: modelData.clef
                name: modelData.name
                preview: modelData.icon
                cellIndex: index
                x: layoutGrid.cellX(layoutGrid.previewIndex(index))
                y: layoutGrid.cellY(layoutGrid.previewIndex(index))
                opacity: layoutGrid.sourceIndex === index ? 0 : 1

                Behavior on x { NumberAnimation { duration: 150 } }
                Behavior on y { NumberAnimation { duration: 150 } }
            }
        }

        IconView {
            visible: layoutGrid.sourceIndex >= 0
            x: layoutGrid.pointerPosition.x - layoutGrid.pressOffset.x + 2
            y: layoutGrid.pointerPosition.y - layoutGrid.pressOffset.y + 2
            width: root.tileWidth - 4
            height: root.tileHeight - 4
            z: 2
            icon: layoutGrid.entries[layoutGrid.sourceIndex]?.icon ?? null
        }
    }

    component ClefTile: ListItemBlank {
        id: tile

        required property int clef
        required property string name
        required property var preview
        required property ClefGrid grid
        required property int cellIndex

        width: root.tileWidth
        height: root.tileHeight
        hint: name
        isSelected: root.pickerModel.selected === clef
        navigation.panel: grid.panel
        navigation.row: Math.floor(cellIndex / root.columns) + grid.navigationOffset
        navigation.column: cellIndex % root.columns
        navigation.accessible.name: name

        Rectangle {
            anchors.fill: parent
            color: "transparent"
            border.color: ui.theme.strokeColor
            border.width: 1
        }

        IconView {
            anchors.fill: parent
            anchors.margins: 2
            icon: tile.preview
        }

        DragHandler {
            target: null
            acceptedButtons: Qt.LeftButton
            readonly property point pointerPosition: centroid.position
            onPointerPositionChanged: {
                if (active) {
                    tile.grid.pointerPosition = tile.mapToItem(tile.grid, pointerPosition);
                }
            }
            onActiveChanged: {
                if (active) {
                    ui.tooltip.hide(tile, true);
                    tile.grid.pressOffset = centroid.pressPosition;
                    tile.grid.pointerPosition = tile.mapToItem(tile.grid, centroid.position);
                    tile.grid.sourceIndex = tile.cellIndex;
                }
            }
            onGrabChanged: function (transition) {
                if (transition === PointerDevice.UngrabExclusive) {
                    tile.grid.endDrag(true);
                } else if (transition === PointerDevice.CancelGrabExclusive) {
                    tile.grid.endDrag(false);
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.RightButton
            onClicked: function (event) {
                tile.grid.openCellMenu(tile.clef, tile.mapToItem(tile.grid, event.x, event.y));
            }
        }

        onClicked: root.pickerModel.selected = clef
    }

    ColumnLayout {
        id: body
        width: parent.width
        spacing: 10

        NavigationPanel {
            id: primaryNavigation
            name: "ClefGrid"
            section: root.dialog.navigationSection
            order: 0
            direction: NavigationPanel.Both
        }

        ClefGrid {
            id: primaryGrid
            Layout.fillWidth: true
            primary: true
            panel: primaryNavigation
            entries: root.pickerModel?.primary ?? []
            extraSlots: more.visible ? 2 : 0

            PopupButton {
                id: more

                text: qsTrc("reprise/picker", "More")
                x: primaryGrid.cellX(primaryGrid.extraIndex)
                y: primaryGrid.cellY(primaryGrid.extraIndex)
                width: 2 * root.tileWidth
                height: root.tileHeight
                visible: root.timeSignature || (root.pickerModel?.additional.length ?? 0) > 0
                popupAnchorItem: body
                navigation.panel: primaryNavigation
                navigation.column: 0

                popupComponent: StyledPopupView {
                    id: popup

                    contentWidth: root.columns * root.tileWidth
                    contentHeight: extraBody.implicitHeight

                    ColumnLayout {
                        id: extraBody
                        width: parent.width
                        spacing: 10

                        NavigationPanel {
                            id: extraNavigation
                            name: "ExtraClefs"
                            section: popup.navigationSection
                            order: 0
                            direction: NavigationPanel.Both
                        }

                        FlatButton {
                            Layout.fillWidth: true
                            text: qsTrc("reprise/picker", "Create a time signature")
                            visible: root.timeSignature
                            navigation.panel: extraNavigation
                            navigation.row: 0
                            navigation.column: 0
                            onClicked: {
                                more.close();
                                Qt.callLater(function () { root.pickerModel?.createSignature(); });
                            }
                        }

                        FlatButton {
                            Layout.fillWidth: true
                            text: qsTrc("reprise/picker", "Add to grid")
                            enabled: root.pickerModel?.isAdditionalSelected ?? false
                            navigation.panel: extraNavigation
                            navigation.row: 1
                            navigation.column: 0
                            onClicked: {
                                root.pickerModel.addSelected();
                                more.close();
                            }
                        }

                        ClefGrid {
                            id: additionalGrid
                            Layout.fillWidth: true
                            panel: extraNavigation
                            entries: root.pickerModel?.additional ?? []
                            navigationOffset: 2
                        }

                        FlatButton {
                            Layout.alignment: Qt.AlignRight
                            text: root.timeSignature ? qsTrc("reprise/picker", "Use time signature") : qsTrc("reprise/picker", "Use clef")
                            enabled: root.pickerModel?.isAdditionalSelected ?? false
                            navigation.panel: extraNavigation
                            navigation.row: additionalGrid.navigationOffset + Math.ceil(additionalGrid.count / root.columns)
                            navigation.column: 0
                            onClicked: more.close()
                        }
                    }
                }
            }
        }

        NavigationPanel {
            id: controlsNavigation
            name: "PickerControls"
            section: root.dialog.navigationSection
            order: 1
            direction: NavigationPanel.Both
        }

        CheckBox {
            Layout.fillWidth: true
            text: qsTrc("reprise/picker", "Transpose notes to the selected key\n(Closest interval)")
            visible: root.keySignature
            checked: root.transposeRequested
            navigation.panel: controlsNavigation
            navigation.row: 0
            navigation.column: 0
            onClicked: root.transposeRequested = !root.transposeRequested
        }

        StyledTextLabel {
            Layout.fillWidth: true
            visible: root.keySignature && root.transposeRequested && !(root.pickerModel?.canTranspose ?? false)
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: qsTrc("reprise/picker", "Choose a target key. Transposition requires a staff with pitched notes.")
        }

        RowLayout {
            Layout.fillWidth: true
            Item {
                Layout.fillWidth: true
            }

            FlatButton {
                text: qsTrc("reprise/picker", "Cancel")
                navigation.panel: controlsNavigation
                navigation.row: 1
                navigation.column: 1
                onClicked: root.dialog.reject()
            }

            FlatButton {
                text: "OK"
                accentButton: true
                enabled: (root.pickerModel?.selected ?? -1) >= 0
                         && (!root.keySignature || !root.transposeRequested || root.pickerModel.canTranspose)
                navigation.panel: controlsNavigation
                navigation.row: 1
                navigation.column: 2
                onClicked: {
                    if (root.keySignature) {
                        root.pickerModel.setTransposeRequested(root.transposeRequested);
                    }
                    root.pickerModel.confirm();
                    root.dialog.accept();
                }
            }
        }
    }
}
