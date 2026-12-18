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
    readonly property bool bundleDialogResizable: false
    readonly property bool italian: /^it(?:[-_]|$)/i.test(Qt.locale().name)
    readonly property string bundleDialogTitle: italian ? "Battuta troppo lunga" : "Too many beats in the measure"
    readonly property var options: scoreEdits.summary
    readonly property var moveSummary: options.next || options.cascade
    property bool reviewRemoval: false
    implicitWidth: 470
    spacing: 10

    Label {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 450
        Layout.maximumWidth: 470
        wrapMode: Text.WordWrap
        text: root.reviewRemoval
            ? (root.italian ? "Le note o pause che iniziano sulla stanghetta o oltre verranno eliminate. Se un elemento attraversa la stanghetta, verrà accorciato. Le altre voci non cambiano."
                            : "Notes or rests starting at or beyond the barline will be deleted. An entry that crosses the barline will be shortened. Other voices are unchanged.")
            : (root.italian ? "L'inserimento supera la durata della battuta. Scegli come gestire le note e le pause eccedenti di questa voce."
                            : "The insertion exceeds the measure length. Choose how to handle the overflow in this voice.")
    }
    Label {
        visible: root.reviewRemoval || !!root.moveSummary
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 450
        Layout.maximumWidth: 470
        wrapMode: Text.WordWrap
        text: {
            if (root.reviewRemoval && root.options.trim) {
                const details = root.options.trim
                return root.italian ? "Elementi eliminati: %1. Accorciati: %2. Spostati: %3. Un solo Annulla ripristina la battuta."
                    .arg(details.removed).arg(details.shortened).arg(details.moved)
                    : "Entries deleted: %1. Shortened: %2. Moved: %3. One Undo restores the measure."
                    .arg(details.removed).arg(details.shortened).arg(details.moved)
            }
            const details = root.moveSummary
            if (!details) return ""
            return root.italian
                ? "Battute coinvolte: %1. Elementi spostati: %2. Divisioni alla stanghetta: %3."
                    .arg(details.measures).arg(details.moved).arg(details.split)
                : "Measures affected: %1. Entries moved: %2. Splits at barlines: %3."
                    .arg(details.measures).arg(details.moved).arg(details.split)
        }
    }
    MuseControls.FlatButton {
        visible: !root.reviewRemoval && !!root.options.trim
        text: root.italian ? "Esamina l'eliminazione…" : "Review deletion…"
        onClicked: root.reviewRemoval = true
    }
    RowLayout {
        Layout.alignment: Qt.AlignRight
        MuseControls.FlatButton {
            visible: root.reviewRemoval
            text: root.italian ? "Indietro" : "Back"
            onClicked: root.reviewRemoval = false
        }
        MuseControls.FlatButton {
            text: root.italian ? "Annulla" : "Cancel"
            onClicked: root.finished(false)
        }
        MuseControls.FlatButton {
            visible: !root.reviewRemoval && !!root.options.next
            text: root.italian ? "Sposta nella battuta successiva" : "Move into the next measure"
            onClicked: { if (root.scoreEdits.approve("next")) root.finished(true) }
        }
        MuseControls.FlatButton {
            visible: !root.reviewRemoval && !!root.options.cascade
            text: root.italian ? "Redistribuisci nelle battute successive" : "Keep moving into following measures"
            onClicked: { if (root.scoreEdits.approve("cascade")) root.finished(true) }
        }
        MuseControls.FlatButton {
            visible: root.reviewRemoval
            text: root.italian ? "Elimina le eccedenze" : "Delete overflow"
            onClicked: {
                if (root.reviewRemoval && root.scoreEdits.approve("trim")) root.finished(true)
            }
        }
    }
}
