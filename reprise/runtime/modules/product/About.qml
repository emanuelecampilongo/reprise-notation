// SPDX-License-Identifier: GPL-3.0-only

import QtQuick
import QtQuick.Layouts
import MuseApi.Controls

ExtensionBlank {
    id: root

    implicitWidth: 480
    implicitHeight: content.implicitHeight + 48
    color: api.theme.backgroundPrimaryColor

    ColumnLayout {
        id: content

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 24
        spacing: 16

        StyledTextLabel {
            Layout.fillWidth: true
            text: qsTrc("reprise/about", "The plug-in adds tools to Reprise Notation. You can enable or configure them in Reprise Notation Preferences.")
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
    }
}
