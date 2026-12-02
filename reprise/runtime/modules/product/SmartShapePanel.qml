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

    Reprise.ClefToolModel {
        id: tool
        Component.onCompleted: init()
    }

    NavigationPanel {
        id: gridNavigation
        name: "SmartShapeGrid"
        section: root.navigationSection
        order: root.navigationOrderStart
        direction: NavigationPanel.Both
    }

    component ShapeGrid: PaletteGridView {
        paletteModel: tool.smartPalette ? tool.smartPalette.model : null
        paletteController: tool.smartPalette ? tool.smartPalette.controller : null
        activeCell: tool.smartPalette ? tool.smartPalette.activeIndex : null
        mapDragData: function(data) { return tool.smartPalette.dragData(data); }
        selectionModel: ItemSelectionModel {
            model: tool.smartPalette ? tool.smartPalette.model : null
            function selectRange(index) { setCurrentIndex(index, ItemSelectionModel.ClearAndSelect); }
        }
        cellSize: Qt.size(75, 38)
        drawGrid: true
    }

    StyledFlickable {
        anchors.fill: parent
        contentHeight: mainGrid.implicitHeight
        clip: true

        ShapeGrid {
            id: mainGrid
            width: parent.width
            height: implicitHeight
            paletteRootIndex: tool.smartPalette ? tool.smartPalette.primary : null
            navigationPanel: gridNavigation
            showMoreButton: true
            onMoreButtonClicked: function(button) {
                extra.setParentItem(button);
                extra.toggleOpened();
            }
        }
    }

    StyledPopupView {
        id: extra
        placementPolicies: PopupView.PreferBelow
        contentWidth: Math.max(240, root.width)
        contentHeight: popupContent.implicitHeight

        NavigationPanel {
            id: extraNavigation
            name: "SmartShapeMore"
            section: extra.navigationSection
            order: 0
            direction: NavigationPanel.Both
        }

        ColumnLayout {
            id: popupContent
            width: parent.width
            spacing: 12

            FlatButton {
                Layout.fillWidth: true
                text: qsTrc("palette", "Add to %1").arg("Smart Shape")
                enabled: extraGrid.selectionModel.hasSelection
                navigation.panel: extraNavigation
                navigation.row: 0
                navigation.column: 1
                onClicked: tool.smartPalette.addToPrimary(extraGrid.selectionModel.selectedIndexes)
            }

            ShapeGrid {
                id: extraGrid
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(360, implicitHeight)
                paletteRootIndex: tool.smartPalette ? tool.smartPalette.additional : null
                allowCellRemoval: false
                navigationPanel: extraNavigation
                navigationRow: 1
            }
        }
    }
}
