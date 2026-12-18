// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi

ColumnLayout {
    id: root
    required property var scoreEdits
    required property var storage
    readonly property bool italian: /^it(?:[-_]|$)/i.test(Qt.locale().name)
    readonly property string bundleDialogTitle: word("Persistent articulation", "Articolazione persistente")
    readonly property bool bundleDialogResizable: false
    implicitWidth: 430
    implicitHeight: 290
    spacing: 10
    signal finished(bool applied)

    function word(en, it) { return italian ? it : en }
    function select(code) { if (scoreEdits.choose(code)) finished(true) }

    FontLoader { id: notationFont; source: "qrc:/fonts/leland/Leland.otf" }

    MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignLeft
        text: root.word("Choose an articulation for the notes you enter next.",
                        "Scegli l'articolazione per le prossime note.")
    }

    GridLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        columns: 2
        columnSpacing: 8
        rowSpacing: 5
        Repeater {
            model: [
                ["articAccentAbove", "\uE4A0", "Accent", "Accento"],
                ["articTenutoAbove", "\uE4A4", "Tenuto", "Tenuto"],
                ["articStaccatoAbove", "\uE4A2", "Staccato", "Staccato"],
                ["articMarcatoAbove", "\uE4AC", "Marcato", "Marcato"],
                ["articTenutoStaccatoAbove", "\uE4B2", "Tenuto-staccato", "Tenuto-staccato"],
                ["articAccentStaccatoAbove", "\uE4B0", "Accent-staccato", "Accento-staccato"],
                ["articTenutoAccentAbove", "\uE4B4", "Accent-tenuto", "Accento-tenuto"],
                ["articMarcatoStaccatoAbove", "\uE4AE", "Marcato-staccato", "Marcato-staccato"],
                ["articStaccatissimoAbove", "\uE4A6", "Staccatissimo", "Staccatissimo"],
                ["stringsHarmonic", "\uE614", "Natural harmonic", "Armonico naturale"]
            ]
            RepriseUi.ActionButton {
                id: action
                required property var modelData
                Layout.fillWidth: true
                text: root.word(modelData[2], modelData[3])
                onClicked: root.select(modelData[0])
                contentItem: Component {
                    RowLayout {
                        spacing: 8
                        MuseControls.StyledTextLabel {
                            text: action.modelData[1]
                            font.family: notationFont.name
                            font.pixelSize: 20
                            Accessible.ignored: true
                        }
                        MuseControls.StyledTextLabel { text: action.text }
                    }
                }
            }
        }
    }

    RepriseUi.ActionButton {
        Layout.alignment: Qt.AlignRight
        text: root.word("Cancel", "Annulla")
        onClicked: root.finished(false)
    }
}
