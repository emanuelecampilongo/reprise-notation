// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQml.Models
import Muse.Ui
import Muse.UiComponents
import MuseScore.Palette
import Reprise.Product as Reprise

Item {
    id: root
    property NavigationSection navigationSection
    property int navigationOrderStart
    property var palette: tool.smartPalette
    property bool articulationMode: false
    readonly property Component groupVisibilityPopup: visibilityPopup
    readonly property string navigationPrefix: articulationMode ? "Articulation" : "SmartShape"
    readonly property var groups: palette ? palette.groups : []
    readonly property var groupFlags: palette ? palette.groupFlags : ({})
    readonly property int sectionArrowWidth: ui.theme.defaultButtonSize
    readonly property int sectionTitleInset: sectionArrowWidth + 4
    readonly property int sectionHeaderHeight: Math.max(34, ui.theme.defaultButtonSize)
    readonly property int actionButtonHeight: Math.max(36, ui.theme.defaultButtonSize)

    function closeMore() {
        extra.close();
        moreAnchor.groupGrid = null;
    }

    function toggleMore(groupId, label, grid) {
        if (extra.isOpened && moreAnchor.groupGrid === grid) {
            closeMore();
            return;
        }

        closeMore();
        const pos = grid.mapToItem(root, 0, 0);
        moreAnchor.x = pos.x;
        moreAnchor.y = pos.y;
        moreAnchor.groupGrid = grid;
        extraGrid.selectionModel.clear();
        extra.groupId = groupId;
        extra.groupLabel = label;
        extra.open();
    }

    // WindowView::setParentItem also changes QObject ownership. The popup
    // must not be parented to a section delegate that a reorder can delete.
    Item {
        id: moreAnchor
        property Item groupGrid
        width: groupGrid ? groupGrid.width : 0
        height: groupGrid ? groupGrid.height : 0
    }

    onVisibleChanged: {
        if (!visible) {
            closeMore();
        }
    }

    Reprise.ClefToolModel {
        id: tool
        Component.onCompleted: {
            if (!root.articulationMode) {
                init();
            }
        }
    }

    NavigationPanel {
        id: gridNavigation
        name: root.navigationPrefix + "Grid"
        section: root.navigationSection
        order: root.navigationOrderStart
        direction: NavigationPanel.Both
    }

    component ShapeGrid: PaletteGridView {
        id: grid
        property string groupId
        property bool inMore: false

        paletteModel: root.palette ? root.palette.model : null
        paletteController: root.palette ? root.palette.controller : null
        activeCell: root.palette ? root.palette.activeIndex : null
        mapDragData: function(data) { return root.palette.dragData(data, grid.paletteRootIndex); }
        selectionModel: ItemSelectionModel {
            model: root.palette ? root.palette.model : null
            function selectRange(index) { setCurrentIndex(index, ItemSelectionModel.ClearAndSelect); }
        }
        cellSize: Qt.size(75, 38)
        drawGrid: true
        allowCellRemoval: false
        externalDropBlocked: false

        // Articulation uses explicit transfer commands. Left-click selection
        // and private palette MIME drag still belong to the native grid.
        Loader {
            anchors.fill: parent
            z: 1000
            active: root.articulationMode

            sourceComponent: MouseArea {
                acceptedButtons: Qt.RightButton

                onClicked: function(event) {
                    const tile = grid.itemAt(event.x + grid.contentX, event.y + grid.contentY);
                    if (tile?.modelIndex?.valid) {
                        transferMenu.cellIndex = tile.modelIndex;
                        transferMenu.open([
                            { id: "transfer", title: grid.inMore
                                ? qsTrc("reprise/articulation", "Move to main grid")
                                : qsTrc("reprise/articulation", "Move to More") }
                        ], event.x, event.y);
                    }
                }

                StyledMenuLoader {
                    id: transferMenu
                    property var cellIndex
                    menuAnchorItem: grid

                    onHandleMenuItem: function(id) {
                        if (id !== "transfer" || !cellIndex?.valid) {
                            return;
                        }
                        if (grid.inMore) {
                            root.palette.addToPrimary(grid.groupId, [cellIndex]);
                        } else {
                            root.palette.moveToMore(cellIndex);
                        }
                    }
                }
            }
        }
    }

    Rectangle {
        id: sectionDrag
        property string groupId
        property string label
        z: 1000
        width: 140
        height: root.sectionHeaderHeight
        radius: 3
        color: ui.theme.buttonColor
        border.color: ui.theme.strokeColor
        visible: Drag.active
        Drag.keys: ["reprise-smartshape-section"]
        Drag.supportedActions: Qt.MoveAction
        Drag.proposedAction: Qt.MoveAction
        Drag.hotSpot: Qt.point(8, height / 2)

        StyledTextLabel {
            anchors.fill: parent
            anchors.leftMargin: root.sectionTitleInset
            anchors.rightMargin: 6
            horizontalAlignment: Text.AlignLeft
            text: sectionDrag.label
            font: ui.theme.bodyBoldFont
            elide: Text.ElideRight
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 4

        PopupButton {
            id: groupButton
            visible: !root.articulationMode
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(implicitHeight, root.actionButtonHeight)
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            Layout.bottomMargin: 6
            text: qsTrc("reprise/smartshape", "Show groups")
            navigation.panel: gridNavigation
            navigation.row: 0
            popupAnchorItem: root
            popupComponent: visibilityPopup
        }

        StyledFlickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentHeight: groupList.implicitHeight
            clip: true
            onMovementStarted: root.closeMore()

            ColumnLayout {
                id: groupList
                width: parent.width
                spacing: 0

                Repeater {
                    model: root.groups

                    delegate: ColumnLayout {
                        id: group
                        required property int index
                        required property var modelData
                        readonly property var flags: root.groupFlags[modelData.id]
                        readonly property bool expanded: flags ? flags.expanded : false
                        readonly property int firstNavigationRow: 1 + index * 64
                        Layout.fillWidth: true
                        visible: flags ? flags.visible : false
                        spacing: 0

                        FlatButton {
                            id: groupHeader
                            opacity: groupDrag.active ? 0.45 : 1.0
                            Layout.fillWidth: true
                            Layout.preferredHeight: root.sectionHeaderHeight
                            transparent: true
                            text: group.modelData.label
                            navigation.panel: gridNavigation
                            navigation.row: group.firstNavigationRow

                            contentItem: Item {
                                // FlatButton centers its content loader. Fill the whole row so
                                // all section labels start at the same inset as native Palettes.
                                implicitWidth: 0
                                implicitHeight: root.sectionHeaderHeight
                                width: groupHeader.width
                                height: groupHeader.height

                                StyledIconLabel {
                                    id: arrow
                                    width: root.sectionArrowWidth
                                    height: parent.height
                                    iconCode: group.expanded ? IconCode.SMALL_ARROW_DOWN : IconCode.SMALL_ARROW_RIGHT
                                }

                                StyledTextLabel {
                                    id: groupLabel
                                    anchors.left: parent.left
                                    anchors.leftMargin: root.sectionTitleInset
                                    anchors.right: parent.right
                                    anchors.rightMargin: 6
                                    height: parent.height
                                    horizontalAlignment: Text.AlignLeft
                                    verticalAlignment: Text.AlignVCenter
                                    font: ui.theme.bodyBoldFont
                                    text: groupHeader.text
                                    elide: Text.ElideRight
                                }
                            }

                            function updateSectionDrag() {
                                const pos = groupHeader.mapToItem(root, 10, groupDrag.centroid.position.y);
                                sectionDrag.x = pos.x - sectionDrag.Drag.hotSpot.x;
                                sectionDrag.y = pos.y - sectionDrag.Drag.hotSpot.y;
                            }

                            DragHandler {
                                id: groupDrag
                                enabled: group.modelData.id !== "favorites"
                                target: null
                                xAxis.enabled: false
                                onActiveChanged: {
                                    if (active) {
                                        root.closeMore();
                                        sectionDrag.groupId = group.modelData.id;
                                        sectionDrag.label = groupHeader.text;
                                        sectionDrag.width = groupHeader.width;
                                        groupHeader.updateSectionDrag();
                                        sectionDrag.Drag.active = true;
                                    } else if (sectionDrag.Drag.active && sectionDrag.groupId === group.modelData.id) {
                                        sectionDrag.Drag.drop();
                                        sectionDrag.Drag.active = false;
                                    }
                                }
                                onTranslationChanged: {
                                    if (active) {
                                        groupHeader.updateSectionDrag();
                                    }
                                }
                                onCanceled: sectionDrag.Drag.cancel()
                            }
                            onClicked: root.palette.setGroupExpanded(group.modelData.id, !group.expanded)
                        }

                        DropArea {
                            id: sectionDrop
                            parent: groupHeader
                            width: group.width
                            height: group.height
                            keys: ["reprise-smartshape-section"]
                            readonly property bool dropAfter: drag.y >= height / 2

                            onEntered: function(event) {
                                if (!event.source || event.source.groupId === group.modelData.id) {
                                    event.accepted = false;
                                }
                            }
                            onDropped: function(event) {
                                if (event.source && event.source.groupId !== group.modelData.id) {
                                    const source = event.source.groupId;
                                    const target = group.modelData.id;
                                    const after = event.y >= height / 2;
                                    event.acceptProposedAction();
                                    Qt.callLater(root.palette.moveGroup, source, target, after);
                                }
                            }
                        }

                        Rectangle {
                            parent: groupHeader
                            anchors.left: parent.left
                            anchors.right: parent.right
                            y: sectionDrop.dropAfter ? group.height - height : 0
                            height: 2
                            color: ui.theme.accentColor
                            visible: sectionDrop.containsDrag
                            z: 1
                        }

                        Item {
                            id: groupBody
                            Layout.fillWidth: true
                            Layout.preferredHeight: openHeight
                            property real openHeight: group.expanded && !groupDrag.active ? groupGrid.implicitHeight : 0
                            clip: true
                            visible: openHeight > 0
                            enabled: group.expanded

                            Behavior on openHeight {
                                NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
                            }

                            ShapeGrid {
                                id: groupGrid
                                groupId: group.modelData.id
                                width: parent.width
                                height: implicitHeight
                                paletteRootIndex: root.palette ? root.palette.groupIndex(group.modelData.id, false) : null
                                navigationPanel: gridNavigation
                                navigationRow: group.firstNavigationRow + 1
                                showMoreButton: true
                                allowCellRemoval: true

                                onMoreButtonClicked: root.toggleMore(group.modelData.id, group.modelData.label, groupGrid)
                                onVisibleChanged: {
                                    if (!visible && moreAnchor.groupGrid === groupGrid) {
                                        root.closeMore();
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Component {
        id: visibilityPopup

        StyledPopupView {
            id: groupMenu
            placementPolicies: root.articulationMode ? PopupView.PreferAbove : PopupView.PreferBelow
            contentWidth: Math.max(175, root.articulationMode ? Math.min(280, root.width - 36) : root.width - 36)
            contentHeight: groupChecks.implicitHeight

            NavigationPanel {
                id: menuNavigation
                name: root.navigationPrefix + "GroupVisibility"
                section: groupMenu.navigationSection
                order: 0
                direction: NavigationPanel.Vertical
            }

            ColumnLayout {
                id: groupChecks
                width: parent.width
                spacing: 3

                StyledTextLabel {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 5
                    horizontalAlignment: Text.AlignLeft
                    font: ui.theme.bodyBoldFont
                    text: qsTrc("reprise/smartshape", "Visible groups")
                }

                Repeater {
                    model: root.groups
                    delegate: Item {
                        id: groupRow
                        required property int index
                        required property var modelData
                        readonly property var flags: root.groupFlags[modelData.id]

                        Layout.fillWidth: true
                        implicitHeight: Math.max(34, groupCheck.implicitHeight + 8)

                        CheckBox {
                            id: groupCheck
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: groupRow.modelData.label
                            checked: groupRow.flags ? groupRow.flags.visible : false
                            navigation.panel: menuNavigation
                            navigation.row: groupRow.index
                            onClicked: root.palette.setGroupVisible(groupRow.modelData.id, !checked)
                        }
                    }
                }
            }
        }
    }

    StyledPopupView {
        id: extra
        parent: moreAnchor
        property string groupId
        property string groupLabel
        placementPolicies: PopupView.PreferBelow
        contentWidth: Math.max(175, root.width - 12)
        contentHeight: extraContent.implicitHeight

        NavigationPanel {
            id: extraNavigation
            name: root.navigationPrefix + "More"
            section: extra.navigationSection
            order: 0
            direction: NavigationPanel.Both
        }

        ColumnLayout {
            id: extraContent
            width: parent.width
            spacing: 9

            FlatButton {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(implicitHeight, root.actionButtonHeight)
                text: qsTrc("palette", "Add to %1").arg(extra.groupLabel)
                enabled: extraGrid.selectionModel.hasSelection
                navigation.panel: extraNavigation
                navigation.row: 0

                onClicked: {
                    root.palette.addToPrimary(extra.groupId, extraGrid.selectionModel.selectedIndexes);
                    extraGrid.selectionModel.clear();
                }
            }

            StyledTextLabel {
                Layout.fillWidth: true
                visible: extraGrid.empty
                text: qsTrc("reprise/smartshape", "No additional tools")
                wrapMode: Text.WordWrap
            }

            ShapeGrid {
                id: extraGrid
                groupId: extra.groupId
                inMore: true
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(280, implicitHeight)
                visible: !empty
                paletteRootIndex: root.palette && extra.groupId ? root.palette.groupIndex(extra.groupId, true) : null
                navigationPanel: extraNavigation
                navigationRow: 1
            }
        }
    }
}
