// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents

StyledDialogView {
    id: root

    title: qsTrc("reprise/about", "Informazioni su RepriseNotation")
    contentWidth: 480
    contentHeight: content.implicitHeight
    margins: 24

    RepriseIntroduction {
        id: introduction
    }

    NavigationPanel {
        id: copyNavigation
        name: "RepriseAboutCopy"
        section: root.navigationSection
        order: 0
        direction: NavigationPanel.Vertical
    }

    component CopyableInfo: RowLayout {
        id: field
        required property string value
        required property string copyTitle
        required property int navigationRow
        Layout.fillWidth: true

        TextInput {
            id: input
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            activeFocusOnTab: true
            color: ui.theme.fontPrimaryColor
            font: ui.theme.bodyFont
            text: field.value
        }

        FlatButton {
            icon: IconCode.COPY
            toolTipTitle: field.copyTitle
            navigation.panel: copyNavigation
            navigation.row: field.navigationRow
            navigation.accessible.name: field.copyTitle
            onClicked: {
                input.selectAll();
                input.copy();
                input.deselect();
            }
        }
    }

    ColumnLayout {
        id: content
        width: parent.width
        spacing: 16

        Image {
            source: "qrc:/resources/appIcon.png"
            sourceSize.width: 64
            sourceSize.height: 64
            Layout.alignment: Qt.AlignHCenter
        }

        CopyableInfo {
            value: qsTrc("reprise/about", "Reprise Notation %1").arg(Qt.application.version)
            copyTitle: qsTrc("reprise/about", "Copia versione")
            navigationRow: 0
        }

        StyledTextLabel {
            Layout.fillWidth: true
            text: introduction.description
            textFormat: Text.RichText
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }

        StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            text: qsTrc("reprise/about", "Per segnalare un problema o suggerire modifiche, scrivi a:")
            wrapMode: Text.WordWrap
        }

        CopyableInfo {
            value: "info@emanuelecampilongo.com"
            copyTitle: qsTrc("reprise/about", "Copia indirizzo email")
            navigationRow: 1
        }

        StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            textFormat: Text.RichText
            text: qsTrc("reprise/about",
                "Reprise Notation è sviluppato da <a href=\"https://emanuelecampilongo.com/\">Emanuele Campilongo</a>.")
            wrapMode: Text.WordWrap
        }

        StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            textFormat: Text.RichText
            text: qsTrc("reprise/about",
                "Pubblicato sotto la <a href=\"https://www.gnu.org/licenses/gpl-3.0.html\">GNU General Public License version 3</a>.")
            wrapMode: Text.WordWrap
        }

        ButtonBox {
            Layout.fillWidth: true
            buttons: [ ButtonBoxModel.Ok ]
            navigationPanel.section: root.navigationSection
            navigationPanel.order: 1
            onStandardButtonClicked: function(buttonId) {
                if (buttonId === ButtonBoxModel.Ok) {
                    root.hide()
                }
            }
        }
    }
}
