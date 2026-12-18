// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Metatools

Item {
    width: 640
    height: 600
    QtObject {
        id: store
        property int writes: 0
        property var saved: ({ "A:U": "S" })
        property int generation: 1
        function read() { return { revision: "" + generation, value: saved } }
        function compareAndSet(revision, value) {
            if (revision !== "" + generation)
                return false
            ++writes
            ++generation
            saved = value
            return true
        }
    }
    Metatools.PreferencesSection {
        id: section
        anchors.fill: parent
        storage: store
        shortcutNavigationAvailable: true
    }
    SignalSpy { id: navigation; target: section; signalName: "shortcutsRequested" }
    SignalSpy { id: finished; target: section; signalName: "editorFinished" }
    TestCase {
        name: "MetatoolsPreferencesSection"
        when: windowShown
        function test_contextBehaviorIsOnlyStaged() {
            const configure = findChild(section, "metatoolsConfigure")
            configure.clicked()
            const box = findChild(section, "metatoolsUsesAssignedKeys")
            const expressionsTab = findChild(section, "metatoolsExpressionsTab")
            const articulationsTab = findChild(section, "metatoolsArticulationsTab")
            const cancel = findChild(section, "metatoolsCancel")
            verify(box.checked)
            box.forceActiveFocus()
            keyClick(Qt.Key_Space)
            verify(!box.checked)
            compare(store.writes, 0)
            expressionsTab.clicked()
            verify(expressionsTab.accentButton)
            verify(box.checked)
            articulationsTab.clicked()
            verify(articulationsTab.accentButton)
            verify(!box.checked)
            configure.clicked()
            verify(section.expanded)
            cancel.clicked()
            verify(!section.expanded)
            compare(store.writes, 0)
            navigation.clear()
            finished.clear()
            configure.clicked()
            verify(findChild(section, "metatoolsUsesAssignedKeys").checked)
            findChild(section, "metatoolsCancel").clicked()
            finished.clear()
        }

        function test_contextPausePersistsOnOk() {
            const configure = findChild(section, "metatoolsConfigure")
            configure.clicked()
            const box = findChild(section, "metatoolsUsesAssignedKeys")
            box.forceActiveFocus()
            keyClick(Qt.Key_Space)
            waitForRendering(section)
            findChild(section, "metatoolsAccept").clicked()
            compare(store.writes, 1)
            compare(store.saved["!A"], false)
            compare(store.saved["A:U"], "S")
            configure.clicked()
            verify(!findChild(section, "metatoolsUsesAssignedKeys").checked)
            waitForRendering(section)
            findChild(section, "metatoolsCancel").clicked()
            store.writes = 0
            store.saved = { "A:U": "S" }
            finished.clear()
        }

        function test_italianVisibleAndEnglishFallback() {
            compare(section.languageTag, Qt.locale().name)
            const saved = section.languageTag
            const configure = findChild(section, "metatoolsConfigure")
            section.languageTag = "it_IT"
            compare(configure.text, "Configura metatools")
            compare(section.bundleDialogTitle, configure.text)
            compare(findChild(section, "metatoolsGoToShortcuts").text, "Vai a Scorciatoie")
            configure.clicked()
            const box = findChild(section, "metatoolsUsesAssignedKeys")
            const cancel = findChild(section, "metatoolsCancel")
            compare(box.text, "Usa i tasti assegnati per questo strumento")
            compare(cancel.text, "Annulla")
            section.languageTag = "es_ES"
            compare(cancel.text, "Cancel")
            cancel.clicked()
            compare(configure.text, "Configure Metatools")
            section.languageTag = saved
            finished.clear()
        }

        function test_nativeAssignmentRowsKeepLocalSelection() {
            const configure = findChild(section, "metatoolsConfigure")
            const previousWrites = store.writes
            configure.clicked()
            const table = findChild(section, "metatoolsAssignmentTable")
            const header = findChild(section, "metatoolsAssignmentHeader")
            const rows = findChild(section, "metatoolsAssignmentRows")
            verify(table && header && rows)
            compare(header.height, 38)
            tryVerify(() => rows.count > 1)
            let a
            let e
            tryVerify(() => {
                a = findChild(section, "metatoolsAssignmentRow_A")
                e = findChild(section, "metatoolsAssignmentRow_E")
                return !!(a && a.width > 0 && e && e.width > 0)
            })
            waitForRendering(section)
            mouseClick(a)
            verify(a.isSelected && !e.isSelected)
            e.forceActiveFocus()
            keyClick(Qt.Key_Space)
            verify(e.isSelected && !a.isSelected)
            compare(store.writes, previousWrites)
            findChild(section, "metatoolsCancel").clicked()
            compare(store.writes, previousWrites)
            finished.clear()
        }

        function test_toolbarButtonsAreIndependentOfAssignmentsAndEachOther() {
            store.saved = { "A:U": "S", "!E": false }
            store.writes = 0
            section.refreshToolbarSettings()
            const articulations = findChild(section, "metatoolsShowArticulationsToolbar")
            const expressions = findChild(section, "metatoolsShowExpressionsToolbar")
            verify(articulations.checked)
            verify(expressions.checked)
            articulations.forceActiveFocus()
            keyClick(Qt.Key_Space)
            compare(store.saved.hiddenToolbarActions.articulations, true)
            verify(expressions.checked)
            expressions.forceActiveFocus()
            keyClick(Qt.Key_Space)
            compare(store.saved.hiddenToolbarActions.expressions, true)
            verify(!articulations.checked)
            compare(store.saved["A:U"], "S")
            compare(store.saved["!E"], false)

            // An external write cannot be lost to a previously displayed checkbox.
            ++store.generation
            store.saved = { "A:U": "S", "!E": false, another: 42, hiddenToolbarActions: store.saved.hiddenToolbarActions }
            keyClick(Qt.Key_Space)
            verify(section.toolbarWriteFailed)
            verify(!expressions.checked)
            compare(store.writes, 2)
            keyClick(Qt.Key_Space)
            verify(!section.toolbarWriteFailed)
            verify(expressions.checked)
            compare(store.saved.hiddenToolbarActions.expressions, undefined)
            compare(store.saved.hiddenToolbarActions.articulations, true)
            compare(store.saved.another, 42)

            // Resetting/saving metatool assignments does not reset presentation.
            findChild(section, "metatoolsConfigure").clicked()
            verify(!articulations.visible)
            findChild(section, "metatoolsRestoreDefaults").clicked()
            findChild(section, "metatoolsAccept").clicked()
            compare(store.saved["A:U"], undefined)
            compare(store.saved.hiddenToolbarActions.articulations, true)
            verify(!articulations.checked)
        }

        function test_inlineKeyboardAndNavigation() {
            const configure = findChild(section, "metatoolsConfigure")
            const shortcuts = findChild(section, "metatoolsGoToShortcuts")
            const arrow = findChild(configure, "metatoolsConfigureArrow")
            const label = findChild(configure, "metatoolsConfigureLabel")
            compare(configure.height, shortcuts.height)
            compare(configure.y, shortcuts.y)
            tryCompare(section, "height", 600)
            compare(configure.mapToItem(section, 0, 0).y, 0)
            verify(arrow.x >= label.x + label.width)
            verify(Math.abs((arrow.y + arrow.height / 2) - (label.y + label.height / 2)) <= 1)
            compare(arrow.text, "▸")
            configure.forceActiveFocus()
            verify(configure.activeFocus)
            keyClick(Qt.Key_Space)
            tryCompare(section, "expanded", true)
            compare(arrow.text, "▾")
            compare(configure.mapToItem(section, 0, 0).y, 0)
            const defaults = findChild(section, "metatoolsRestoreDefaults")
            verify(defaults)
            defaults.clicked()
            configure.clicked()
            verify(section.expanded)
            verify(!shortcuts.enabled)
            shortcuts.clicked()
            compare(navigation.count, 0)
            compare(configure.height, shortcuts.height)
            const cancel = findChild(section, "metatoolsCancel")
            verify(cancel)
            cancel.forceActiveFocus()
            keyClick(Qt.Key_Space)
            tryCompare(section, "expanded", false)
            compare(section.height, 600)
            compare(configure.mapToItem(section, 0, 0).y, 0)
            compare(arrow.text, "▸")
            verify(configure.activeFocus)
            compare(finished.count, 1)
            compare(finished.signalArguments[0][0], false)
            compare(store.writes, 0)
            verify(shortcuts.enabled)
            shortcuts.forceActiveFocus()
            keyClick(Qt.Key_Space)
            compare(navigation.count, 1)
            section.shortcutNavigationAvailable = false
            verify(!shortcuts.visible)
        }
    }
}
