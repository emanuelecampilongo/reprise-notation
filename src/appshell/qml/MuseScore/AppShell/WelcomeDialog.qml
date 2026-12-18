/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents
import MuseScore.AppShell

StyledDialogView {
    id: root
    objectName: "RepriseWelcomeDialog"

    title: openedFromHelp ? qsTrc("reprise/about", "About Reprise Notation") : welcomeHeading
    property bool openedFromHelp: false
    readonly property string welcomeHeading: qsTrc("reprise/welcome", "Welcome to Reprise Notation")
    contentWidth: Math.max(288, Math.min(868, content.Screen.desktopAvailableWidth - 48))
    contentHeight: Math.min(content.implicitHeight + 2 * padding, Math.max(208, content.Screen.desktopAvailableHeight - 60))
    // Include padding in the initial geometry used by native dialog centering.
    readonly property int padding: 24
    resizable: false

    onWindowChanged: {
        if (Qt.platform.os !== "windows" || !window) {
            return
        }

        // The layout can settle after the native window is created.
        // Keep it invisible until it has its final size and position.
        window.opacity = 0

        // Keep the native title bar and its controls except for maximize.
        const fixedFlags = (window.flags | Qt.CustomizeWindowHint | Qt.WindowTitleHint
                            | Qt.WindowSystemMenuHint | Qt.WindowCloseButtonHint
                            | Qt.WindowMinimizeButtonHint | Qt.MSWindowsFixedSizeDialogHint)
                           & ~Qt.WindowMaximizeButtonHint
        if (window.flags !== fixedFlags) {
            window.flags = fixedFlags
        }
    }

    function revealWindowsDialog() {
        const dialog = root.window
        if (!root.isOpened || !dialog) {
            return
        }

        const owner = root.parentWindow
        if (owner && owner.visible) {
            const x = Math.round(owner.x + (owner.width - dialog.width) / 2)
            const y = Math.round(owner.y + (owner.height - dialog.height) / 2)
            // Preserve a safe margin around the frame and the taskbar.
            const inset = 48
            if (x >= content.Screen.virtualX + inset
                    && x + dialog.width <= content.Screen.virtualX + content.Screen.width - inset) {
                dialog.x = x
            }
            if (y >= content.Screen.virtualY + inset
                    && y + dialog.height <= content.Screen.virtualY + content.Screen.height - inset) {
                dialog.y = y
            }
        }
        dialog.opacity = 1
    }

    onOpened: {
        if (Qt.platform.os === "windows") {
            Qt.callLater(root.revealWindowsDialog)
        }
    }

    onClosed: {
        if (Qt.platform.os === "windows" && window) {
            window.opacity = 0
        }
    }

    property bool settingWriteFailed: false
    readonly property string repository: "https://github.com/emanuelecampilongo/reprise-notation"
    readonly property string email: "info@emanuelecampilongo.com"
    readonly property url productSite: qsTrc("reprise/welcome", "https://emanuelecampilongo.com/en/software/reprise-notation/")

    WelcomeDialogModel { id: model }
    AboutModel { id: versionInfo }

    NavigationPanel {
        id: versionNavigation
        name: "WelcomeVersion"
        section: root.navigationSection
        order: 0
    }

    NavigationPanel {
        id: resourceNavigation
        name: "WelcomeResources"
        section: root.navigationSection
        order: 1
        direction: NavigationPanel.Vertical
    }

    NavigationPanel {
        id: footerNavigation
        name: "WelcomeFooter"
        section: root.navigationSection
        order: 2
        direction: NavigationPanel.Horizontal
    }

    component WelcomeLabel: StyledTextLabel {
        Layout.fillWidth: true
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignLeft
        verticalAlignment: Text.AlignTop
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }

    component CopyControl: FlatButton {
        id: button
        required property string value
        icon: IconCode.COPY
        navigation.accessible.name: toolTipTitle

        TextInput {
            id: clipboardInput
            visible: false
            readOnly: true
            text: button.value
        }

        onClicked: {
            clipboardInput.selectAll()
            clipboardInput.copy()
            clipboardInput.deselect()
        }
    }

    component WelcomeCard: Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 0
        radius: 8
        color: ui.theme.backgroundSecondaryColor
        border.color: ui.theme.strokeColor
        border.width: ui.theme.borderWidth
    }

    component ResourceLink: FlatButton {
        id: resourceButton
        required property url destination
        required property int resourceRow
        readonly property real labelWidth: Math.max(0, width - 36)

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredHeight: Math.max(ui.theme.defaultButtonSize, labelMetrics.contentHeight + 8)
        transparent: true
        navigation.panel: resourceNavigation
        navigation.row: resourceRow
        onClicked: Qt.openUrlExternally(destination)

        Text {
            id: labelMetrics
            visible: false
            width: resourceButton.labelWidth
            text: resourceButton.text
            font: resourceButton.textFont
            wrapMode: Text.Wrap
        }

        contentItem: Item {
            width: resourceButton.width
            height: linkLabel.implicitHeight

            WelcomeLabel {
                id: linkLabel
                x: 8
                width: resourceButton.labelWidth
                text: resourceButton.text
                font: resourceButton.textFont
                color: ui.theme.accentColor
            }

            StyledTextLabel {
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                text: "\u2197"
                color: ui.theme.accentColor
            }
        }
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: 16

        StyledFlickable {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.preferredHeight: scrollBody.implicitHeight + 4
            clip: true
            contentHeight: scrollBody.implicitHeight + 4
            contentWidth: width
            flickableDirection: Flickable.VerticalFlick

            ColumnLayout {
                id: scrollBody
                width: parent.width - 12
                spacing: 18

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 16

                    Image {
                        Layout.preferredWidth: 62
                        Layout.preferredHeight: 62
                        Layout.alignment: Qt.AlignTop
                        source: "qrc:/resources/appIcon.png"
                        sourceSize: Qt.size(128, 128)
                        fillMode: Image.PreserveAspectFit
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 4

                        WelcomeLabel {
                            text: root.welcomeHeading
                            font: ui.theme.titleBoldFont
                        }

                        WelcomeLabel {
                            text: "You already know the score."
                            color: ui.theme.fontSecondaryColor
                            font: ui.theme.largeBodyFont
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6

                            WelcomeLabel {
                                Layout.fillWidth: false
                                Layout.minimumWidth: 0
                                text: qsTrc("reprise/welcome", "Version %1").arg(versionInfo.repriseProductVersion())
                                color: ui.theme.fontSecondaryColor
                            }

                            CopyControl {
                                objectName: "repriseWelcomeCopyVersion"
                                value: versionInfo.repriseProductVersion()
                                toolTipTitle: qsTrc("reprise/about", "Copy version")
                                navigation.panel: versionNavigation
                                navigation.row: 0
                                transparent: true
                            }

                            Item { Layout.fillWidth: true }
                        }
                    }
                }

                GridLayout {
                    id: panels
                    Layout.fillWidth: true
                    columns: width >= 600 ? 2 : 1
                    columnSpacing: 14
                    rowSpacing: 14

                    WelcomeCard {
                        Layout.preferredWidth: 420
                        implicitHeight: projectBody.implicitHeight + 36

                        ColumnLayout {
                            id: projectBody
                            x: 18
                            y: 18
                            width: parent.width - 36
                            spacing: 12

                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "The project")
                                font: ui.theme.headerBoldFont
                            }
                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "Developed by Emanuele Campilongo")
                                color: ui.theme.accentColor
                                font: ui.theme.bodyBoldFont
                            }
                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "Reprise Notation is an independent, open-source project based on MuseScore Studio. It recreates the workflow familiar to Finale users.")
                            }

                            SeparatorLine {
                                Layout.fillWidth: true
                                Layout.topMargin: 2
                            }

                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "How it works")
                                font: ui.theme.largeBodyBoldFont
                            }
                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "Reprise extends the architecture of MuseScore Studio with new APIs that support the plugin's tools. This separation makes it easier to update Reprise as the underlying application evolves.")
                            }
                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "If equivalent APIs become available in the future, the plugin can be adapted to work in MuseScore Studio without Reprise.")
                            }
                        }
                    }

                    WelcomeCard {
                        Layout.preferredWidth: 330
                        implicitHeight: resourcesBody.implicitHeight + 36

                        ColumnLayout {
                            id: resourcesBody
                            x: 18
                            y: 18
                            width: parent.width - 36
                            spacing: 8

                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "Resources and feedback")
                                font: ui.theme.headerBoldFont
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 0

                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "Reprise website")
                                    resourceRow: 0
                                    destination: root.productSite
                                }
                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "User guide")
                                    resourceRow: 1
                                    destination: root.repository + "/blob/main/reprise/docs/user-guide/README.md"
                                }
                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "Developer guide")
                                    resourceRow: 2
                                    destination: root.repository + "/blob/main/reprise/docs/developers/README.md"
                                }
                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "Source code on GitHub")
                                    resourceRow: 3
                                    destination: root.repository
                                }
                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "Emanuele Campilongo's website")
                                    resourceRow: 4
                                    destination: "https://emanuelecampilongo.com/"
                                }
                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "Privacy policy")
                                    resourceRow: 5
                                    destination: root.repository + "/blob/main/reprise/docs/privacy/PRIVACY.md"
                                }
                                ResourceLink {
                                    text: qsTrc("reprise/welcome", "Licenses")
                                    resourceRow: 6
                                    destination: root.repository + "/blob/main/LICENSE.txt"
                                }
                            }

                            SeparatorLine { Layout.fillWidth: true }

                            WelcomeLabel {
                                text: qsTrc("reprise/welcome", "Reprise is updated regularly. Feedback and suggestions help prioritize improvements.")
                                color: ui.theme.fontSecondaryColor
                            }

                            Rectangle {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                implicitHeight: emailRow.implicitHeight + 16
                                radius: 4
                                color: ui.theme.backgroundPrimaryColor
                                border.color: ui.theme.strokeColor
                                border.width: ui.theme.borderWidth

                                RowLayout {
                                    id: emailRow
                                    width: parent.width - 16
                                    x: 8
                                    y: 8
                                    spacing: 8

                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 0
                                        spacing: 4

                                        WelcomeLabel {
                                            text: qsTrc("reprise/welcome", "Feedback email")
                                            font: ui.theme.bodyBoldFont
                                        }
                                        WelcomeLabel { text: root.email }
                                    }

                                    CopyControl {
                                        objectName: "repriseWelcomeCopyEmail"
                                        value: root.email
                                        toolTipTitle: qsTrc("reprise/welcome", "Copy email address")
                                        navigation.panel: resourceNavigation
                                        navigation.row: 7
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        SeparatorLine { Layout.fillWidth: true }

        GridLayout {
            id: footerGrid
            Layout.fillWidth: true
            columns: root.openedFromHelp || width >= 410 ? 2 : 1
            columnSpacing: 16
            rowSpacing: 10

            CheckBox {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                text: qsTrc("reprise/welcome", "Don’t show again at startup")
                visible: !root.openedFromHelp
                checked: !model.repriseShowOnStartup
                navigation.panel: footerNavigation
                navigation.column: 0
                // Muse.UiComponents CheckBox emits clicked without toggling checked.
                onClicked: root.settingWriteFailed = !model.setRepriseShowOnStartup(checked)
            }

            Item {
                visible: root.openedFromHelp
                Layout.fillWidth: true
            }

            FlatButton {
                Layout.alignment: Qt.AlignRight
                Layout.fillWidth: !root.openedFromHelp && footerGrid.columns === 1
                text: root.openedFromHelp ? qsTrc("reprise/welcome", "Close") : qsTrc("reprise/welcome", "Get started")
                accentButton: !root.openedFromHelp
                navigation.panel: footerNavigation
                navigation.column: 1
                onClicked: {
                    if (!root.openedFromHelp) {
                        model.finishRepriseWelcome()
                    }
                    root.hide()
                }
            }
        }

        WelcomeLabel {
            visible: !root.openedFromHelp && root.settingWriteFailed
            text: qsTrc("reprise/welcome", "Could not save the Reprise Welcome setting.")
        }
    }
}
