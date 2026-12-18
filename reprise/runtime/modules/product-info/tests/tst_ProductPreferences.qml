// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Product

Item {
    width: 720
    height: 640
    component Store: QtObject {
        property int generation: 1
        property int writes: 0
        property var saved: ({})
        function read() { return { revision: "" + generation, value: saved } }
        function compareAndSet(expected, next) {
            if (expected !== "" + generation)
                return false
            saved = next
            ++writes
            ++generation
            return true
        }
    }
    Store { id: meta }
    Store { id: speed }
    Store { id: product }

    Component {
        id: pane
        Product.ProductPreferences {
            anchors.fill: parent
            metatoolsStorage: meta
            speedEntryStorage: speed
            productStorage: product
            shortcutNavigationAvailable: true
            languageTag: "it_IT"
        }
    }

    TestCase {
        name: "RepriseProductPreferences"
        when: windowShown
        function init() {
            meta.saved = { "A:U": "S" }
            speed.saved = { other: 42 }
            meta.writes = 0
            speed.writes = 0
            product.saved = { keep: 17 }
            product.writes = 0
        }

        function openPanel() {
            const panel = createTemporaryObject(pane, parent)
            tryVerify(() => !!findChild(panel, "metatoolsConfigure"))
            return panel
        }

        function test_italianHelpWrapsAtNormalDialogWidth() {
            const panel = openPanel()
            const label = findChild(panel, "metatoolsShortcutsHelp")
            verify(label)
            tryVerify(() => label.lineCount > 1)
            tryVerify(() => label.width <= panel.width, 500, "Label: " + label.width + ", panel: " + panel.width)
            verify(findChild(panel, "repriseConfigureSpeedEntry").visible)
        }

        function test_nativePaletteOptionsUseOnlyProductStorage() {
            const panel = openPanel()
            const visibility = findChild(panel, "repriseConfigureNativeVisibility")
            verify(visibility && visibility.visible)
            visibility.clicked()
            const keys = findChild(panel, "hideNativeKeys")
            const toolbar = findChild(panel, "hideRepriseToolbar")
            verify(keys && toolbar && !keys.checked && !toolbar.checked)
            // Simulate clicking via the real control, not a write to either
            // of the other UI bindings.
            keys.forceActiveFocus()
            keyClick(Qt.Key_Space)
            tryVerify(() => product.saved.hideNativeKeys === true)
            compare(product.saved.keep, 17)
            compare(product.saved.hideRepriseToolbar, undefined)
            compare(meta.writes, 0)
            compare(speed.writes, 0)
        }

        function test_independentWritesAndLocalization() {
            const panel = openPanel()
            compare(panel.bundleDialogTitle, "Preferenze di Reprise")
            const art = findChild(panel, "metatoolsShowArticulationsToolbar")
            art.checked = false
            art.toggled()
            compare(meta.writes, 1)
            compare(meta.saved["A:U"], "S")
            compare(meta.saved.hiddenToolbarActions.articulations, true)
            compare(speed.writes, 0)
            findChild(panel, "repriseConfigureSpeedEntry").clicked()
            const box = findChild(panel, "showSpeedEntryButton")
            verify(box.checked)
            box.checked = false
            findChild(panel, "repriseSpeedEntrySection").item.apply()
            compare(speed.writes, 1)
            compare(speed.saved.hiddenToolbarActions["computer-keyboard-toolbar"], true)
            compare(speed.saved.other, 42)
            compare(meta.writes, 1)
        }

        function test_revocationDoesNotApplyStagedSpeedChoice() {
            const panel = openPanel()
            findChild(panel, "repriseConfigureSpeedEntry").clicked()
            findChild(panel, "showSpeedEntryButton").checked = false
            panel.speedEntryStorage = null
            verify(!findChild(panel, "repriseSpeedEntrySection").active)
            compare(speed.writes, 0)
            verify(!findChild(panel, "repriseConfigureSpeedEntry").visible)
            verify(findChild(panel, "metatoolsConfigure").enabled)
        }

        function test_metatoolsAndShortcutsRespectOpenEditor() {
            const panel = openPanel()
            const configure = findChild(panel, "metatoolsConfigure")
            const spy = createTemporaryObject(spyComponent, panel, { target: panel })
            findChild(panel, "metatoolsGoToShortcuts").clicked()
            compare(spy.count, 1)
            configure.clicked()
            verify(panel.metatoolsEditing)
            const speedButton = findChild(panel, "repriseConfigureSpeedEntry")
            verify(!speedButton.enabled)
            speedButton.clicked()
            verify(!panel.speedEntryOpen)
            findChild(panel, "metatoolsGoToShortcuts").clicked()
            compare(spy.count, 1)
            panel.metatoolsStorage = null
            verify(!findChild(panel, "repriseMetatoolsSection").active)
            verify(!panel.metatoolsEditing)
            verify(speedButton.enabled)
            compare(meta.writes, 0)
        }
    }
    Component {
        id: spyComponent
        SignalSpy { signalName: "shortcutsRequested" }
    }
}