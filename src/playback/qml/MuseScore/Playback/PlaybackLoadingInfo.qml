/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
import QtQuick.Controls.Basic as Basic

import Muse.Ui

import MuseScore.Playback
import Muse.UiComponents

RowLayout {
    id: root

    signal started()
    signal finished()

    PlaybackLoadingModel {
        id: model

        onStarted: {
            root.started()
        }

        onFinished: {
            root.finished()
        }
    }

    Component.onCompleted: {
        model.load()
    }

    spacing: 12

    Basic.ProgressBar {
        id: progress
        Layout.alignment: Qt.AlignVCenter
        Layout.preferredWidth: 160
        Layout.preferredHeight: 14

        from: 0
        to: model.totalProgress
        value: model.currentProgress
        padding: 2

        background: Rectangle {
            color: ui.theme.accentColor
            radius: 3
            border.color: "#66000000"
        }

        contentItem: Item {
            clip: true
            Rectangle {
                x: progress.mirrored ? parent.width - width : 0
                width: parent.width * progress.position
                height: parent.height
                radius: 2
                color: "white"
            }
        }
    }

    StyledTextLabel {
        Layout.alignment: Qt.AlignVCenter
        Layout.fillWidth: true

        text: model.progressTitle
        color: "white"
        style: Text.Outline
        styleColor: "#a6000000"
        verticalAlignment: Text.AlignVCenter
        horizontalAlignment: Text.AlignLeft
    }
}
