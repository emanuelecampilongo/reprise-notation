// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "policy.js" as Policy
import "strings.js" as Localize

Item {
    id: root

    // Provided by the scoped plugin host, not by the application's Preferences.
    required property var storage
    // Bundle dictionaries can be swapped with the effective application locale.
    property var strings: ({})
    property string languageTag: Qt.locale().name
    signal finished(bool applied)
    signal shortcutsRequested()
    property bool shortcutNavigationAvailable: false
    property var initialDraft: ({})
    readonly property bool draftChanged: {
        const keys = Object.keys(draft)
        return keys.length !== Object.keys(initialDraft).length
            || keys.some(key => initialDraft[key] !== draft[key])
    }

    implicitWidth: 560
    implicitHeight: externalContext ? content.implicitHeight : 470

    readonly property string title: textFor("Configure Metatools")
    property string context: "A"
    property string externalContext: ""
    onExternalContextChanged: if (session && externalContext) chooseContext(externalContext)
    signal assignmentsChanged()
    function editDraft(callback) {
        if (!session || !callback(session)) return;
        if (externalContext) {
            if (!session.apply()) { conflict = true; return; }
            reloadAssignments(false);
            conflict = false;
            assignmentsChanged();
        } else {
            refresh();
        }
    }
    function changeAssignment(key, id) { editDraft(draft => draft.assign(context, key, id)); }
    function moveAssignment(from, to, id) { editDraft(draft => draft.move(context, from, to, id)); }
    property var session: null
    property var draft: ({})
    property string selectedKey: ""
    property bool editing: false
    property bool conflict: false
    readonly property var visibleRows: Policy.rows(context, draft, assignedOnly.checked)
    readonly property var availableMarks: [{ key: "", label: textFor("Unassigned") }].concat(
        Policy.choices(context).map(mark => ({ key: mark.key, label: textFor(mark.label) })))

    function textFor(id) { return Localize.tr(languageTag, id, strings) }
    readonly property bool italian: /^it(?:[-_]|$)/i.test(languageTag)
    function edit(key) {
        if (!key) return;
        selectedKey = key;
        editing = true;
        assignmentLoader.active = true;
        assignmentLoader.item.edit(key, Policy.effectiveSlot(context, key, draft));
    }
    function refresh() { draft = session.snapshot() }
    function chooseContext(value) {
        context = value
        const preferred = value === "E" ? "7" : "S"
        selectedKey = visibleRows.some(row => row.key === preferred) ? preferred : ""
        editing = false
    }
    function reloadAssignments(select = true) {
        session = Policy.editSession(storage)
        refresh()
        initialDraft = session.snapshot()
        if (select) chooseContext(externalContext || context)
    }
    Component.onCompleted: reloadAssignments()

    Loader {
        id: assignmentLoader
        active: false
        sourceComponent: RepriseUi.ChoiceAssignmentDialog {
        italian: root.italian
        supportedKeys: Policy.rows(root.context, root.draft, false).map(row => row.key)
        functionChoices: root.availableMarks.map(mark => ({text: mark.label, value: mark.key}))
        functionForKey: key => Policy.effectiveSlot(root.context, key, root.draft)
        onApplied: (from, to, value) => root.moveAssignment(from, to, value)
        onClosed: root.editing = false
    }
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: root.externalContext ? 6 : 10

        RowLayout {
            objectName: "metatoolsContextTabs"
            Layout.fillWidth: true
            spacing: 8
            visible: !root.externalContext
            RepriseUi.ActionButton {
                objectName: "metatoolsArticulationsTab"
                visible: !root.externalContext
                text: root.textFor("Articulations")
                accentButton: root.context === "A"
                onClicked: root.chooseContext("A")
            }
            RepriseUi.ActionButton {
                objectName: "metatoolsExpressionsTab"
                visible: !root.externalContext
                text: root.textFor("Expressions")
                accentButton: root.context === "E"
                onClicked: root.chooseContext("E")
            }
        }
        RowLayout {
            Layout.fillWidth: true
            RepriseUi.CheckToggle {
                objectName: "metatoolsUsesAssignedKeys"
                text: root.textFor("Use assigned keys in this tool")
                checked: Policy.usesAssignedKeys(root.context, root.draft)
                onClicked: root.editDraft(draft => draft.setUsesAssignedKeys(root.context, !checked))
            }
            Item { Layout.fillWidth: true }
            RepriseUi.CheckToggle {
                id: assignedOnly
                checked: true
                text: root.textFor("Only assigned")
                onClicked: assignedOnly.checked = !assignedOnly.checked
            }
        }

        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            horizontalAlignment: Text.AlignLeft
            font.italic: true
            color: ui.theme.fontSecondaryColor
            wrapMode: Text.WordWrap
            text: root.italian
                  ? "Con lo strumento attivo, tieni premuto il tasto e fai clic sulla partitura. Fai doppio clic su una riga per modificarla; disattiva «Solo assegnati» per vedere i tasti liberi."
                  : "With the tool active, hold the key and click the score. Double-click a row to edit it; turn off Only assigned to see available keys."
        }

        RepriseUi.PreferenceTable {
            objectName: "metatoolsAssignmentTable"
            rowPrefix: "metatoolsAssignmentRow_"
            Layout.fillWidth: true
            Layout.fillHeight: !root.externalContext
            Layout.preferredHeight: root.externalContext ? 224 : implicitHeight
            Layout.minimumHeight: root.externalContext ? 224 : 198
            italian: root.italian
            selectedKey: root.selectedKey
            rows: root.visibleRows.map(row => ({
                token: row.key, key: row.key,
                label: root.textFor(row.marking ? row.marking.label : "Unassigned"),
                context: row.marking ? (root.italian ? "Tieni premuto + clic" : "Hold + click") : "",
                modified: Object.prototype.hasOwnProperty.call(root.draft, root.context + ":" + row.key),
                removable: !!row.marking
            }))
            onSelected: token => root.selectedKey = token
            onEditRequested: token => root.edit(token)
            onActionRequested: (action, token) => root.changeAssignment(token,
                action === "remove" ? "" : Policy.effectiveSlot(root.context, token, {}))
        }

        Label {
            objectName: "metatoolsNoAssignedKeys"
            Layout.fillWidth: true
            visible: root.visibleRows.length === 0
            wrapMode: Text.WordWrap
            text: root.textFor("No assigned keys in this tool.")
        }

        RowLayout {
            visible: !root.externalContext
            RepriseUi.ActionButton {
                text: root.textFor("Edit assignment")
                enabled: root.visibleRows.some(row => row.key === root.selectedKey)
                onClicked: root.edit(root.selectedKey)
            }
            RepriseUi.ActionButton {
                objectName: "metatoolsAssignFreeKey"
                text: root.textFor("Assign a key")
                onClicked: {
                    const free = Policy.rows(root.context, root.draft, false).find(row => !row.marking)
                    root.edit(free ? free.key : root.visibleRows[0].key)
                }
            }
        }

        Label {
            Layout.fillWidth: true
            visible: root.conflict
            wrapMode: Text.WordWrap
            text: root.textFor("Metatools settings changed elsewhere. Close and reopen the editor before saving.")
        }

        RowLayout {
            Layout.fillWidth: true
            visible: !root.externalContext
            RepriseUi.ActionButton {
                objectName: "metatoolsRestoreDefaults"
                visible: !root.externalContext
                enabled: Object.keys(root.draft).some(slot => slot[1] === ":")
                text: root.textFor("Restore Metatool defaults")
                onClicked: { root.session.restoreDefaults(); root.refresh() }
            }
            RepriseUi.ActionButton {
                objectName: "metatoolsStandaloneShortcuts"
                visible: root.shortcutNavigationAvailable
                enabled: !root.draftChanged && !root.editing
                text: root.textFor("Go to Shortcuts")
                accessible.description: enabled ? "" : root.textFor("Save or cancel your Metatools changes first.")
                onClicked: {
                    if (root.shortcutNavigationAvailable && !root.draftChanged && !root.editing)
                        root.shortcutsRequested()
                }
            }
            Item { Layout.fillWidth: true }
            RepriseUi.ActionButton {
                objectName: "metatoolsCancel"
                text: root.textFor("Cancel")
                onClicked: { root.session.cancel(); root.finished(false) }
            }
            RepriseUi.ActionButton {
                objectName: "metatoolsAccept"
                text: root.textFor("OK")
                onClicked: {
                    if (root.session.apply()) root.finished(true)
                    else root.conflict = true
                }
            }
        }
    }
}
