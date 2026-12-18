// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.UiComponents as MuseControls

ColumnLayout {
    id: root
    implicitWidth: 430
    required property var storage
    property string languageTag: Qt.locale().name
    readonly property bool italian: languageTag.toLowerCase().split(/[-_]/)[0] === "it"
    readonly property string bundleDialogTitle: textFor("Speed Entry toolbar", "Barra di Speed Entry")
    readonly property bool bundleDialogResizable: false
    property var snapshot
    property bool conflict: false
    signal finished(bool applied)

    function textFor(english, translated) { return italian ? translated : english }

    Component.onCompleted: {
        snapshot = storage.read()
        showButton.checked = snapshot?.value?.hiddenToolbarActions?.["computer-keyboard-toolbar"] !== true
    }

    function apply() {
        if (!snapshot || typeof snapshot.revision !== "string")
            return
        const value = Object.assign({}, snapshot.value)
        const buttons = Object.assign({}, value.hiddenToolbarActions)
        if (showButton.checked)
            delete buttons["computer-keyboard-toolbar"]
        else
            buttons["computer-keyboard-toolbar"] = true
        value.hiddenToolbarActions = buttons
        conflict = !storage.compareAndSet(snapshot.revision, value)
        if (conflict)
            snapshot = storage.read()
        else
            finished(true)
    }

    MuseControls.CheckBox {
        id: showButton
        objectName: "showSpeedEntryButton"
        text: root.textFor("Show Speed Entry in the toolbar", "Mostra Speed Entry nella barra degli strumenti")
        enabled: root.snapshot && typeof root.snapshot.revision === "string"
        onClicked: showButton.checked = !showButton.checked
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        font.italic: true
        text: root.textFor(
                  "This changes only the button. The Extensions menu and Speed Entry behavior stay the same.",
                  "Cambia solo il pulsante. Il menu Estensioni e il funzionamento di Speed Entry non cambiano.")
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        visible: root.conflict
        text: root.textFor(
                  "The settings changed or could not be saved. Try again or cancel.",
                  "Le impostazioni sono cambiate o non sono state salvate. Riprova o annulla.")
    }

    RowLayout {
        Layout.alignment: Qt.AlignRight
        MuseControls.FlatButton {
            text: root.textFor("Cancel", "Annulla")
            onClicked: root.finished(false)
        }
        MuseControls.FlatButton {
            text: root.textFor("Apply", "Applica")
            enabled: showButton.enabled
            onClicked: root.apply()
        }
    }
}