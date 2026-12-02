// SPDX-License-Identifier: GPL-3.0-only

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents
import Muse.GraphicalEffects
import Reprise.Product as Reprise

Item {
    id: root
    property NavigationSection navigationSection
    property int navigationOrderStart
    implicitWidth: commands.implicitWidth + 12
    implicitHeight: 64

    Reprise.ClefToolModel {
        id: tool
        Component.onCompleted: init()
    }

    NavigationPanel {
        id: toolNavigation
        name: "RepriseTools"
        section: root.navigationSection
        order: root.navigationOrderStart
        direction: NavigationPanel.Horizontal
    }

    component RepriseToolButton: FlatButton {
        id: button
        required property url glyph
        required property string labelText
        transparent: !accentButton

        width: 88
        margins: 4
        height: 62
        navigation.panel: toolNavigation

        contentItem: ColumnLayout {
            spacing: 2

            Item {
                Layout.preferredWidth: 26
                Layout.preferredHeight: 26
                Layout.alignment: Qt.AlignHCenter

                Image {
                    id: glyphImage
                    anchors.fill: parent
                    source: button.glyph
                    sourceSize.width: 32
                    sourceSize.height: 32
                    fillMode: Image.PreserveAspectFit
                    visible: false
                }

                EffectColorOverlay {
                    anchors.fill: parent
                    source: glyphImage
                    color: button.iconColor
                }
            }

            StyledTextLabel {
                Layout.fillWidth: true
                Layout.preferredHeight: 28
                text: button.labelText
                font.family: button.textFont.family
                font.pixelSize: 11
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideNone
            }
        }
    }

    Row {
        id: commands

        x: 6
        anchors.verticalCenter: parent.verticalCenter
        spacing: 4

        RepriseToolButton {
            text: "Cambia chiave"
            labelText: "Cambia\nchiave"
            glyph: "change_clef.svg"
            visible: tool.buttonEnabled
            accentButton: tool.active
            navigation.order: 0
            onClicked: tool.toggle()
        }

        RepriseToolButton {
            text: "Cambia tonalità"
            labelText: "Cambia\ntonalità"
            glyph: "key_signature.svg"
            visible: tool.keyButtonEnabled
            accentButton: tool.keyActive
            navigation.order: 1
            onClicked: tool.toggleKey()
        }

        RepriseToolButton {
            text: "Cambia indicazioni metriche"
            labelText: "Cambia indicazioni\nmetriche"
            width: 118
            glyph: "time_signature.svg"
            visible: tool.timeButtonEnabled
            accentButton: tool.timeActive
            navigation.order: 2
            onClicked: tool.toggleTime()
        }

        RepriseToolButton {
            text: "Smart Shape"
            labelText: "Smart Shape"
            glyph: "smart_shape.svg"
            visible: tool.smartButtonEnabled
            accentButton: tool.smartActive
            navigation.order: 3
            onClicked: tool.toggleSmart()
        }
    }
}
