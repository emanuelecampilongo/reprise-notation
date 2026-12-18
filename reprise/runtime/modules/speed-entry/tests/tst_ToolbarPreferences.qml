// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Bundle

TestCase {
    name: "SpeedEntryToolbarPreferences"
    QtObject {
        id: settings
        property int revision
        property var value: ({})
        function read() { return { revision: "" + revision, value: value } }
        function compareAndSet(expected, next) {
            if (expected !== "" + revision)
                return false
            value = next
            ++revision
            return true
        }
    }

    Component { id: editor; Bundle.ToolbarPreferences { storage: settings } }

    function init() {
        settings.revision = 0
        settings.value = { keyboardOtherSetting: 42, hiddenToolbarActions: { another: true } }
    }

    function test_defaultAndRoundTrip() {
        const first = createTemporaryObject(editor, this)
        const toggle = findChild(first, "showSpeedEntryButton")
        compare(toggle.checked, true)
        toggle.checked = false
        first.apply()
        compare(settings.value.hiddenToolbarActions["computer-keyboard-toolbar"], true)
        const second = createTemporaryObject(editor, this)
        const nextToggle = findChild(second, "showSpeedEntryButton")
        compare(nextToggle.checked, false)
        nextToggle.checked = true
        second.apply()
        compare(settings.value.hiddenToolbarActions["computer-keyboard-toolbar"], undefined)
        compare(settings.value.hiddenToolbarActions.another, true)
        compare(settings.value.keyboardOtherSetting, 42)
    }

    function test_staleEditorCannotOverwrite() {
        const panel = createTemporaryObject(editor, this, { languageTag: "it_IT" })
        compare(panel.bundleDialogTitle, "Barra di Speed Entry")
        findChild(panel, "showSpeedEntryButton").checked = false
        settings.value = { keyboardOtherSetting: 99 }
        ++settings.revision
        panel.apply()
        compare(panel.conflict, true)
        compare(settings.value.hiddenToolbarActions, undefined)
        panel.apply()
        compare(panel.conflict, false)
        compare(settings.value.keyboardOtherSetting, 99)
        compare(settings.value.hiddenToolbarActions["computer-keyboard-toolbar"], true)
    }
}