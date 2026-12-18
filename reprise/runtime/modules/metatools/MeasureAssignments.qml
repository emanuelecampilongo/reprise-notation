// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "../shared-ui/MeasureMetaPolicy.js" as Policy

ColumnLayout {
    id: root
    required property var clefStorage
    required property var meterStorage
    required property var keyStorage
    property bool italian: false
    property string context: "clef"
    property string selectedKey: ""
    property var snapshot: ({})
    property bool rejected: false
    property int resetGeneration: 0
    onResetGenerationChanged: refresh()
    readonly property var port: context === "clef" ? clefStorage : context === "meter" ? meterStorage : keyStorage
    readonly property bool editable: typeof snapshot.revision === "string"
    readonly property var options: [{text: word("Unassigned", "Non assegnato"), value: ""}].concat(Policy.options(context, italian))
    readonly property var assignedSlots: Object.assign({}, snapshot.value, {measureMetatoolsEnabled: true})
    readonly property string binding: Policy.boundId(context, selectedKey, assignedSlots)
    readonly property string gesture: context === "clef" ? word("Hold + click", "Tieni premuto + clic")
                                                        : word("Hold + double-click", "Tieni premuto + doppio clic")
    readonly property var rows: Policy.keys().split("").map(key => {
        const id = Policy.boundId(context, key, assignedSlots);
        return {key, id, label: options.find(option => option.value === id)?.text || ""};
    }).filter(row => !onlyAssigned.checked || row.id)
    spacing: 6

    function word(en, it) { return italian ? it : en; }
    function refresh() { snapshot = port?.read() ?? ({}); }
    function save(value) {
        if (!editable || !value) return;
        rejected = !port.compareAndSet(snapshot.revision, value);
        refresh();
    }
    function assign(key, value) { save(Policy.assignment(context, key, value, snapshot.value)); }
    function edit(key) {
        selectedKey = key;
        assignmentLoader.active = true;
        assignmentLoader.item.edit(key, Policy.boundId(context, key, assignedSlots));
    }
    onContextChanged: { selectedKey = ""; rejected = false; refresh(); }
    Component.onCompleted: refresh()

    RowLayout {
        Layout.fillWidth: true
        RepriseUi.CheckToggle {
            text: root.word("Use assigned keys in this tool", "Usa i tasti assegnati in questo strumento")
            enabled: root.editable
            checked: root.snapshot.value?.measureMetatoolsEnabled !== false
            onClicked: {
                const next = Object.assign({}, root.snapshot.value);
                if (checked) next.measureMetatoolsEnabled = false;
                else delete next.measureMetatoolsEnabled;
                root.save(next);
            }
        }
        Item { Layout.fillWidth: true }
        RepriseUi.CheckToggle {
            id: onlyAssigned
            checked: true
            text: root.word("Only assigned", "Solo assegnati")
            onClicked: checked = !checked
        }
    }

    MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
        font.italic: true
        color: ui.theme.fontSecondaryColor
        text: root.word("With the matching tool active, hold the key and click for a clef, or double-click for a time or key signature. Double-click a row to edit it; turn off Only assigned to see available keys.",
                        "Con lo strumento corrispondente attivo, tieni premuto il tasto e fai clic per la chiave, oppure doppio clic per metro e tonalità. Fai doppio clic su una riga per modificarla; disattiva «Solo assegnati» per vedere i tasti liberi.")
    }

    RepriseUi.PreferenceTable {
        objectName: "measureMetatoolsAssignmentTable"
        Layout.fillWidth: true
        Layout.preferredHeight: 224
        italian: root.italian
        editable: root.editable
        selectedKey: root.selectedKey
        rows: root.rows.map(row => ({
            token: row.key, key: row.key,
            label: row.label || root.word("Unassigned", "Non assegnato"),
            context: row.id ? root.gesture : "",
            modified: Object.prototype.hasOwnProperty.call(root.snapshot.value?.measureMetatools || {}, row.key),
            removable: !!row.id
        }))
        onSelected: token => root.selectedKey = token
        onEditRequested: token => root.edit(token)
        onActionRequested: (action, token) => root.assign(token,
            action === "remove" ? "" : Policy.boundId(root.context, token, {}))

        // The dialog loader must not add another row to this layout.
        Loader {
            id: assignmentLoader
            active: false
            sourceComponent: RepriseUi.ChoiceAssignmentDialog {
                italian: root.italian
                supportedKeys: Policy.keys().split("")
                functionChoices: root.options
                functionForKey: key => Policy.boundId(root.context, key, root.assignedSlots)
                onApplied: (from, to, value) => root.save(Policy.moveAssignment(root.context, from, to, value, root.snapshot.value))
            }
        }
    }

    MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        visible: root.rejected
        text: root.word("The assignment could not be saved.", "Non è stato possibile salvare l'assegnazione.")
        wrapMode: Text.WordWrap
    }
}
