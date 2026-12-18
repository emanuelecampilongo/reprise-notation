// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.UiComponents as MuseControls

Item {
    id: root
    required property var scoreEdits
    required property var storage
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: textFor("Audition onset")
    readonly property bool bundleDialogResizable: false
    property bool played: false
    property bool attempted: false
    signal finished(bool applied)

    implicitWidth: 450
    implicitHeight: 225

    readonly property var italian: ({
        "Audition onset": "Ascolta l’attacco",
        "Hear the notes that begin together at the selected note or rest. Playback does not move and the mixer stays unchanged.": "Ascolta le note che attaccano insieme nel punto della nota o della pausa selezionata. La posizione di riproduzione e il mixer non cambiano.",
        "Selected staff": "Rigo selezionato",
        "All visible staves": "Tutti i righi visibili",
        "No preview available. Stop playback, check mute and solo, and select a note or rest in the main score.": "Anteprima non disponibile. Ferma la riproduzione, verifica mute e solo, poi seleziona una nota o una pausa nella partitura principale.",
        "Close": "Chiudi"
    })
    function textFor(text) { return /^it(?:[-_]|$)/i.test(languageTag) ? italian[text] || text : text }

    function audition(staffOnly) {
        attempted = true
        played = scoreEdits.auditionSelectedOnset(staffOnly, 160)
    }

    ColumnLayout {
        anchors.fill: parent
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.textFor("Hear the notes that begin together at the selected note or rest. Playback does not move and the mixer stays unchanged.")
        }
        RowLayout {
            Layout.fillWidth: true
            MuseControls.FlatButton {
                objectName: "auditionSelectedStaff"
                Layout.fillWidth: true
                text: root.textFor("Selected staff")
                onClicked: root.audition(true)
            }
            MuseControls.FlatButton {
                objectName: "auditionVisibleStaves"
                Layout.fillWidth: true
                text: root.textFor("All visible staves")
                onClicked: root.audition(false)
            }
        }
        Label {
            Layout.fillWidth: true
            visible: root.attempted && !root.played
            wrapMode: Text.WordWrap
            text: root.textFor("No preview available. Stop playback, check mute and solo, and select a note or rest in the main score.")
        }
        Item { Layout.fillHeight: true }
        MuseControls.FlatButton {
            Layout.alignment: Qt.AlignRight
            text: root.textFor("Close")
            onClicked: root.finished(false)
        }
    }
}
