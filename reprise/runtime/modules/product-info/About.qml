// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import MuseApi.Controls
import MuseApi.Theme

ExtensionBlank {
    id: root

    implicitWidth: 430
    implicitHeight: content.implicitHeight + 48

    // The standalone extension engine has no native qsTrc helper.
    property string languageTag: Qt.locale().name
    readonly property bool italian: /^it(?:[-_]|$)/i.test(languageTag)

    function word(englishText, italianText) {
        return italian ? italianText : englishText
    }

    function closeInfo() {
        // This form is shown in a native ExtensionViewerDialog. Never close
        // the application window if the form is embedded somewhere else.
        const dialogWindow = root.Window.window
        if (dialogWindow && dialogWindow.transientParent)
            dialogWindow.close()
    }

    component InfoLabel: StyledTextLabel {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }

    component GuideLink: InfoLabel {
        required property string label
        required property url destination
        textFormat: Text.RichText
        text: "<a href=\"" + destination + "\">" + label + "</a>"
    }

    ColumnLayout {
        id: content
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 24
        spacing: 16

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Image {
                Layout.preferredWidth: 30
                Layout.preferredHeight: 30
                Layout.alignment: Qt.AlignVCenter
                source: "qrc:/qml/NotationPluginHost/ReprisePreferencesSymbol.svg"
                sourceSize: Qt.size(60, 60)
                fillMode: Image.PreserveAspectFit
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 3

                InfoLabel {
                    text: root.word("Reprise Notation Plugin", "Plugin Reprise Notation")
                    font: Theme.headerBoldFont
                }
                InfoLabel {
                    text: root.word("Finale-inspired notation tools", "Strumenti di scrittura ispirati a Finale")
                    color: Theme.fontSecondaryColor
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            InfoLabel {
                text: root.word("Configure tools and Metatools", "Configura strumenti e Metatools")
                font: Theme.bodyBoldFont
            }
            InfoLabel {
                text: root.word("Preferences \u2192 Reprise Notation", "Preferenze \u2192 Reprise Notation")
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            InfoLabel {
                text: root.word("Enable or disable the plugin", "Attiva o disattiva il plugin")
                font: Theme.bodyBoldFont
            }
            InfoLabel {
                text: root.word("Extensions \u2192 Manage extensions", "Estensioni \u2192 Gestisci estensioni")
            }
        }

        SeparatorLine {}

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8

            GuideLink {
                label: root.word("User guide", "Manuale utente")
                destination: "https://github.com/emanuelecampilongo/reprise-notation/blob/main/reprise/docs/user-guide/README.md"
            }
            GuideLink {
                label: root.word("Developer guide", "Manuale per sviluppatori")
                destination: "https://github.com/emanuelecampilongo/reprise-notation/blob/main/reprise/docs/developers/README.md"
            }
        }

        FlatButton {
            id: okButton
            objectName: "reprisePluginInfoOk"
            Layout.alignment: Qt.AlignRight
            text: "OK"
            accentButton: true
            activeFocusOnTab: true
            Keys.onReturnPressed: root.closeInfo()
            Keys.onEnterPressed: root.closeInfo()
            onClicked: root.closeInfo()
        }
    }
}
