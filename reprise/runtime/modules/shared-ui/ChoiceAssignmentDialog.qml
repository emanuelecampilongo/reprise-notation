// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as Native
import Muse.Shortcuts as MuseShortcuts

Native.StyledDialogView {
    id: root
    property bool italian: false
    property var supportedKeys: []
    property var functionChoices: []
    property string originalKey: ""
    property string keyValue: ""
    property string functionValue: ""
    property string keyWarning: ""
    property var functionForKey
    signal applied(string from, string to, string marking)
    title: italian ? "Modifica Metatool" : "Edit Metatool"
    contentWidth: 538
    contentHeight: 272
    margins: 20

    function edit(key, current) {
        originalKey = key;
        keyValue = key;
        functionValue = current;
        keyWarning = "";
        open();
    }

    function save() {
        if (keyWarning || !supportedKeys.includes(keyValue)) return;
        if (keyValue !== originalKey && !functionValue) {
            keyWarning = italian ? "Scegli una funzione prima di assegnare un altro tasto." : "Choose a function before assigning a different key.";
            return;
        }
        const occupied = functionForKey ? functionForKey(keyValue) : "";
        if (keyValue !== originalKey && occupied && occupied !== functionValue) {
            keyWarning = italian ? "Questo tasto è già assegnato in questo strumento." : "This key is already assigned in this tool.";
            return;
        }
        applied(originalKey, keyValue, functionValue);
        accept();
    }

    onNavigationActivateRequested: keyCapture.requestActive()

    RowLayout {
        id: pickFunction
        width: parent.width
        spacing: 12
        Native.StyledTextLabel { text: root.italian ? "Funzione" : "Function"; horizontalAlignment: Text.AlignLeft }
        Native.StyledDropdown {
            Layout.fillWidth: true
            model: root.functionChoices
            currentIndex: indexOfValue(root.functionValue)
            Accessible.name: root.italian ? "Funzione" : "Function"
            onActivated: (index, value) => { root.functionValue = value; root.keyWarning = ""; }
        }
    }
    Item {
        anchors { left: parent.left; right: parent.right; top: pickFunction.bottom; topMargin: 16; bottom: parent.bottom }
        MuseShortcuts.EditShortcutDialogContent {
            id: keyCapture
            navigationSection: root.navigationSection
            headerText: root.italian ? "Tasto del Metatool" : "Metatool key"
            originShortcutText: root.originalKey
            newShortcutText: root.keyValue === root.originalKey ? "" : root.keyValue
            informationText: root.keyWarning
            onSaveRequested: root.save()
            onCancelRequested: root.reject()
            onClearRequested: {
                root.keyValue = root.originalKey;
                root.functionValue = "";
                root.keyWarning = "";
            }
            onKeyPressed: event => {
                if (event.isAutoRepeat || event.key === Qt.Key_Escape || event.key === Qt.Key_Tab) return;
                const letter = event.key >= Qt.Key_A && event.key <= Qt.Key_Z;
                const digit = event.key >= Qt.Key_0 && event.key <= Qt.Key_9;
                const key = (letter || digit) && event.modifiers === Qt.NoModifier ? String.fromCharCode(event.key) : "";
                if (!root.supportedKeys.includes(key)) {
                    root.keyWarning = root.italian ? "Premi una lettera o una cifra senza modificatori." : "Press a letter or digit without modifiers.";
                    return;
                }
                root.keyValue = key;
                root.keyWarning = "";
            }
        }
    }
}
