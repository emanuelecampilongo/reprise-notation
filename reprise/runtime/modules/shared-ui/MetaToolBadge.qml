// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import Muse.Ui
import Muse.UiComponents as MuseControls

MuseControls.StyledTextLabel {
    objectName: "metatoolBadge"
    anchors.top: parent.top
    anchors.right: parent.right
    anchors.margins: 2
    z: 2
    visible: text.length > 0
    color: ui.theme.fontPrimaryColor
    font.pixelSize: 10
    horizontalAlignment: Text.AlignHCenter
    verticalAlignment: Text.AlignVCenter
    leftPadding: 3
    rightPadding: 3
    Rectangle {
        anchors.fill: parent
        z: -1
        radius: 2
        color: ui.theme.textFieldColor
        border.color: ui.theme.strokeColor
    }
}
