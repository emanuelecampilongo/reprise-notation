// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.UiComponents as MuseControls

ColumnLayout {
    id: root
    required property var scoreEdits
    required property var storage
    signal finished(bool applied)
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: textFor("Copy selected passage", "Copia il passaggio selezionato")
    readonly property bool bundleDialogResizable: false
    readonly property var limits: scoreEdits.selectedRangeCopyLimits()
    readonly property bool down: direction.currentIndex === 1
    readonly property int capacity: (down ? limits.below : limits.following) || 0
    property string status: ""
    implicitWidth: 475
    spacing: 10

    function textFor(en, it) { return /^it(?:[-_]|$)/i.test(languageTag) ? it : en; }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.textFor("Select at least two complete measures in the main score. Copies go immediately after the selection or onto the staves directly below.",
                           "Seleziona almeno due misure complete nella partitura principale. Le copie vanno subito dopo la selezione o nei pentagrammi subito sotto.")
    }
    ComboBox {
        id: direction
        objectName: "copyPassageDirection"
        Layout.fillWidth: true
        model: [root.textFor("Following measures", "Misure successive"),
                root.textFor("Staves below", "Pentagrammi sottostanti")]
    }
    RowLayout {
        Label { text: root.textFor("Copies", "Copie") }
        SpinBox {
            id: count
            objectName: "copyPassageCount"
            from: 1
            to: Math.max(1, root.capacity)
            value: 1
            editable: true
        }
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.textFor("Copy replaces music in the destination. One Undo reverses all copies.", "La copia sostituisce la musica a destinazione. Un solo Annulla annulla tutte le copie.")
    }
    Label {
        Layout.fillWidth: true
        visible: root.capacity === 0 || root.status.length > 0
        wrapMode: Text.WordWrap
        text: root.status === "stale"
              ? root.textFor("The selection changed. Open the dialog again.", "La selezione è cambiata. Riapri la finestra.")
              : root.capacity === 0
              ? root.textFor("No space for a copy in this direction.", "Non c’è spazio per una copia in questa direzione.")
              : root.textFor("The destination is incompatible; nothing changed.", "La destinazione non è compatibile. Non è stato modificato nulla.")
    }
    RowLayout {
        Layout.alignment: Qt.AlignRight
        MuseControls.FlatButton { text: root.textFor("Cancel", "Annulla"); onClicked: root.finished(false) }
        MuseControls.FlatButton {
            text: root.textFor("Copy and replace", "Copia e sostituisci")
            enabled: root.capacity > 0
            onClicked: {
                root.status = root.scoreEdits.copySelectedRange(root.down ? "below" : "following", count.value)
                if (root.status === "applied") root.finished(true)
            }
        }
    }
}
