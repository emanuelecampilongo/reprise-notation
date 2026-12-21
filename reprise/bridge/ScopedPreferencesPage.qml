// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents
import MuseScore.Preferences
import Notation.PluginHost as PluginHost

PreferencesPage {
    id: root
    required property string ticket
    property var bundledReaderPreference: ({})
    signal pageRequested(string pageId)
    property var drafts: []
    property string problem: ""
    property string desktopShortcutResult: ""
    readonly property bool desktopShortcutInEditor: !!editor.item && typeof editor.item.desktopShortcutAvailable === "boolean"

    function createDesktopShortcut() {
        desktopShortcutResult = offers.createRepriseDesktopShortcut()
    }

    PluginHost.ScopedEditorOffer { id: offers }

    function clone(value) {
        return JSON.parse(JSON.stringify(value ?? {}))
    }

    // The bridge port owns disk access. The editor sees a draft so Cancel
    // and MuseScore's factory reset do not save any Reprise preferences.
    function draftFor(port) {
        const snapshot = port.read()
        if (typeof snapshot.revision !== "string")
            return null
        const draft = { port: port, base: snapshot.revision, baseValue: clone(snapshot.value),
                        value: clone(snapshot.value), revision: 0, dirty: false }
        drafts.push(draft)
        return {
            read: () => ({revision: String(draft.revision), value: root.clone(draft.value)}),
            compareAndSet: (revision, value) => {
                if (revision !== String(draft.revision))
                    return false
                const next = root.clone(value)
                if (JSON.stringify(next).length > 4096)
                    return false
                draft.value = next
                draft.dirty = true
                ++draft.revision
                return true
            }
        }
    }

    function apply() {
        const pending = drafts.filter(draft => draft.dirty)
        for (const draft of pending) {
            if (draft.port.read().revision !== draft.base) {
                problem = qsTr("Extension preferences changed. Close and reopen Preferences before trying again.")
                return false
            }
        }
        const written = []
        for (const draft of pending) {
            const writtenRevision = draft.port.compareAndSetRevision(draft.base, draft.value)
            if (!writtenRevision) {
                for (const item of written.reverse()) {
                    // Roll back only our own revisions, never a later writer's changes.
                    const restored = item.draft.port.compareAndSetRevision(item.writtenRevision, item.draft.baseValue)
                    if (restored)
                        item.draft.base = restored
                }
                problem = qsTr("Could not save extension preferences.")
                return false
            }
            written.push({draft, writtenRevision})
        }
        for (const item of written) {
            item.draft.base = item.writtenRevision
            item.draft.baseValue = clone(item.draft.value)
            item.draft.dirty = false
        }
        problem = ""
        return true
    }

    function reset() {}

    ColumnLayout {
        width: parent.width
        StyledTextLabel {
            Layout.fillWidth: true
            visible: root.problem.length > 0
            text: root.problem
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
        Loader {
            id: editor
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 0
            Layout.maximumWidth: parent.width
            palette.window: ui.theme.backgroundSecondaryColor
            palette.base: ui.theme.backgroundPrimaryColor
            palette.button: ui.theme.buttonColor
            palette.windowText: ui.theme.fontPrimaryColor
            palette.text: ui.theme.fontPrimaryColor
            palette.buttonText: ui.theme.fontPrimaryColor
            palette.highlight: ui.theme.accentColor
            onLoaded: {
                if (!root.desktopShortcutInEditor)
                    return
                item.desktopShortcutAvailable = Qt.binding(() => offers.repriseDesktopShortcutAvailable)
                item.desktopShortcutLabel = Qt.binding(() => desktopShortcutButton.text)
                item.desktopShortcutResult = Qt.binding(() => root.desktopShortcutResult)
                item.desktopShortcutAction = root.createDesktopShortcut
                item.desktopShortcutNavigationPanel = desktopShortcutNavigation
            }
            onStatusChanged: {
                if (status === Loader.Error)
                    root.problem = qsTr("Could not open extension preferences.")
            }
        }

        SeparatorLine {
            Layout.fillWidth: true
            Layout.topMargin: 7
            visible: offers.repriseDesktopShortcutAvailable && !root.desktopShortcutInEditor
        }

        FlatButton {
            id: desktopShortcutButton
            objectName: root.desktopShortcutInEditor ? "" : "repriseCreateDesktopShortcut"
            Layout.alignment: Qt.AlignLeft
            visible: offers.repriseDesktopShortcutAvailable && !root.desktopShortcutInEditor
            text: qsTrc("reprise/desktop-shortcut", "Create desktop shortcut")
            navigation.name: "CreateRepriseDesktopShortcut"
            navigation.panel: desktopShortcutNavigation
            navigation.row: 0
            onClicked: root.createDesktopShortcut()
        }

        StyledTextLabel {
            objectName: root.desktopShortcutInEditor ? "" : "repriseDesktopShortcutResult"
            Layout.fillWidth: true
            visible: offers.repriseDesktopShortcutAvailable && !root.desktopShortcutInEditor && text.length > 0
            text: root.desktopShortcutResult
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
    }

    NavigationPanel {
        id: desktopShortcutNavigation
        name: "RepriseDesktopShortcut"
        accessible.name: qsTrc("reprise/desktop-shortcut", "Create desktop shortcut")
        section: root.navigationSection
        order: root.navigationOrderStart + 80
        enabled: root.visible && offers.repriseDesktopShortcutAvailable
        direction: NavigationPanel.Vertical
    }

    Connections {
        target: editor.item
        ignoreUnknownSignals: true
        function onShortcutsRequested() {
            root.pageRequested("shortcuts")
        }
    }

    Component.onCompleted: {
        const offer = offers.take(ticket)
        if (!offer.source || !offer.ports) {
            problem = qsTr("This extension is no longer available.")
            return
        }
        const initial = {}
        for (const key of Object.keys(offer.ports)) {
            const draft = draftFor(offer.ports[key])
            if (!draft) {
                problem = qsTr("Could not read extension preferences.")
                return
            }
            initial[key] = draft
        }
        if (offer.shortcutNavigationAvailable)
            initial.shortcutNavigationAvailable = true
        if (offer.shortcutLookupAvailable) {
            initial.captureShortcut = (key, modifiers) => offers.portableShortcut(key, modifiers)
            initial.lookupShortcut = sequence => offers.effectiveShortcutConflicts(sequence)
        }
        if (bundledReaderPreference.key)
            initial.bundledReaderPreference = bundledReaderPreference
        editor.setSource(offer.source, initial)
    }
}
