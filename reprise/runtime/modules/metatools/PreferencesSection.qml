// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "strings.js" as Localize

ColumnLayout {
    id: root

    required property var storage
    property var strings: ({})
    property var clefStorage
    property var meterStorage
    property var keyStorage
    readonly property bool integrated: !!clefStorage && !!meterStorage && !!keyStorage
    property string tool: "A"
    property int resetGeneration: 0
    property bool hasAssignments: false
    property bool resetFailed: false
    function updateCustomized() {
        if (!integrated) return;
        const marks = storage.read().value || {};
        hasAssignments = Object.keys(marks).some(key => /^(A|E):[A-Z0-9]$/.test(key))
            || [clefStorage, meterStorage, keyStorage].some(port => Object.keys(port.read().value?.measureMetatools || {}).length > 0);
    }
    function resetAssignments() {
        if (!integrated || (editor.item && editor.item.draftChanged)) return;
        resetFailed = false;
        for (const port of [storage, clefStorage, meterStorage, keyStorage]) {
            const snapshot = port.read();
            const next = Object.assign({}, snapshot.value);
            let changed = false;
            if (port === storage) {
                for (const key of Object.keys(next)) {
                    if (/^(A|E):[A-Z0-9]$/.test(key)) { delete next[key]; changed = true; }
                }
            } else if (Object.keys(next.measureMetatools || {}).length) {
                delete next.measureMetatools;
                changed = true;
            }
            if (changed && (typeof snapshot.revision !== "string" || !port.compareAndSet(snapshot.revision, next)))
                resetFailed = true;
        }
        ++resetGeneration;
        updateCustomized();
    }
    readonly property bool marksTool: tool === "A" || tool === "E"
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: caption("Configure Metatools")
    property bool shortcutNavigationAvailable: false
    property bool showToolbarOptions: true
    property var toolbarSettings
    property bool toolbarWriteFailed: false
    readonly property bool canChangeToolbar: !expanded && toolbarSettings && typeof toolbarSettings.revision === "string"
    property bool expanded: false
    property bool embeddedEditor: false
    implicitWidth: expanded ? 560 : 480
    signal shortcutsRequested()
    signal editorFinished(bool applied)

    function caption(text) {
        if (/^it(?:[-_]|$)/i.test(languageTag)) {
            const tools = {"Tool": "Strumento", "Clef": "Chiave", "Time signature": "Metro", "Key signature": "Tonalità"}
            if (tools[text]) return tools[text]
        }
        return Localize.tr(languageTag, text, strings)
    }

    function refreshToolbarSettings() {
        toolbarSettings = storage.read()
        showArticulations.checked = toolbarShown("articulations")
        showExpressions.checked = toolbarShown("expressions")
    }

    function toolbarShown(action) {
        return toolbarSettings?.value?.hiddenToolbarActions?.[action] !== true
    }

    function setToolbarShown(action, shown) {
        if (!canChangeToolbar)
            return
        const value = Object.assign({}, toolbarSettings.value)
        const hidden = Object.assign({}, value.hiddenToolbarActions)
        if (shown)
            delete hidden[action]
        else
            hidden[action] = true
        value.hiddenToolbarActions = hidden
        toolbarWriteFailed = !storage.compareAndSet(toolbarSettings.revision, value)
        refreshToolbarSettings()
    }

    Component.onCompleted: { refreshToolbarSettings(); updateCustomized(); }

    spacing: root.integrated ? 10 : 0

    Flow {
        Layout.fillWidth: true
        visible: !root.embeddedEditor
        spacing: 8

        RepriseUi.ActionButton {
            id: shortcuts
            objectName: "metatoolsGoToShortcuts"
            visible: root.shortcutNavigationAvailable
            enabled: !root.expanded
            accessible.description: root.expanded ? root.caption("Close the Metatools editor before switching pages.") : ""
            height: Math.max(implicitHeight, configure.implicitHeight)
            text: root.caption("Go to Shortcuts")
            onClicked: {
                if (root.shortcutNavigationAvailable && !root.expanded)
                    root.shortcutsRequested()
            }
        }

        RepriseUi.ActionButton {
            id: configure
            objectName: "metatoolsConfigure"
            height: shortcuts.height
            text: root.caption("Configure Metatools")
            accessible.description: root.expanded ? root.caption("Expanded") : root.caption("Collapsed")
            onClicked: {
                // In an open editor, OK and Cancel own the working copy.
                if (root.expanded && editor.item && (editor.item.draftChanged || editor.item.editing))
                    return
                root.expanded = !root.expanded
            }

            contentItem: Component {
                RowLayout {
                    spacing: 8
                    MuseControls.StyledTextLabel {
                        objectName: "metatoolsConfigureLabel"
                        Layout.alignment: Qt.AlignVCenter
                        text: configure.text
                        font: configure.textFont
                    }
                    MuseControls.StyledTextLabel {
                        objectName: "metatoolsConfigureArrow"
                        Layout.alignment: Qt.AlignVCenter
                        text: root.expanded ? "\u25BE" : "\u25B8"
                        font: configure.textFont
                        Accessible.ignored: true
                    }
                }
            }
        }
    }

    ColumnLayout {
        Layout.topMargin: 14
        Layout.fillWidth: true
        visible: !root.expanded && root.showToolbarOptions
        spacing: 5

        Label {
            text: root.caption("Toolbar and tools")
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 0
            Layout.maximumWidth: Math.max(1, root.width)
            text: root.caption("These options change only the toolbar buttons. Assigned keys stay the same.")
            wrapMode: Text.WordWrap
            font.italic: true
        }
        RepriseUi.CheckToggle {
            id: showArticulations
            objectName: "metatoolsShowArticulationsToolbar"
            enabled: root.canChangeToolbar
            text: root.caption("Show Articulation Metatools in the toolbar")
            onClicked: root.setToolbarShown("articulations", !checked)
        }
        RepriseUi.CheckToggle {
            id: showExpressions
            objectName: "metatoolsShowExpressionsToolbar"
            enabled: root.canChangeToolbar
            text: root.caption("Show Expression Metatools in the toolbar")
            onClicked: root.setToolbarShown("expressions", !checked)
        }
        Label {
            Layout.fillWidth: true
            visible: root.toolbarWriteFailed
            text: root.caption("The toolbar preferences changed or could not be saved. Try again.")
            wrapMode: Text.WordWrap
        }
        Label {
            Layout.topMargin: 5
            text: root.caption("Keyboard shortcuts and Metatools")
            font.bold: true
        }
        Label {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 0
            Layout.maximumWidth: Math.max(1, root.width)
            objectName: "metatoolsShortcutsHelp"
            text: root.caption("Manage the application shortcuts in Shortcuts. Configure Metatools to set or pause separate assignments for Articulations and Expressions.")
            wrapMode: Text.WordWrap
            font.italic: true
        }
    }

    MuseControls.StyledDropdown {
        objectName: "repriseMetatoolsTool"
        visible: root.expanded && root.integrated
        Layout.preferredWidth: 216
        Accessible.name: root.caption("Tool")
        model: [{text: root.caption("Articulations"), value: "A"}, {text: root.caption("Expressions"), value: "E"},
                {text: root.caption("Clef"), value: "clef"}, {text: root.caption("Time signature"), value: "meter"},
                {text: root.caption("Key signature"), value: "key"}]
        currentIndex: indexOfValue(root.tool)
        enabled: !editor.item || (!editor.item.draftChanged && !editor.item.editing)
        onActivated: (index, value) => root.tool = value
    }
    Loader {
        Layout.fillWidth: true
        active: root.expanded && root.integrated && !root.marksTool
        visible: active
        sourceComponent: MeasureAssignments {
            clefStorage: root.clefStorage
            meterStorage: root.meterStorage
            keyStorage: root.keyStorage
            context: root.tool
            italian: /^it(?:[-_]|$)/i.test(root.languageTag)
            resetGeneration: root.resetGeneration
            onSnapshotChanged: if (root.integrated) root.updateCustomized()
        }
    }
    Loader {
        id: editor
        Layout.topMargin: root.integrated ? 0 : 10
        Layout.fillWidth: true
        active: root.expanded && (!root.integrated || root.marksTool)
        visible: active
        sourceComponent: Assignments {
            storage: root.storage
            strings: root.strings
            languageTag: root.languageTag
            externalContext: root.integrated ? root.tool : ""
            onAssignmentsChanged: root.updateCustomized()
            Connections {
                target: root
                function onResetGenerationChanged() { if (editor.item) editor.item.reloadAssignments(); }
            }
            onFinished: applied => {
                root.expanded = false
                root.refreshToolbarSettings()
                root.updateCustomized()
                configure.forceActiveFocus()
                root.editorFinished(applied)
            }
        }
    }

    RepriseUi.ActionButton {
        objectName: "repriseResetAllMetatools"
        visible: root.integrated && root.expanded
        enabled: root.hasAssignments && (!editor.item || (!editor.item.draftChanged && !editor.item.editing))
        text: /^it(?:[-_]|$)/i.test(root.languageTag) ? "Ripristina Metatool predefiniti" : "Restore default Metatools"
        onClicked: root.resetAssignments()
    }
    MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        visible: root.resetFailed
        text: /^it(?:[-_]|$)/i.test(root.languageTag) ? "Non tutte le assegnazioni sono state ripristinate. Riprova." : "Some assignments could not be restored. Try again."
        wrapMode: Text.WordWrap
    }

    // Keep the action row at the top even if the host retains a taller
    // window after the inline editor closes.
    Item {
        Layout.fillHeight: true
        Layout.preferredHeight: 0
    }
}
