// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../shared-ui" as RepriseUi
import "../metatools" as Metatools
import "../speed-entry" as SpeedEntry

ColumnLayout {
    id: root

    // The host supplies independently revocable ports. This view cannot
    // manufacture a scope or load a component from a user-controlled path.
    required property var metatoolsStorage
    required property var speedEntryStorage
    property var productStorage: null
    property string languageTag: Qt.locale().name
    property bool shortcutNavigationAvailable: false
    readonly property string bundleDialogTitle: textFor("Reprise preferences", "Preferenze di Reprise")
    readonly property bool metatoolsEditing: metaLoader.item ? metaLoader.item.expanded : false
    property bool speedEntryOpen: false
    property bool metatoolsReady: true
    property bool visibilityOpen: false
    property bool visibilityConflict: false
    property var visibilityValues: ({})
    property string visibilityRevision: ""
    signal shortcutsRequested()

    implicitWidth: 620
    spacing: 10

    function textFor(english, italian) {
        return languageTag.toLowerCase().split(/[-_]/)[0] === "it" ? italian : english
    }

    // Do not carry a staged editor across replacement or revocation of a port.
    onMetatoolsStorageChanged: {
        metatoolsReady = false
        Qt.callLater(() => { metatoolsReady = true })
    }
    onSpeedEntryStorageChanged: speedEntryOpen = false
    onProductStorageChanged: {
        visibilityOpen = false
        refreshVisibility()
    }

    function refreshVisibility() {
        const snapshot = productStorage ? productStorage.read() : ({})
        visibilityValues = snapshot.value || ({})
        visibilityRevision = snapshot.revision || ""
        visibilityConflict = false
    }
    function writeVisibility(key, enabled) {
        if (!productStorage) return
        const update = Object.assign({}, visibilityValues)
        update[key] = enabled
        const applied = productStorage.compareAndSet(visibilityRevision, update)
        refreshVisibility()
        visibilityConflict = !applied
    }


    Label {
        Layout.fillWidth: true
        text: root.bundleDialogTitle
        font.bold: true
    }

    Loader {
        id: metaLoader
        objectName: "repriseMetatoolsSection"
        active: root.metatoolsReady && !!root.metatoolsStorage
        visible: active
        enabled: !root.speedEntryOpen
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 620
        sourceComponent: Metatools.PreferencesSection {
            storage: root.metatoolsStorage
            languageTag: root.languageTag
            shortcutNavigationAvailable: root.shortcutNavigationAvailable && !root.speedEntryOpen
            onShortcutsRequested: {
                if (shortcutNavigationAvailable && !expanded && !root.speedEntryOpen)
                    root.shortcutsRequested()
            }
        }
    }

    RepriseUi.ActionButton {
        objectName: "repriseConfigureNativeVisibility"
        visible: !!root.productStorage && !root.visibilityOpen
        enabled: !root.metatoolsEditing && !root.speedEntryOpen
        text: root.textFor("Toolbar and native palettes", "Barra degli strumenti e palette native")
        onClicked: {
            root.refreshVisibility()
            root.visibilityOpen = true
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: !!root.productStorage && root.visibilityOpen
        enabled: !root.metatoolsEditing && !root.speedEntryOpen
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.italic: true
            text: root.textFor("The toolbar switch leaves Reprise commands in Extensions. Palette options hide native MuseScore palettes or individual duplicate symbols. Custom symbols and the score are not changed.",
                               "L’interruttore della barra lascia i comandi di Reprise nel menu Estensioni. Le opzioni delle palette nascondono palette native di MuseScore o singoli simboli duplicati. I simboli personalizzati e la partitura non cambiano.")
        }
        Repeater {
            model: [
                {key:"hideRepriseToolbar", en:"Hide the Reprise toolbar", it:"Nascondi la barra di Reprise"},
                {key:"hideNativeClefs", en:"Hide the native Clefs palette", it:"Nascondi la palette nativa delle chiavi"},
                {key:"hideNativeKeys", en:"Hide the native Key signatures palette", it:"Nascondi la palette nativa delle tonalità"},
                {key:"hideNativeMeters", en:"Hide the native Time signatures palette", it:"Nascondi la palette nativa delle indicazioni di tempo"},
                {key:"hideDuplicateDynamics", en:"Hide native dynamics also offered by Reprise", it:"Nascondi le dinamiche native presenti anche in Reprise"}
            ]
            delegate: RepriseUi.CheckToggle {
                required property var modelData
                objectName: modelData.key
                text: root.textFor(modelData.en, modelData.it)
                checked: !!root.visibilityValues[modelData.key]
                onClicked: root.writeVisibility(modelData.key, !checked)
            }
        }
        Label {
            visible: root.visibilityConflict
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.textFor("The settings changed in another window. Try again.", "Le impostazioni sono cambiate in un’altra finestra. Riprova.")
        }
        RepriseUi.ActionButton {
            text: root.textFor("Done", "Fine")
            onClicked: root.visibilityOpen = false
        }
    }

    RepriseUi.ActionButton {
        objectName: "repriseConfigureSpeedEntry"
        text: root.textFor("Configure the Speed Entry toolbar", "Configura la barra di Speed Entry")
        visible: !!root.speedEntryStorage && !root.speedEntryOpen
        enabled: !root.metatoolsEditing
        onClicked: {
            if (root.speedEntryStorage && !root.metatoolsEditing)
                root.speedEntryOpen = true
        }
    }

    Loader {
        id: speedLoader
        objectName: "repriseSpeedEntrySection"
        active: root.speedEntryOpen && !!root.speedEntryStorage
        visible: active
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 620
        sourceComponent: SpeedEntry.ToolbarPreferences {
            storage: root.speedEntryStorage
            languageTag: root.languageTag
            onFinished: root.speedEntryOpen = false
        }
    }
}