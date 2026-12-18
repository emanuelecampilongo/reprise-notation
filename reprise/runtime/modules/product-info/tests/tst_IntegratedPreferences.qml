// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtTest
import ".." as Product

Item {
    id: view
    width: 660
    height: 660
    component Store: QtObject {
        property int generation: 1
        property int writes: 0
        property var saved: ({})
        function read() { return {revision: String(generation), value: saved}; }
        function compareAndSet(expected, next) {
            if (expected !== String(generation)) return false;
            saved = next;
            ++generation;
            ++writes;
            return true;
        }
    }
    Store { id: product }
    Store { id: speed }
    Store { id: meta }
    Store { id: clefScope }
    Store { id: meterScope }
    Store { id: keyScope }
    Component {
        id: panel
        Product.IntegratedPreferences {
            width: parent.width
            metatoolsStorage: meta
            speedEntryStorage: speed
            productStorage: product
            clefStorage: clefScope
            meterStorage: meterScope
            keyStorage: keyScope
            languageTag: "it_IT"
            shortcutNavigationAvailable: true
        }
    }
    TestCase {
        name: "IntegratedReprisePreferences"
        when: windowShown
        function init() {
            product.saved = { unrelated: 42 };
            speed.saved = { hiddenToolbarActions: {"computer-keyboard-toolbar": true} };
            meta.saved = { hiddenToolbarActions: {articulations: true} };
            product.writes = 0;
            speed.writes = 0;
            meta.writes = 0;
            clefScope.saved = { unrelated: 5 };
            meterScope.saved = {};
            keyScope.saved = { useSelectedMeasures: false };
            clefScope.writes = 0;
            meterScope.writes = 0;
            keyScope.writes = 0;
        }
        function test_scoreShortcutUsesActiveConflictsAndDoesNotTouchMetatools() {
            const page = createTemporaryObject(panel, view, {
                captureShortcut: (key, modifiers) => key === Qt.Key_J ? "Ctrl+J" : "",
                lookupShortcut: stroke => stroke === "Ctrl+J"
                    ? {exact: ["Azione nativa"], prefixes: []} : {exact: [], prefixes: []}
            });
            verify(page);
            const disclosure = findChild(page, "repriseShortcutsConfigure");
            const table = findChild(page, "repriseScoreShortcutTable");
            verify(disclosure && table && !table.visible);
            disclosure.clicked();
            tryCompare(table, "visible", true);
            compare(table.rows[0].assigned[0], "P");
            page.setScoreShortcut("accidentalParentheses", "Ctrl+J");
            tryVerify(() => table.rows[0].warning.includes("Azione nativa"));
            compare(product.saved.scoreShortcuts.accidentalParentheses, "Ctrl+J");
            compare(product.saved.unrelated, 42);
            compare(meta.writes, 0);
            compare(speed.writes, 0);
            const reset = findChild(page, "repriseResetAllShortcuts");
            verify(reset.enabled);
            reset.clicked();
            tryVerify(() => !reset.enabled);
            compare(table.rows[0].assigned[0], "P");
            compare(product.saved.unrelated, 42);
        }
        function test_unifiedMetatoolsEditorKeepsContextsSeparate() {
            const page = createTemporaryObject(panel, view, {
                captureShortcut: () => "",
                lookupShortcut: () => ({exact: [], prefixes: []})
            });
            verify(page);
            const open = findChild(page, "metatoolsConfigure");
            const tools = findChild(page, "repriseMetatoolsTool");
            const shortcut = findChild(page, "repriseScoreShortcutTable");
            findChild(page, "repriseShortcutsConfigure").clicked();
            verify(open && tools && shortcut && !tools.visible);
            open.clicked();
            tryCompare(tools, "visible", true);
            compare(tools.model.map(row => row.value).join(","), "A,E,clef,meter,key");
            verify(shortcut.visible);
            tools.activated(2, "clef");
            tryVerify(() => !!findChild(page, "measureMetatoolsAssignmentTable"));
            tools.activated(1, "E");
            tryVerify(() => !!findChild(page, "metatoolsAssignmentTable"));
            verify(shortcut.visible);
            compare(meta.writes + clefScope.writes + meterScope.writes + keyScope.writes, 0);
        }

        function test_laptopAndTabOptionsAreIndependentAndOffByDefault() {
            const page = createTemporaryObject(panel, view);
            verify(page);
            const laptop = findChild(page, "finaleSimpleLaptop");
            const tab = findChild(page, "finaleTabExtendedFrets");
            const low = findChild(page, "finaleTabKeypad");
            verify(laptop && tab && low && !laptop.checked && !tab.checked && !low.checked);
            laptop.clicked();
            tryCompare(laptop, "checked", true);
            verify(!tab.checked);
            tab.clicked();
            tryCompare(tab, "checked", true);
            verify(!low.checked);
            low.clicked();
            tryCompare(low, "checked", true);
            laptop.clicked();
            tryCompare(laptop, "checked", false);
            verify(tab.checked);
            compare(product.saved.unrelated, 42);
            compare(product.writes, 4);
            compare(meta.writes, 0);
            compare(speed.writes, 0);
        }
        function test_duplicatePaletteFiltersAreIndependent() {
            const page = createTemporaryObject(panel, view);
            verify(page);
            const filterKeys = ["hideDuplicateShapes", "hideDuplicateArticulations",
                                "hideDuplicateRepeats", "hideDuplicateDynamics"];
            for (const key of filterKeys) {
                const toggle = findChild(page, key);
                verify(toggle && toggle.enabled && !toggle.checked);
                toggle.clicked();
                tryVerify(() => product.saved[key] === true);
            }
            compare(product.writes, filterKeys.length);
            compare(product.saved.unrelated, 42);
            verify(product.saved.hideNativeKeys === undefined);
        }
        function test_finaleReaderSettingRequiresCapabilityAndPreservesOtherPreferences() {
            const page = createTemporaryObject(panel, view);
            verify(page);
            const toggle = findChild(page, "finaleImportEnabled");
            verify(toggle && !toggle.visible && !toggle.enabled && !toggle.checked);
            toggle.clicked();
            compare(product.writes, 0);
            page.bundledReaderPreference = {key: "finaleImportEnabled", defaultEnabled: true};
            verify(toggle.visible && toggle.enabled && toggle.checked);
            toggle.clicked();
            verify(!toggle.checked);
            compare(product.saved.finaleImportEnabled, false);
            compare(product.saved.unrelated, 42);
            toggle.clicked();
            verify(toggle.checked);
            compare(product.saved.finaleImportEnabled, true);
            compare(product.writes, 2);
        }
        function test_measurePreferencesStayInTheirOwnModule() {
            const page = createTemporaryObject(panel, view);
            verify(page);
            const c = findChild(page, "useSelectedMeasures_clef");
            const m = findChild(page, "useSelectedMeasures_meter");
            const k = findChild(page, "useSelectedMeasures_key");
            verify(c && m && k && c.enabled && m.enabled && k.enabled);
            verify(c.checked && m.checked && !k.checked);
            c.forceActiveFocus();
            keyClick(Qt.Key_Space);
            tryVerify(() => clefScope.saved.useSelectedMeasures === false);
            compare(clefScope.saved.unrelated, 5);
            compare(clefScope.writes, 1);
            compare(meterScope.writes, 0);
            compare(keyScope.writes, 0);
            compare(product.writes, 0);
        }
        function test_individualChoicesRemainWhenMasterIsOff() {
            const page = createTemporaryObject(panel, view);
            verify(page);
            const master = findChild(page, "showRepriseToolbar");
            const clef = findChild(page, "show_clef-picker-choose");
            const speedy = findChild(page, "show_speed-entry-computer-keyboard-toolbar");
            const articulations = findChild(page, "show_metatools-articulations");
            tryVerify(() => clef && speedy && articulations && master);
            verify(master.checked && clef.checked && !speedy.checked && !articulations.checked);
            clef.forceActiveFocus();
            keyClick(Qt.Key_Space);
            tryVerify(() => product.saved.toolbarButtonOverrides["clef-picker-choose"] === false);
            speedy.forceActiveFocus();
            keyClick(Qt.Key_Space);
            tryVerify(() => product.saved.toolbarButtonOverrides["speed-entry-computer-keyboard-toolbar"] === true);
            master.forceActiveFocus();
            keyClick(Qt.Key_Space);
            verify(!clef.enabled && !speedy.enabled && !master.checked);
            compare(product.saved.hideRepriseToolbar, true);
            keyClick(Qt.Key_Space);
            verify(clef.enabled && speedy.enabled && !clef.checked && speedy.checked);
            compare(product.saved.unrelated, 42);
            compare(meta.writes, 0);
            compare(speed.writes, 0);
        }
    }
}
