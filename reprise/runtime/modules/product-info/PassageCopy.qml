// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Layouts
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi

ColumnLayout {
    id: root
    required property var scoreEdits
    required property var storage
    signal finished(bool applied)
    property string languageTag: Qt.locale().name
    readonly property bool filtered: scoreEdits.markingsOnly()
    readonly property string bundleDialogTitle: filtered ? textFor("Copy selected markings", "Copia indicazioni selezionate")
                                                          : textFor("Paste multiple copies", "Incolla copie multiple")
    readonly property var limits: filtered ? ({}) : scoreEdits.copyLimits()
    property bool down: false
    property int copies: 2
    readonly property int capacity: (down ? limits.below : limits.following) || 0
    readonly property int countLimit: Math.max(1, Math.min(32, capacity))
    readonly property int effectiveCopies: Math.max(1, Math.min(copies, countLimit))
    onCountLimitChanged: if (copies > countLimit) copies = countLimit
    property string status: ""
    implicitWidth: 450
    implicitHeight: (filtered ? 212 : 208) + (status.length > 0 ? 48 : 0)
    spacing: 12

    function textFor(en, it) { return /^it(?:[-_]|$)/i.test(languageTag) ? it : en; }

    RepriseUi.CheckToggle { id: articulations; visible: root.filtered; checked: true; text: root.textFor("Articulations", "Articolazioni"); onClicked: articulations.checked = !articulations.checked }
    RepriseUi.CheckToggle { id: dynamics; visible: root.filtered; checked: true; text: root.textFor("Dynamics", "Dinamiche"); onClicked: dynamics.checked = !dynamics.checked }
    RowLayout {
        visible: !root.filtered
        Layout.fillWidth: true
        MuseControls.StyledTextLabel { text: root.textFor("Number of copies", "Numero di copie") }
        Item { Layout.fillWidth: true }
        MuseControls.IncrementalPropertyControl {
            objectName: "targetCopyCount"
            Layout.preferredWidth: 152
            currentValue: root.effectiveCopies
            minValue: 1
            maxValue: root.countLimit
            decimals: 0
            step: 1
            navigation.accessible.name: root.textFor("Number of copies", "Numero di copie")
            onValueEdited: value => {
                if (Number.isFinite(value)) root.copies = Math.max(1, Math.min(root.countLimit, Math.round(value)))
                root.status = ""
            }
        }
    }
    RowLayout {
        visible: !root.filtered
        Layout.fillWidth: true
        MuseControls.StyledTextLabel { text: root.textFor("Direction", "Direzione") }
        Item { Layout.fillWidth: true }
        MuseControls.StyledDropdown {
            objectName: "targetCopyDirection"
            Layout.preferredWidth: 220
            model: [{text: root.textFor("Across measures", "Lungo le battute"), value: false},
                    {text: root.textFor("Down staves", "Nei righi sottostanti"), value: true}]
            currentIndex: root.down ? 1 : 0
            navigation.accessible.name: root.textFor("Direction", "Direzione")
            onActivated: (index, value) => {
                root.down = index === 1
                root.status = ""
            }
        }
    }
    MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        text: root.filtered
            ? root.textFor("Copy the selected markings at matching beats. Destination notes and rhythms are not replaced.",
                           "Copia le indicazioni sui battiti corrispondenti. Note e ritmo a destinazione non cambiano.")
            : root.textFor("Copies replace the destination music. Reprise will not add measures or staves.",
                           "Le copie sostituiscono la musica a destinazione. Reprise non aggiunge battute né righi.")
    }
    MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        visible: root.status.length > 0 || (!root.filtered && root.capacity === 0)
        text: root.status === "stale"
            ? root.textFor("The score, selection or shortcut profile has changed. Nothing was copied.",
                           "La partitura, la selezione o il profilo scorciatoie sono cambiati. Non è stato copiato nulla.")
            : root.status === "empty"
            ? root.textFor("No new markings matched the destination beats.", "Nessuna nuova indicazione corrisponde ai battiti di destinazione.")
            : root.textFor("The copies do not fit the destination. Nothing was changed.",
                           "Le copie non entrano nella destinazione. Non è stato cambiato nulla.")
    }
    Item { Layout.fillHeight: true }
    RowLayout {
        Layout.alignment: Qt.AlignRight
        RepriseUi.ActionButton { text: root.textFor("Cancel", "Annulla"); onClicked: root.finished(false) }
        RepriseUi.ActionButton {
            objectName: "confirmTargetCopy"
            text: "OK"
            accentButton: true
            enabled: root.filtered ? (articulations.checked || dynamics.checked) : root.capacity > 0
            onClicked: {
                root.status = root.filtered ? root.scoreEdits.copyFiltered(articulations.checked, dynamics.checked)
                                            : root.scoreEdits.copyMultiple(root.down, root.effectiveCopies);
                if (root.status === "applied") root.finished(true);
            }
        }
    }
}
