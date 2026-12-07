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

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.AppShell

StyledDialogView {
    id: root

    title: qsTrc("reprise/welcome", "Benvenuti in Reprise Notation")
    contentWidth: 480
    contentHeight: content.implicitHeight
    margins: 24

    RepriseIntroduction { id: introduction }
    WelcomeDialogModel { id: model }

    ColumnLayout {
        id: content
        width: parent.width
        spacing: 16

        Image {
            source: "qrc:/resources/repriseAppIcon.svg"
            Layout.preferredWidth: 64
            Layout.preferredHeight: 64
            sourceSize: Qt.size(128, 128)
            Layout.alignment: Qt.AlignHCenter
        }

        StyledTextLabel {
            Layout.fillWidth: true
            textFormat: Text.RichText
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: introduction.description + qsTrc("reprise/welcome",
                "<p>Il progetto è gratuito, open source e curato da un singolo sviluppatore. Per saperne di più, dai un'occhiata al menu \"Aiuto\" del programma.</p>")
        }

        CheckBox {
            text: qsTrc("appshell/welcome", "Don’t show welcome dialog on startup")
            checked: !model.showOnStartup
            navigation.panel: NavigationPanel {
                name: "WelcomeOptions"
                section: root.navigationSection
                order: 0
            }
            onClicked: model.showOnStartup = !model.showOnStartup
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
