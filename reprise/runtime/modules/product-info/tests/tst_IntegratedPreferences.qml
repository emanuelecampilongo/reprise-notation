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

        function visit(page, index) {
            const tab = findChild(page, "reprisePreferencesTab" + index);
            verify(tab && tab.visible);
            mouseClick(tab);
            tryCompare(page, "currentTab", index);
            tryCompare(tab, "checked", true);
            return tab;
        }
        function openPanel(page, buttonName, dialogName) {
            const button = findChild(page, buttonName);
            const dialog = findChild(page, dialogName);
            verify(button && button.visible && dialog && !dialog.isOpened);
            mouseClick(button);
            tryCompare(dialog, "isOpened", true);
            return dialog;
        }
        function closePanel(dialog) {
            dialog.close();
            tryCompare(dialog, "isOpened", false);
        }
        function test_defaultToolsAndNavigationDoNotWritePreferences() {
            const page = createTemporaryObject(panel, view, {
                captureShortcut: () => "",
                lookupShortcut: () => ({exact: [], prefixes: []})
            });
            verify(page);
            const stores = [product, speed, meta, clefScope, meterScope, keyScope];
            const before = stores.map(store => JSON.stringify(store.read()));
            tryCompare(page, "currentTab", 0);
            const toolbar = findChild(page, "showRepriseToolbar");
            const speedy = findChild(page, "show_speed-entry-computer-keyboard-toolbar");
            const laptop = findChild(page, "finaleSimpleLaptop");
            verify(toolbar && speedy && laptop);
            verify(toolbar.visible && toolbar.checked && speedy.visible && !speedy.checked && !laptop.visible);
            const keyboard = visit(page, 1);
            verify(!toolbar.visible && laptop.visible);
            keyboard.forceActiveFocus();
            keyClick(Qt.Key_Right);
            tryCompare(page, "currentTab", 2);
            const groupIds = ["selection", "entry", "copy", "palettes", "symbols"];
            for (const id of groupIds) {
                const group = findChild(page, "reprisePreferencesGroup_" + id);
                verify(group && !group.expanded);
            }
            const selection = findChild(page, "reprisePreferencesGroup_selection");
            const header = findChild(selection, "reprisePreferencesGroup_selection_header");
            const gesture = findChild(selection, "finaleBehavior_leftRectangleSelection");
            verify(header && header.visible && gesture && !gesture.visible);
            header.forceActiveFocus();
            keyClick(Qt.Key_Return);
            tryCompare(selection, "expanded", true);
            tryCompare(gesture, "visible", true);
            keyClick(Qt.Key_Space);
            tryCompare(selection, "expanded", false);
            tryCompare(gesture, "visible", false);

            visit(page, 3);
            verify(!findChild(page, "finaleImportEnabled").visible);
            const palettes = findChild(page, "reprisePreferencesGroup_palettes");
            const clefs = findChild(palettes, "hideNativeClefs");
            const palettesHeader = findChild(palettes, "reprisePreferencesGroup_palettes_header");
            verify(palettesHeader && palettesHeader.visible && clefs && !clefs.visible);
            mouseClick(palettesHeader);
            tryCompare(palettes, "expanded", true);
            tryCompare(clefs, "visible", true);
            visit(page, 1);
            closePanel(openPanel(page, "repriseShortcutsConfigure", "repriseShortcutsPanel"));
            closePanel(openPanel(page, "metatoolsConfigure", "repriseMetaToolsPanel"));
            visit(page, 0);
            verify(toolbar.visible && toolbar.checked && speedy.visible && !speedy.checked && !laptop.visible);
            for (let i = 0; i < stores.length; ++i) {
                compare(stores[i].writes, 0);
                compare(JSON.stringify(stores[i].read()), before[i]);
            }
        }
        function test_scoreShortcutUsesActiveConflictsAndDoesNotTouchMetatools() {
            const page = createTemporaryObject(panel, view, {
                captureShortcut: (key, modifiers) => key === Qt.Key_J ? "Ctrl+J" : "",
                lookupShortcut: stroke => stroke === "Ctrl+J"
                    ? {exact: ["Azione nativa"], prefixes: []} : {exact: [], prefixes: []}
            });
            verify(page);
            visit(page, 1);
            const dialog = openPanel(page, "repriseShortcutsConfigure", "repriseShortcutsPanel");
            const table = findChild(page, "repriseScoreShortcutTable");
            verify(table);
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
            closePanel(dialog);
        }
        function test_unifiedMetatoolsEditorKeepsContextsSeparate() {
            const page = createTemporaryObject(panel, view, {
                captureShortcut: () => "",
                lookupShortcut: () => ({exact: [], prefixes: []})
            });
            verify(page);
            visit(page, 1);
            const shortcuts = openPanel(page, "repriseShortcutsConfigure", "repriseShortcutsPanel");
            const shortcut = findChild(page, "repriseScoreShortcutTable");
            verify(shortcut && shortcut.visible);
            closePanel(shortcuts);

            const metaDialog = openPanel(page, "metatoolsConfigure", "repriseMetaToolsPanel");
            verify(!shortcuts.isOpened);
            tryVerify(() => !!findChild(page, "repriseMetatoolsTool"));
            const tools = findChild(page, "repriseMetatoolsTool");
            tryCompare(tools, "visible", true);
            compare(tools.model.map(row => row.value).join(","), "A,E,clef,meter,key");
            tools.activated(2, "clef");
            tryVerify(() => !!findChild(page, "measureMetatoolsAssignmentTable"));
            tools.activated(1, "E");
            tryVerify(() => !!findChild(page, "metatoolsAssignmentTable"));
            closePanel(metaDialog);
            verify(!shortcuts.isOpened);
            compare(product.writes + speed.writes + meta.writes + clefScope.writes + meterScope.writes + keyScope.writes, 0);
        }

        function test_laptopAndTabOptionsAreIndependentAndOffByDefault() {
            const page = createTemporaryObject(panel, view);
            verify(page);
            visit(page, 1);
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
            visit(page, 3);
            const symbols = findChild(page, "reprisePreferencesGroup_symbols");
            verify(symbols && !symbols.expanded);
            mouseClick(findChild(symbols, "reprisePreferencesGroup_symbols_header"));
            tryCompare(symbols, "expanded", true);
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
            visit(page, 3);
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
            visit(page, 2);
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
