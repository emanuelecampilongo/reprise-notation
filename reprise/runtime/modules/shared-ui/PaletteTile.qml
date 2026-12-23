// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import Muse.Ui
import Muse.UiComponents as MuseControls

// Palette tiles need a visible cell boundary even at rest; keep native
// activation, accessibility, focus navigation and tooltips from FlatButton.
MuseControls.FlatButton {
    id: tile
    backgroundRadius: 0
    minWidth: 0
    margins: 0
    drawFocusBorderInsideRect: true
    iconColor: ui.theme.fontPrimaryColor
    property string metatoolBadge: ""
    MetaToolBadge { text: tile.metatoolBadge }
    property bool subtleGrid: false
    property bool popupTrigger: false
    property bool dropTarget: false
    backgroundItem: Rectangle {
        readonly property color fieldColor: ui.theme.textFieldColor
        color: tile.accentButton ? Qt.tint(fieldColor,
                                      Qt.rgba(tile.accentColor.r, tile.accentColor.g, tile.accentColor.b,
                                              tile.mouseArea.pressed ? 0.84 : 0.68))
             : tile.mouseArea.containsMouse || tile.popupTrigger ? ui.theme.buttonColor : fieldColor
        border.width: tile.dropTarget ? 2 : 1
        border.color: tile.dropTarget ? tile.accentColor : tile.subtleGrid ? Qt.rgba(0, 0, 0, 0.13) : ui.theme.strokeColor

        MuseControls.NavigationFocusBorder {
            navigationCtrl: tile.navigation
            drawOutsideParent: false
        }
    }
}
