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
import QtQuick.Window
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.AppShell
import MuseScore.NotationScene
import MuseScore.Playback

Item {
    id: root

    property bool viewOnly: false

    NotationStatusBarModel {
        id: model
    }

    property NavigationSection navigationSection: NavigationSection {
        id: navSec
        name: "NotationStatusBar"
        enabled: root.enabled && root.visible
        order: 8
    }

    NavigationPanel {
        id: navPanel
        name: "NotationStatusBar"
        enabled: root.enabled && root.visible
        order: 0
        direction: NavigationPanel.Horizontal
        section: navSec
    }

    // Keep the exact accent as an edge, and use the smallest shade adjustment
    // needed for the native toolbar labels to remain readable.
    function linearChannel(value: real): real {
        return value <= 0.04045 ? value / 12.92
                               : Math.pow((value + 0.055) / 1.055, 2.4)
    }

    function luminance(color: color): real {
        return 0.2126 * linearChannel(color.r) + 0.7152 * linearChannel(color.g)
                + 0.0722 * linearChannel(color.b)
    }

    function contrast(a: real, b: real): real {
        return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05)
    }

    function statusSurface(accent: color, ink: color): color {
        // Small tolerance for rounding to display colors; the target is 4.5:1.
        const target = 4.55
        const inkLuminance = luminance(ink)
        if (contrast(luminance(accent), inkLuminance) >= target) {
            return accent
        }

        const towards = contrast(1, inkLuminance) > contrast(0, inkLuminance) ? 1 : 0
        let minWeight = 0
        let maxWeight = 1
        let result = Qt.rgba(towards, towards, towards, 1)
        for (let step = 0; step < 12; ++step) {
            const weight = (minWeight + maxWeight) / 2
            const channel = towards * weight
            const keep = 1 - weight
            const candidate = Qt.rgba(accent.r * keep + channel, accent.g * keep + channel,
                                      accent.b * keep + channel, 1)
            if (contrast(luminance(candidate), inkLuminance) >= target) {
                result = candidate
                maxWeight = weight
            } else {
                minWeight = weight
            }
        }
        return result
    }

    Rectangle {
        anchors.fill: parent
        color: root.statusSurface(ui.theme.accentColor, ui.theme.fontPrimaryColor)

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 2
            color: ui.theme.accentColor
        }
    }

    RowLayout {
        id: statusBarRow

        //! TODO: hiding of controls is disabled because there is a bug
        // Determination of the size of the window content works incorrectly
        readonly property int eps: 100
        //property int remainingSpace: Window.window ? Window.window.width - (viewModeControl.width + zoomControl.width + eps) : 0
        property int remainingSpace: 999999

        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 4

        height: parent.height

        spacing: 4

        PlaybackLoadingInfo {
            id: playbackLoadingInfo
            Layout.fillWidth: false

            property bool loading: false
            enabled: !root.viewOnly
            visible: enabled && loading

            onStarted: loading = true
            onFinished: loading = false
        }

        SeparatorLine { 
            Layout.leftMargin: 2
            Layout.rightMargin: 2
            orientation: Qt.Vertical
            visible: playbackLoadingInfo.visible 
        }

        StyledTextLabel {
            id: accessibiityInfo
            Layout.alignment: Qt.AlignVCenter
            Layout.fillWidth: true

            text: model.accessibilityInfo
            horizontalAlignment: Text.AlignLeft

            enabled: !root.viewOnly
            visible: !hiddenControlsMenuButton.visible
        }

        OnlineSoundsStatusView {
            id: onlineSoundsStatusView

            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            enabled: !root.viewOnly

            navigationPanel: navPanel
            navigationOrder: 1
        }

        SeparatorLine { orientation: Qt.Vertical; visible: workspaceControl.visible }

        FlatButton {
            id: workspaceControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            text: model.currentWorkspaceItem.title
            icon: IconCode.WORKSPACE
            orientation: Qt.Horizontal

            transparent: true
            enabled: !root.viewOnly
            visible: statusBarRow.remainingSpace > width + concertPitchControl.width

            navigation.panel: navPanel
            navigation.order: 2

            onClicked: {
                menuLoader.toggleOpened(model.currentWorkspaceItem.subitems)
            }

            StyledMenuLoader {
                id: menuLoader

                menuAnchorItem: root.Window.window ? root.Window.window.contentItem : null

                onHandleMenuItem: function(itemId) {
                    Qt.callLater(model.handleWorkspacesMenuItem, itemId)
                }
            }
        }

        SeparatorLine { orientation: Qt.Vertical; visible: concertPitchControl.visible }

        ConcertPitchControl {
            id: concertPitchControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            text: model.concertPitchItem.title
            icon: model.concertPitchItem.icon
            checked: model.concertPitchItem.checked
            enabled: model.concertPitchItem.enabled && !root.viewOnly
            visible: statusBarRow.remainingSpace > width

            navigation.panel: navPanel
            navigation.order: 3

            onToggleConcertPitchRequested: {
                model.toggleConcertPitch()
            }
        }

        SeparatorLine { orientation: Qt.Vertical }

        ViewModeControl {
            id: viewModeControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            currentViewMode: model.currentViewMode
            availableViewModeList: model.availableViewModeList

            navigation.panel: navPanel
            navigation.order: 4

            onChangeCurrentViewModeRequested: function(newViewMode) {
                model.setCurrentViewMode(newViewMode)
            }
        }

        ZoomControl {
            id: zoomControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            enabled: model.zoomEnabled
            currentZoomPercentage: model.currentZoomPercentage
            minZoomPercentage: model.minZoomPercentage()
            maxZoomPercentage: model.maxZoomPercentage()
            availableZoomList: model.availableZoomList

            navigationPanel: navPanel
            navigationOrderMin: 5

            onChangeZoomPercentageRequested: function(newZoomPercentage) {
                model.currentZoomPercentage = newZoomPercentage
            }

            onChangeZoomRequested: function(zoomId) {
                model.setCurrentZoom(zoomId)
            }

            onZoomInRequested: {
                model.zoomIn()
            }

            onZoomOutRequested: {
                model.zoomOut()
            }
        }

        SeparatorLine { orientation: Qt.Vertical; visible: hiddenControlsMenuButton.visible }

        MenuButton {
            id: hiddenControlsMenuButton

            Layout.alignment: Qt.AlignVCenter

            enabled: !root.viewOnly
            visible: !concertPitchControl.visible ||
                     !workspaceControl.visible

            navigation.panel: navPanel
            navigation.order: zoomControl.navigationOrderMax + 1

            menuModel: {
                var result = []

                if (!concertPitchControl.visible) {
                    result.push(model.concertPitchItem)
                }

                if (!workspaceControl.visible) {
                    result.push(model.currentWorkspaceItem)
                }

                return result
            }

            onHandleMenuItem: function(itemId) {
                model.handleMenuItem(itemId)
            }
        }
    }
}
