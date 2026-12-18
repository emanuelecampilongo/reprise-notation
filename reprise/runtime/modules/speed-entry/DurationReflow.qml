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
    readonly property string bundleDialogTitle: tr("Extend across barlines", "Allunga oltre la stanghetta")
    readonly property bool bundleDialogResizable: false
    readonly property int denominator: Math.pow(2, duration.currentIndex)
    readonly property var plan: scoreEdits.previewSelectedDurationReflow(1, denominator, dotted.checked ? 1 : 0)
    property string status: ""
    implicitWidth: 450
    spacing: 10

    function tr(en, it) { return /^it(?:[-_]|$)/i.test(languageTag) ? it : en; }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.tr("Choose the new duration. Later entries in this voice may move; the other voices do not.",
                      "Scegli la nuova durata. Le note e le pause successive di questa voce possono spostarsi; le altre voci non cambiano.")
    }
    ComboBox {
        id: duration
        objectName: "durationReflowValue"
        Layout.fillWidth: true
        currentIndex: 2
        model: ["1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/64"]
        onActivated: root.status = ""
    }
    MuseControls.CheckBox {
        id: dotted
        text: root.tr("Dotted", "Con punto")
        onClicked: { checked = !checked; root.status = "" }
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.status.length
              ? root.tr("The edit could not be applied. Nothing changed.", "Modifica non applicata. Non è stato cambiato nulla.")
              : root.plan.measures
                ? root.tr("Measures: %1. Entries moved: %2. Entries split: %3. One Undo reverses the edit.",
                          "Misure: %1. Elementi spostati: %2. Elementi divisi: %3. Un solo Annulla ripristina la situazione precedente.")
                  .arg(root.plan.measures).arg(root.plan.moved).arg(root.plan.split)
                : root.tr("This duration cannot be extended across the barline in the current selection.",
                          "Con la selezione attuale non è possibile allungare questa durata oltre la stanghetta.")
    }
    RowLayout {
        Layout.alignment: Qt.AlignRight
        MuseControls.FlatButton { text: root.tr("Cancel", "Annulla"); onClicked: root.finished(false) }
        MuseControls.FlatButton {
            text: root.tr("Extend and reflow", "Allunga e ridistribuisci")
            enabled: !!root.plan.measures && !root.status.length
            onClicked: {
                root.status = root.scoreEdits.applySelectedDurationReflow(1, root.denominator, dotted.checked ? 1 : 0)
                if (root.status === "applied") root.finished(true)
            }
        }
    }
}
