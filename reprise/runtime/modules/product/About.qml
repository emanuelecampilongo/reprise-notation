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
            text: 'Il plugin (che gestisce tutte le funzioni aggiuntive rese possibili grazie al core esteso del programma) aggiunge "Preferenze RepriseNotation" alla finestra delle "Preferenze..." e i relativi contributi opzionali che puoi configurare da quella pagina.'
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
    }
}
