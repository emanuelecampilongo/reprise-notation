// SPDX-License-Identifier: GPL-3.0-only

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents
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

    FontLoader {
        id: musicFont
        source: "qrc:/fonts/leland/Leland.otf"
    }

    component RepriseToolButton: FlatButton {
        id: button
        required property var musicParts
        property bool repeatBars: false
        property bool changeArrows: false
        property bool staff: false
        property bool smartArc: false
        required property string labelText
        transparent: !accentButton

        width: 88
        margins: 4
        height: 62
        navigation.panel: toolNavigation

        contentItem: ColumnLayout {
            spacing: 2

            Item {
                id: iconBox
                Layout.preferredWidth: 44
                Layout.preferredHeight: 26
                Layout.alignment: Qt.AlignHCenter

                Canvas {
                    id: decoration
                    anchors.fill: parent
                    visible: button.changeArrows || button.staff || button.smartArc
                    property color ink: button.iconColor
                    onInkChanged: requestPaint()
                    onVisibleChanged: requestPaint()

                    onPaint: {
                        const ctx = getContext("2d")
                        ctx.reset()
                        ctx.clearRect(0, 0, width, height)
                        ctx.strokeStyle = ink
                        ctx.lineJoin = "round"
                        ctx.lineCap = "round"

                        if (button.staff) {
                            ctx.globalAlpha = 0.26
                            ctx.lineWidth = 0.7
                            ctx.beginPath()
                            for (let i = 0; i < 5; i++) {
                                const y = 7 + 3 * i
                                ctx.moveTo(5, y)
                                ctx.lineTo(27, y)
                            }
                            ctx.stroke()
                        }

                        if (button.changeArrows) {
                            ctx.globalAlpha = 0.76
                            ctx.lineWidth = 1.3
                            ctx.beginPath()
                            ctx.moveTo(30, 16)
                            ctx.lineTo(40, 16)
                            ctx.lineTo(36.8, 12.8)
                            ctx.moveTo(40, 16)
                            ctx.lineTo(36.8, 19.2)
                            ctx.moveTo(40, 22)
                            ctx.lineTo(30, 22)
                            ctx.lineTo(33.2, 18.8)
                            ctx.moveTo(30, 22)
                            ctx.lineTo(33.2, 25.2)
                            ctx.stroke()
                        }

                        if (button.smartArc) {
                            // Stop the curve at the grips so their centres stay uncluttered.
                            ctx.globalAlpha = 1
                            ctx.lineWidth = 2.25
                            ctx.beginPath()
                            ctx.moveTo(7, 19.5)
                            ctx.bezierCurveTo(14.5, 6, 27, 2, 36.5, 10.1)
                            ctx.stroke()
                            ctx.globalAlpha = 0.78
                            ctx.lineWidth = 1.2
                            ctx.strokeRect(2.5, 20, 5, 5)
                            ctx.strokeRect(36.5, 9.5, 5, 5)
                        }
                    }
                }

                Repeater {
                    model: button.musicParts

                    delegate: Item {
                        id: part
                        required property var modelData
                        anchors.fill: iconBox
                        visible: musicFont.status === FontLoader.Ready

                        // Fit the engraved outline, not the baseline or advance width.
                        TextMetrics {
                            id: sizing
                            text: part.modelData.glyph
                            font.family: musicFont.name
                            font.pixelSize: 32
                        }

                        TextMetrics {
                            id: ink
                            text: mark.text
                            font: mark.font
                        }

                        Text {
                            id: mark
                            text: part.modelData.glyph
                            font.family: musicFont.name
                            font.pixelSize: Math.max(1, Math.floor(32 * Math.min(
                                part.modelData.w / Math.max(1, sizing.tightBoundingRect.width),
                                part.modelData.h / Math.max(1, sizing.tightBoundingRect.height))))
                            color: button.iconColor
                            x: (part.width - ink.tightBoundingRect.width) / 2 - ink.tightBoundingRect.x + (part.modelData.dx ?? 0)
                            y: (part.height - ink.tightBoundingRect.height) / 2 - baselineOffset - ink.tightBoundingRect.y + (part.modelData.dy ?? 0)
                        }
                    }
                }

                Item {
                    visible: button.repeatBars
                    anchors.fill: parent

                    // Use a single icon box so neither stave line can shift or clip.
                    Rectangle { x: 22; y: 1; width: 2; height: 24; color: button.iconColor }
                    Rectangle { x: 27; y: 1; width: 4; height: 24; color: button.iconColor }

                    Rectangle { x: 13; y: 7; width: 4; height: 4; radius: 2; color: button.iconColor }
                    Rectangle { x: 13; y: 15; width: 4; height: 4; radius: 2; color: button.iconColor }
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
            text: qsTrc("reprise/clef", "Change Clef")
            labelText: qsTrc("reprise/clef", "Change\nClef")
            musicParts: [{ glyph: "\uE050", w: 16, h: 25, dx: -8 }] // G clef
            changeArrows: true
            visible: tool.buttonEnabled
            accentButton: tool.active
            navigation.order: 0
            onClicked: tool.toggle()
        }

        RepriseToolButton {
            text: qsTrc("reprise/key", "Change Key Signature")
            labelText: qsTrc("reprise/key", "Change Key\nSignature")
            musicParts: [{ glyph: "\uE262", w: 8, h: 17, dx: -12, dy: -2 },
                         { glyph: "\uE262", w: 8, h: 17, dx: -3, dy: 2 }]
            changeArrows: true
            staff: true
            visible: tool.keyButtonEnabled
            accentButton: tool.keyActive
            navigation.order: 1
            onClicked: tool.toggleKey()
        }

        RepriseToolButton {
            text: qsTrc("reprise/toolbar", "Change Time Signature")
            labelText: qsTrc("reprise/time", "Change Time\nSignature")
            width: 118
            musicParts: [{ glyph: "\uE084", w: 11, h: 10, dx: -8, dy: -5.5 },
                         { glyph: "\uE084", w: 11, h: 10, dx: -8, dy: 5.5 }]
            changeArrows: true
            visible: tool.timeButtonEnabled
            accentButton: tool.timeActive
            navigation.order: 2
            onClicked: tool.toggleTime()
        }

        RepriseToolButton {
            text: "Smart Shape"
            labelText: "Smart Shape"
            musicParts: []
            smartArc: true
            visible: tool.smartButtonEnabled
            accentButton: tool.smartActive
            navigation.order: 3
            onClicked: tool.toggleSmart()
        }

        RepriseToolButton {
            text: qsTrc("reprise/articulation", "Articulations")
            labelText: text
            // B2: staccato and tenuto above, marcato and fermata below.
            musicParts: [{ glyph: "\uE4A2", w: 5, h: 5, dx: -8, dy: -6.5 },
                         { glyph: "\uE4A4", w: 11, h: 3, dx: 8, dy: -6.5 },
                         { glyph: "\uE4AC", w: 11, h: 9, dx: -8, dy: 6 },
                         { glyph: "\uE4C0", w: 14, h: 9, dx: 8, dy: 6 }]
            visible: tool.articulationButtonEnabled
            accentButton: tool.articulationActive
            navigation.order: 4
            onClicked: tool.toggleArticulation()
        }

        RepriseToolButton {
            text: qsTrc("reprise/expression", "Expressions")
            labelText: text
            musicParts: [{ glyph: "\uE52F", w: 23, h: 22 }] // fortissimo
            visible: tool.expressionButtonEnabled
            accentButton: tool.expressionActive
            navigation.order: 5
            onClicked: tool.toggleExpression()
        }

        RepriseToolButton {
            text: qsTrc("reprise/repeats", "Repeats")
            labelText: text
            musicParts: []
            repeatBars: true
            visible: tool.repeatButtonEnabled
            accentButton: tool.repeatActive
            navigation.order: 6
            onClicked: tool.toggleRepeat()
        }
    }
}
