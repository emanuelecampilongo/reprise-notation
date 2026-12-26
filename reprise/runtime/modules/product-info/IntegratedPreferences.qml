// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui as MuseUi
import Muse.UiComponents as MuseControls
import Muse.Shortcuts as MuseShortcuts
import "score-shortcuts.js" as ScoreShortcuts
import "score-display-colors.js" as ScoreDisplayColors
import "../shared-ui" as RepriseUi
import "../metatools" as Metatools

ColumnLayout {
    id: root
    required property var metatoolsStorage
    required property var speedEntryStorage
    required property var productStorage
    required property var clefStorage
    required property var meterStorage
    required property var keyStorage
    property string languageTag: Qt.locale().name
    property bool shortcutNavigationAvailable: false
    property var captureShortcut
    property var lookupShortcut
    property var bundledReaderPreference: ({})
    readonly property bool finaleReaderAvailable: bundledReaderPreference.key === "finaleImportEnabled"
    readonly property bool finaleImportEnabled: finaleReaderAvailable && (state.value?.finaleImportEnabled === true
        || (typeof state.value?.finaleImportEnabled === "undefined" && bundledReaderPreference.defaultEnabled === true))
    readonly property bool italian: /^it(?:[-_]|$)/i.test(languageTag)
    readonly property bool toolbarVisible: state.value?.hideRepriseToolbar !== true
    readonly property bool editable: typeof state.revision === "string"
    property var state: ({})
    property var meta: ({})
    property var speed: ({})
    property var measureSettings: ({})
    property bool conflict: false
    readonly property int currentTab: categoryTabs.currentIndex
    readonly property bool shortcutsExpanded: shortcutsPanel.isOpened
    property bool desktopShortcutAvailable: false
    property string desktopShortcutLabel: ""
    property string desktopShortcutResult: ""
    property var desktopShortcutAction
    property var desktopShortcutNavigationPanel
    readonly property var scoreDisplayColors: state.value?.scoreDisplayColors || ({})
    readonly property bool scoreDisplayColorsEnabled: ScoreDisplayColors.isEnabled(scoreDisplayColors)
    readonly property bool shortcutsCustomized: Object.keys(state.value?.scoreShortcuts || {}).length > 0
        || ["finaleSimpleLaptop", "finaleTabExtendedFrets", "finaleTabKeypad"].some(key => state.value?.[key] === true)
    function resetShortcuts() {
        if (!editable || !shortcutsCustomized) return;
        const next = Object.assign({}, state.value);
        for (const key of ["scoreShortcuts", "finaleSimpleLaptop", "finaleTabExtendedFrets", "finaleTabKeypad"])
            delete next[key];
        conflict = !productStorage.compareAndSet(state.revision, next);
        refresh();
    }
    function shortcutWarning(keys) {
        const report = conflictsFor(keys);
        return [
            report.exact.length ? word("Already used in the active profile: %1.", "Già assegnata nel profilo attivo: %1.").arg(report.exact.join(", ")) : "",
            report.prefixes.length ? word("Starts a multi-key shortcut for %1. That shortcut keeps precedence.", "È il primo tasto della sequenza per %1. La sequenza mantiene la precedenza.").arg(report.prefixes.join(", ")) : ""
        ].filter(Boolean).join("\n");
    }
    function editBinding(token) {
        if (!editable || typeof captureShortcut !== "function") return;
        const row = bindingTable.rows.find(item => item.token === token);
        if (!row) return;
        shortcutLoader.active = true;
        const shortcutEditor = shortcutLoader.item;
        shortcutEditor.bindingId = token;
        shortcutEditor.oldKeys = row.assigned.join(", ");
        shortcutEditor.functionName = row.label;
        shortcutEditor.pending = undefined;
        shortcutEditor.note = "";
        shortcutEditor.open();
    }
    signal shortcutsRequested()
    implicitWidth: 600
    spacing: 9

    readonly property var buttons: [
        ["clef-picker-choose", "Clef", "Chiave", ""], ["meter-picker-choose", "Meter", "Metro", ""],
        ["key-picker-choose", "Key", "Tonalità", ""], ["speed-entry-computer-keyboard-toolbar", "Speed Entry", "Speed Entry", "speed"],
        ["smart-slur-toggle", "Smart Shape", "Smart Shape", ""], ["metatools-articulations", "Articulations", "Articolazioni", "meta"],
        ["metatools-expressions", "Expressions", "Espressioni", "meta"], ["volta-picker-choose", "Repeats", "Ripetizioni", ""],
        ["normal-mode", "Selection", "Seleziona", ""]
    ]
    readonly property var nativePaletteOptions: [
        ["hideNativeClefs", "Hide the Clefs palette", "Nascondi la tavolozza delle chiavi"],
        ["hideNativeMeters", "Hide the Time Signatures palette", "Nascondi la tavolozza delle indicazioni di tempo"],
        ["hideNativeKeys", "Hide the Key Signatures palette", "Nascondi la tavolozza delle tonalità"]
    ]
    readonly property var nativeSymbolOptions: [
        ["hideDuplicateDynamics", "Hide dynamics also available in Expressions", "Nascondi le dinamiche disponibili in Espressioni"],
        ["hideDuplicateShapes", "Hide the slur available in Smart Shape", "Nascondi la legatura di frase disponibile in Smart Shape"],
        ["hideDuplicateArticulations", "Hide accents, staccato, tenuto and marcato available in Articulations", "Nascondi accenti, staccato, tenuto e marcato disponibili in Articolazioni"],
        ["hideDuplicateRepeats", "Hide repeat barlines available in Repeats", "Nascondi le stanghette di ritornello disponibili in Ripetizioni"]
    ]

    function word(en, it) { return italian ? it : en; }
    function refresh() {
        state = productStorage.read();
        meta = metatoolsStorage.read().value || ({});
        speed = speedEntryStorage.read().value || ({});
        measureSettings = ({ clef: clefStorage.read(),
                             meter: meterStorage.read(),
                             key: keyStorage.read() });
    }
    function conflictsFor(sequences) {
        const exact = new Set();
        const prefixes = new Set();
        if (typeof lookupShortcut === "function") {
            for (const sequence of sequences) {
                const report = lookupShortcut(sequence);
                for (const name of report?.exact || []) exact.add(sequence + ": " + name);
                for (const name of report?.prefixes || []) prefixes.add(sequence + ": " + name);
            }
        }
        return {exact: [...exact], prefixes: [...prefixes]};
    }
    function setScoreShortcut(id, sequence) {
        const next = Object.assign({}, state.value?.scoreShortcuts);
        if (sequence === undefined)
            delete next[id];
        else
            next[id] = sequence;
        write("scoreShortcuts", next);
    }
    function shown(row) {
        const direct = state.value?.toolbarButtonOverrides?.[row[0]];
        if (typeof direct === "boolean") return direct;
        const settings = row[3] === "meta" ? meta : row[3] === "speed" ? speed : null;
        const name = row[3] === "meta" ? row[0].substring("metatools-".length)
                   : row[3] === "speed" ? "computer-keyboard-toolbar" : "";
        return settings?.hiddenToolbarActions?.[name] !== true;
    }
    function write(key, value) {
        if (!editable) return;
        const next = Object.assign({}, state.value);
        next[key] = value;
        conflict = !productStorage.compareAndSet(state.revision, next);
        refresh();
    }
    function setSpeedEntryOption(key, enabled) {
        const previous = speedEntryStorage.read();
        if (typeof previous.revision !== "string") return;
        const next = Object.assign({}, previous.value);
        if (enabled)
            delete next[key];
        else
            next[key] = false;
        conflict = !speedEntryStorage.compareAndSet(previous.revision, next);
        refresh();
    }
    function setFinaleBehavior(key, enabled) {
        const behaviors = Object.assign({}, state.value?.finaleBehaviors);
        if (enabled)
            delete behaviors[key];
        else
            behaviors[key] = false;
        write("finaleBehaviors", behaviors);
    }
    function updateDisplayColors(enabled, colors) {
        write("scoreDisplayColors", {enabled: enabled, colors: colors || ({})});
    }
    function editDisplayColor(id, swatch) {
        const color = ScoreDisplayColors.normalizedColor(swatch);
        if (!scoreDisplayColorsEnabled || !color) return;
        const custom = Object.assign({}, scoreDisplayColors.colors);
        custom[id] = color;
        updateDisplayColors(true, custom);
    }
    function setMeasureContextAction(code, visible) {
        const next = Object.assign({}, state.value?.measureContextActions);
        next[code] = visible;
        write("measureContextActions", next);
    }
    function setMeasurePreference(name, enabled, option = "useSelectedMeasures") {
        const port = ({clef: clefStorage, meter: meterStorage, key: keyStorage})[name];
        const initial = measureSettings[name];
        if (!port || typeof initial?.revision !== "string") return;
        const next = Object.assign({}, initial.value);
        next[option] = enabled;
        conflict = !port.compareAndSet(initial.revision, next);
        refresh();
    }
    function showButton(action, visible) {
        const changes = Object.assign({}, state.value?.toolbarButtonOverrides);
        changes[action] = visible;
        write("toolbarButtonOverrides", changes);
    }
    Component.onCompleted: refresh()

    component SectionTitle: MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        font.bold: true
    }
    component HelpText: MuseControls.StyledTextLabel {
        Layout.preferredWidth: 0
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignLeft
        Layout.minimumWidth: 0
        wrapMode: Text.WordWrap
        font.italic: true
        color: ui.theme.fontSecondaryColor
    }
    component Rule: Rectangle {
        Layout.fillWidth: true
        Layout.topMargin: 7
        Layout.bottomMargin: 4
        implicitHeight: 1
        color: Qt.rgba(0.5, 0.5, 0.5, 0.35)
    }
    component Toggle: RepriseUi.CheckToggle {
        Layout.minimumWidth: 0
        Layout.fillWidth: true
    }

    component DescribedControl: GridLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 0
        Layout.maximumWidth: root.width
        columns: root.width >= 480 ? 2 : 1
        columnSpacing: 16
        rowSpacing: 4
    }


    TabBar {
        id: categoryTabs
        objectName: "reprisePreferencesTabs"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 0
        Layout.preferredHeight: 36
        padding: 0
        spacing: 0

        readonly property var labels: [
            [root.word("Tools", "Strumenti"), root.word("Tools", "Strumenti")],
            [root.word("Keyboard", "Tastiera"), root.word("Keyboard", "Tastiera")],
            [root.word("Editing and mouse", "Modifica e mouse"), root.word("Editing", "Modifica")],
            [root.word("Appearance and files", "Aspetto e file"), root.word("Appearance", "Aspetto")]
        ]
        readonly property bool compact: naturalTotal(false) > root.width
        readonly property real preferredTotal: naturalTotal(compact)
        function naturalWidth(label) {
            return Math.max(72, Math.ceil(tabMetrics.advanceWidth(label)) + 25);
        }
        function naturalTotal(useCompact) {
            return labels.reduce((sum, label) => sum + naturalWidth(label[useCompact ? 1 : 0]), 0);
        }

        FontMetrics {
            id: tabMetrics
            font.family: ui.theme.bodyFont.family
            font.pixelSize: ui.theme.bodyFont.pixelSize
        }

        Accessible.name: root.word("Reprise preferences categories", "Categorie delle preferenze di Reprise")
        background: Item {
            Rectangle {
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                height: 1
                color: ui.theme.strokeColor
            }
        }

        Repeater {
            model: categoryTabs.labels
            delegate: TabButton {
                id: tab
                required property int index
                required property var modelData
                objectName: "reprisePreferencesTab" + index
                text: modelData[0]
                readonly property string displayedText: modelData[categoryTabs.compact ? 1 : 0]
                // Measure the label using the same font in every state. The
                // parent page, not the TabBar's implicit width, sets the cap.
                width: categoryTabs.naturalWidth(displayedText)
                    * Math.min(1, root.width / Math.max(1, categoryTabs.preferredTotal))
                implicitHeight: 36
                height: implicitHeight
                leftPadding: 12
                rightPadding: 12
                topPadding: 0
                bottomPadding: 0
                focusPolicy: checked ? Qt.StrongFocus : Qt.ClickFocus
                Accessible.name: text
                Accessible.description: checked ? root.word("Current category", "Categoria attiva") : ""

                function step(delta) {
                    const next = (index + (categoryTabs.mirrored ? -delta : delta) + 4) % 4;
                    categoryTabs.setCurrentIndex(next);
                    categoryTabs.itemAt(next).forceActiveFocus(delta < 0 ? Qt.BacktabFocusReason : Qt.TabFocusReason);
                }
                Keys.onLeftPressed: step(-1)
                Keys.onRightPressed: step(1)

                contentItem: MuseControls.StyledTextLabel {
                    text: tab.displayedText
                    color: tab.checked ? ui.theme.fontPrimaryColor : ui.theme.fontSecondaryColor
                    horizontalAlignment: Text.AlignLeft
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.NoWrap
                    maximumLineCount: 1
                    elide: Text.ElideRight
                }
                background: Item {
                    Rectangle {
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        height: 2
                        color: ui.theme.accentColor
                        visible: tab.checked
                    }
                    Rectangle {
                        anchors { fill: parent; margins: 2; bottomMargin: 4 }
                        color: "transparent"
                        border.width: 1
                        border.color: ui.theme.focusColor
                        visible: tab.visualFocus
                    }
                }
            }
        }
    }

    MuseControls.StyledTextLabel {
        objectName: "reprisePreferencesPageTitle"
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 0
        Layout.topMargin: 5
        text: categoryTabs.labels[root.currentTab]?.[0] ?? ""
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.Wrap
        font.bold: true
        font.pixelSize: Math.round(ui.theme.bodyFont.pixelSize * 1.4)
        Accessible.role: Accessible.Heading
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        visible: root.currentTab === 0
        spacing: 9
        SectionTitle { text: root.word("Reprise toolbar", "Barra degli strumenti di Reprise") }
        Toggle {
            objectName: "showRepriseToolbar"
            text: root.word("Show the Reprise toolbar", "Mostra la barra degli strumenti di Reprise")
            checked: root.toolbarVisible
            enabled: root.editable
            onClicked: root.write("hideRepriseToolbar", checked)
        }
        SectionTitle { text: root.word("Visible buttons", "Pulsanti visibili") }
        HelpText {
            text: root.word("Your button choices are kept when you hide the toolbar. Assigned shortcuts are unchanged.",
                            "Le scelte dei pulsanti vengono conservate quando nascondi la barra. Le scorciatoie assegnate non cambiano.")
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            columns: root.width >= 424 ? 3 : root.width >= 300 ? 2 : 1
            uniformCellWidths: true
            rowSpacing: 5
            columnSpacing: 12
            Repeater {
                model: root.buttons
                delegate: Toggle {
                    required property var modelData
                    objectName: "show_" + modelData[0]
                    Layout.fillWidth: true
                    enabled: root.editable && root.toolbarVisible
                    text: root.word(modelData[1], modelData[2])
                    checked: root.shown(modelData)
                    onClicked: root.showButton(modelData[0], !checked)
                }
            }
        }
        Rule {}
        SectionTitle { text: "Speed Entry" }
        HelpText {
            text: root.word("With compatible MIDI input connected, hold one or more notes on the MIDI keyboard and then choose a duration. When no compatible input is connected, Speed Entry uses the computer keyboard.",
                            "Con un ingresso MIDI compatibile collegato, tieni premute una o più note e poi scegli la durata. Senza un ingresso compatibile, Speed Entry usa la tastiera del computer.")
        }
        GridLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            columns: root.width >= 520 ? 2 : 1
            uniformCellWidths: true
            columnSpacing: 12
            rowSpacing: 5
            Toggle {
                objectName: "useHeldMidiPitches"
                Layout.fillWidth: true
                text: root.word("Use held MIDI notes to enter pitches", "Usa le note MIDI tenute premute per inserire le altezze")
                checked: root.speed.useHeldMidiPitches !== false
                onClicked: root.setSpeedEntryOption("useHeldMidiPitches", !checked)
            }
            Repeater {
                model: [
                    ["measureNavigation", "Use [ and ] to move to adjacent measures", "Usa [ e ] per passare alla battuta precedente o successiva"],
                    ["cursorOnlyPointer", "Move the cursor with a click without inserting notes", "Sposta il cursore con un clic senza inserire note"],
                    ["pitchCursorOverlay", "Show the Speed Entry pitch marker", "Mostra il segnalino dell'altezza di Speed Entry"]
                ]
                delegate: Toggle {
                    required property var modelData
                    objectName: "speedEntry_" + modelData[0]
                    text: root.word(modelData[1], modelData[2])
                    checked: root.speed[modelData[0]] !== false
                    onClicked: root.setSpeedEntryOption(modelData[0], !checked)
                }
            }
        }
        HelpText {
            text: root.word("Turn off cursor-only clicking to use native note insertion with the mouse. Cursor options take effect the next time Speed Entry is activated.",
                            "Disattiva lo spostamento del solo cursore per tornare all'inserimento nativo delle note con il mouse. Le opzioni del cursore valgono dalla prossima attivazione di Speed Entry.")
        }
        Rule {}
        SectionTitle { text: root.word("Repeats", "Ripetizioni") }
        DescribedControl {
            Toggle {
                Layout.fillWidth: false
                Layout.preferredWidth: root.width >= 480 ? Math.floor((root.width - 16) * 0.46) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignTop
                objectName: "showRepeatsInContextMenu"
                text: root.word("Show Repeats commands in the context menu", "Mostra i comandi di Ripetizioni nel menu contestuale")
                checked: root.state.value?.measureContextActions?.["volta-picker-edit-selection"] !== false
                enabled: root.editable
                onClicked: root.setMeasureContextAction("volta-picker-edit-selection", !checked)
            }
            HelpText {
                Layout.preferredWidth: root.width >= 480 ? Math.ceil((root.width - 16) * 0.54) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
                text: root.word("With the Repeats tool active, right-click a measure to open the quick Repeats menu.",
                                "Con lo strumento Ripetizioni attivo, fai clic destro su una battuta per aprire il menu rapido di Ripetizioni.")
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        visible: root.currentTab === 1
        spacing: 9
        SectionTitle { text: root.word("Keyboard shortcuts", "Scorciatoie da tastiera") }
        HelpText {
            text: root.word("Configure native MuseScore commands and choose the Finale 27 preset in the Shortcuts page. Native assignments stay in their own profile.",
                            "Configura i comandi nativi di MuseScore e scegli il profilo Finale 27 nella scheda Scorciatoie. Le assegnazioni native restano nel loro profilo.")
        }
        RepriseUi.ActionButton {
            objectName: "metatoolsGoToShortcuts"
            text: root.word("Go to Shortcuts", "Vai a Scorciatoie")
            visible: root.shortcutNavigationAvailable
            onClicked: root.shortcutsRequested()
        }
        DescribedControl {
            Toggle {
                Layout.fillWidth: false
                Layout.preferredWidth: root.width >= 480 ? Math.floor((root.width - 16) * 0.46) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignTop
                objectName: "finaleSimpleLaptop"
                text: root.word("Laptop keys for Finale 27 Simple Entry", "Tasti da portatile per Inserimento semplice (Finale 27)")
                enabled: root.editable
                checked: root.state.value?.finaleSimpleLaptop === true
                onClicked: root.write("finaleSimpleLaptop", !checked)
            }
            HelpText {
                Layout.preferredWidth: root.width >= 480 ? Math.ceil((root.width - 16) * 0.54) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
                text: root.word("In Simple Entry, number-row keys 0–8 choose durations and function keys add intervals. The numeric keypad and other modes are unchanged.",
                                "In Inserimento semplice, i tasti 0–8 della fila superiore scelgono le durate e i tasti funzione aggiungono intervalli. Il tastierino e le altre modalità non cambiano.")
            }
        }
        DescribedControl {
            Toggle {
                Layout.fillWidth: false
                Layout.preferredWidth: root.width >= 480 ? Math.floor((root.width - 16) * 0.46) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignTop
                objectName: "finaleTabExtendedFrets"
                text: root.word("Finale 27 tablature: Ctrl + keypad for frets 10–19", "Tablatura Finale 27: Ctrl + tastierino per i tasti 10–19")
                enabled: root.editable
                checked: root.state.value?.finaleTabExtendedFrets === true
                onClicked: root.write("finaleTabExtendedFrets", !checked)
            }
            HelpText {
                Layout.preferredWidth: root.width >= 480 ? Math.ceil((root.width - 16) * 0.54) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
                text: root.word("With a tablature staff active, Ctrl and a keypad digit enter frets 10–19.", "In un rigo di tablatura, Ctrl e una cifra del tastierino inseriscono i tasti 10–19.")
            }
        }
        DescribedControl {
            Toggle {
                Layout.fillWidth: false
                Layout.preferredWidth: root.width >= 480 ? Math.floor((root.width - 16) * 0.46) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignTop
                objectName: "finaleTabKeypad"
                text: root.word("Finale 27 tablature: use the keypad for frets 0-9", "Tablatura Finale 27: usa il tastierino per i tasti 0-9")
                enabled: root.editable
                checked: root.state.value?.finaleTabKeypad === true
                onClicked: root.write("finaleTabKeypad", !checked)
            }
            HelpText {
                Layout.preferredWidth: root.width >= 480 ? Math.ceil((root.width - 16) * 0.54) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
                text: root.word("In tablature entry, keypad digits enter fret numbers instead of choosing durations. Choose durations in the note-input toolbar.",
                                "In inserimento su tablatura, le cifre del tastierino inseriscono i tasti anzich\u00e9 scegliere le durate. Per le durate usa la barra di inserimento note.")
            }
        }

        Rule {}
        SectionTitle { text: root.word("Reprise commands", "Comandi di Reprise") }
        Flow {
            Layout.fillWidth: true
            spacing: 8
            RepriseUi.ActionButton {
                id: shortcutsButton
                objectName: "repriseShortcutsConfigure"
                visible: typeof root.captureShortcut === "function" && typeof root.lookupShortcut === "function"
                text: root.word("Reprise Shortcuts", "Scorciatoie di Reprise")
                activeFocusOnTab: true
                Keys.onReturnPressed: shortcutsButton.clicked(null)
                Keys.onSpacePressed: shortcutsButton.clicked(null)
                onClicked: if (!metaPanel.isOpened) shortcutsPanel.open()
            }
            RepriseUi.ActionButton {
                id: metaButton
                objectName: "metatoolsConfigure"
                text: root.word("Configure Metatools", "Configura MetaTool")
                activeFocusOnTab: true
                Keys.onReturnPressed: metaButton.clicked(null)
                Keys.onSpacePressed: metaButton.clicked(null)
                onClicked: if (!shortcutsPanel.isOpened) metaPanel.open()
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        visible: root.currentTab === 2
        spacing: 9
        SectionTitle { text: root.word("Score editing and mouse gestures", "Modifica della partitura e gesti del mouse") }
        HelpText {
            text: root.word("These options are on by default. Turn one off to remove the Reprise override and let MuseScore handle the gesture where it has a native command. The copy and playback gestures require the Finale 27 profile.",
                            "Queste opzioni sono attive di default. Disattivandone una, togli la modifica di Reprise e lasci a MuseScore la gestione del gesto, se esiste un comando nativo. I gesti di copia e riproduzione richiedono il profilo Finale 27.")
        }
        HelpText {
            text: root.word("After applying articulations or expressions to several targets, only the newly added markings stay selected.",
                            "Dopo avere applicato articolazioni o espressioni a più elementi, restano selezionati solo i segni appena inseriti.")
        }
        Disclosure {
            objectName: "reprisePreferencesGroup_selection"
            heading: root.word("Selection and navigation", "Selezione e navigazione")
            summary: root.word("Selection rectangles, double-click, Enter and Esc", "Selezione a riquadro, doppio clic, Invio ed Esc")
            Repeater {
                model: [
                    ["leftRectangleSelection", "Drag with the left button to select a rectangle, with or without Shift",
                     "Seleziona un riquadro trascinando con il tasto sinistro, con o senza Maiusc"],
                    ["rightRectangleSelection", "Drag with the right button to select a rectangle; click to open the context menu",
                     "Seleziona un riquadro trascinando con il tasto destro; fai clic per aprire il menu contestuale"],
                    ["selectionDoubleClick", "Double-click or press Enter on one selected note or marking to switch tools; double-click measure surfaces to extend selection",
                     "Usa il doppio clic, oppure Invio su una singola nota o segno, per cambiare strumento. Fai doppio clic su una battuta per estendere la selezione"],
                    ["escapeToSelection", "Return to Selection and clear the selection with Esc",
                     "Torna a Seleziona e annulla la selezione con Esc"]
                ]
                delegate: GestureToggle {}
            }
        }
        Disclosure {
            objectName: "reprisePreferencesGroup_entry"
            heading: root.word("Entry and editing", "Inserimento e modifica")
            summary: root.word("Articulations, slurs, durations and tool behavior", "Articolazioni, legature, durate e comportamento degli strumenti")
            Repeater {
                model: [
                    ["singleArticulationClick", "With Articulations, click a note without markings to open the picker",
                     "Con Articolazioni, fai clic su una nota senza segni per aprire il selettore"],
                    ["slurDoubleClickNextEntry", "With the slur selected, double-click a note to link it to the next note",
                     "Con la legatura di frase selezionata, fai doppio clic su una nota per legarla alla successiva"],
                    ["noteMarksOnPrevious", "Default to applying entry marks to the previous note (saved native preferences take precedence)",
                     "Applica di base alterazioni, articolazioni e punti alla nota appena inserita (le preferenze native salvate hanno priorità)"],
                    ["writtenDurationDot", "Keep the written duration when adding a dot with the keypad",
                     "Mantieni la durata scritta con il punto del tastierino"],
                    ["shortenExistingChord", "Change the duration of a written note or chord by clicking its notehead",
                     "Cambia la durata di una nota o di un accordo cliccando sulla testa"],
                    ["repitchVerticalDrag", "Re-pitch a written entry at the clicked or dragged pitch",
                     "Reintona una nota o un accordo all'altezza del clic o del trascinamento"],
                    ["simpleEntryVerticalDrag", "Drag individual notes vertically in Simple Entry",
                     "Trascina le singole note verticalmente in Inserimento semplice"],
                    ["exclusiveNoteInput", "Use Reprise tools and note input separately",
                     "Usa gli strumenti di Reprise e l'inserimento note in modo esclusivo"],
                    ["rangeMarkDoubleClick", "Keep the selected measures on double-click with Expressions",
                     "Mantieni le battute selezionate al doppio clic con Espressioni"],
                    ["filteredMarkSelection", "Filter selection and Delete by the active markings tool",
                     "Filtra selezione e Canc in base allo strumento attivo"]
                ]
                delegate: GestureToggle {}
            }
        }
        Disclosure {
            objectName: "reprisePreferencesGroup_copy"
            heading: root.word("Copy and playback", "Copia e riproduzione")
            summary: root.word("Modified clicks for copying, playback and audition", "Copia con modificatori, riproduzione e ascolto")
            Repeater {
                model: [
                    ["measureCopyGestures", "Copy with Ctrl-click, Ctrl+Shift-click or Ctrl+Alt-click",
                     "Copia con Ctrl+clic, Ctrl+Maiusc+clic o Ctrl+Alt+clic"],
                    ["partialCtrlClickCopy", "Copy a partial measure selection with Ctrl-click",
                     "Copia una selezione parziale di battute con Ctrl+clic"],
                    ["clickPlayback", "Start playback from a click with Space or Shift+Space",
                     "Avvia la riproduzione dal clic con Spazio o Maiusc+Spazio"],
                    ["cursorScrub", "Audition under the pointer with Ctrl+Space or Ctrl+Shift+Space",
                     "Ascolta sotto il puntatore con Ctrl+Spazio o Ctrl+Maiusc+Spazio"]
                ]
                delegate: GestureToggle {}
            }
        }
        Rule {}
        SectionTitle { text: root.word("Score changes", "Modifiche alla partitura") }
        HelpText {
            text: root.word("When enabled, double-click with the tool active to use all measures covered by a selection that spans several measures. Without a supported range, the change starts at the measure you click.",
                            "Se attiva, l’opzione usa per intero tutte le battute coperte da una selezione di più battute. Senza un intervallo supportato, la modifica parte dalla battuta su cui fai doppio clic.")
        }
        Repeater {
            model: [
                ["clef", "Use the selected measures for clef changes", "Usa le battute selezionate per i cambi di chiave"],
                ["meter", "Use the selected measures for meter changes", "Usa le battute selezionate per i cambi di metro"],
                ["key", "Use the selected measures for key changes", "Usa le battute selezionate per i cambi di tonalità"]
            ]
            delegate: Toggle {
                required property var modelData
                objectName: "useSelectedMeasures_" + modelData[0]
                Layout.fillWidth: true
                enabled: typeof root.measureSettings[modelData[0]]?.revision === "string"
                checked: root.measureSettings[modelData[0]]?.value?.useSelectedMeasures !== false
                text: root.word(modelData[1], modelData[2])
                onClicked: root.setMeasurePreference(modelData[0], !checked)
            }
        }
        Repeater {
            model: [
                ["cancellationNaturals", "Show cancellation naturals (may change the style of the entire score)", "Mostra i bequadri di annullamento (può modificare lo stile dell’intera partitura)"],
                ["doubleBarline", "Insert a double barline at key signature changes", "Inserisci una doppia stanghetta ai cambi di tonalità"]
            ]
            delegate: Toggle {
                required property var modelData
                objectName: "key_" + modelData[0]
                enabled: typeof root.measureSettings.key?.revision === "string"
                checked: root.measureSettings.key?.value?.[modelData[0]] !== false
                text: root.word(modelData[1], modelData[2])
                onClicked: root.setMeasurePreference("key", !checked, modelData[0])
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        visible: root.currentTab === 3
        spacing: 9
        SectionTitle { text: root.word("Score display colors", "Colori della partitura") }
        Toggle {
            objectName: "scoreDisplayColorsEnabled"
            text: root.word("Use Finale-style score colors", "Usa i colori della partitura in stile Finale")
            enabled: root.editable
            checked: root.scoreDisplayColorsEnabled
            onClicked: root.updateDisplayColors(!checked, root.scoreDisplayColors.colors)
        }
        HelpText {
            text: root.word("These colors are for editing only. They are not saved to the score and do not change publishing, printing or exports. Colors applied to individual items are preserved.",
                            "Questi colori valgono solo durante la modifica. Non vengono salvati nella partitura e non cambiano la vista Pubblica, la stampa o le esportazioni. I colori applicati ai singoli elementi vengono conservati.")
        }
        ColumnLayout {
            id: colorSettings
            visible: root.scoreDisplayColorsEnabled
            Layout.fillWidth: true
            Layout.minimumWidth: 0

            MuseUi.NavigationPanel {
                id: scoreColorNavigation
                name: "RepriseScoreDisplayColors"
                direction: MuseUi.NavigationPanel.Both
                enabled: colorSettings.visible && root.editable
            }
            Rectangle {
                id: colorTable
                objectName: "scoreDisplayColorTable"
                Layout.fillWidth: true
                Layout.preferredHeight: 224
                color: ui.theme.backgroundPrimaryColor
                border.color: ui.theme.strokeColor
                readonly property int swatchWidth: 90
                readonly property int scrollbarInset: 16

                component ColorColumnLabel: MuseControls.StyledTextLabel {
                    leftPadding: 9
                    rightPadding: 6
                    horizontalAlignment: Text.AlignLeft
                    elide: Text.ElideRight
                }
                RowLayout {
                    id: colorHeader
                    anchors { top: parent.top; left: parent.left; right: parent.right; margins: 1; rightMargin: colorTable.scrollbarInset }
                    height: 34
                    spacing: 0
                    ColorColumnLabel { Layout.fillWidth: true; font.bold: true; text: root.word("Category", "Categoria") }
                    ColorColumnLabel { Layout.preferredWidth: colorTable.swatchWidth; font.bold: true; text: root.word("Color", "Colore") }
                }
                MuseControls.StyledListView {
                    id: colorList
                    anchors { top: colorHeader.bottom; bottom: parent.bottom; left: parent.left; right: parent.right; leftMargin: 1; rightMargin: 1; bottomMargin: 1 }
                    clip: true
                    // Keep all swatches available for keyboard navigation and preserve
                    // category identity while the native color dialog is open.
                    cacheBuffer: 16 * 36
                    model: ScoreDisplayColors.categories
                    ScrollBar.vertical: MuseControls.StyledScrollBar {}
                    delegate: Rectangle {
                        id: colorRow
                        required property var modelData
                        required property int index
                        width: colorList.width
                        height: 36
                        color: index % 2 ? ui.theme.backgroundPrimaryColor : ui.theme.backgroundSecondaryColor
                        RowLayout {
                            anchors.fill: parent
                            anchors.rightMargin: colorTable.scrollbarInset - 1
                            spacing: 0
                            ColorColumnLabel {
                                Layout.fillWidth: true
                                Layout.minimumWidth: 0
                                text: root.word(colorRow.modelData.en, colorRow.modelData.it)
                            }
                            MuseControls.ColorPicker {
                                id: colorSwatch
                                objectName: "scoreDisplayColor_" + colorRow.modelData.id
                                Layout.preferredWidth: colorTable.swatchWidth - 8
                                Layout.rightMargin: 8
                                enabled: root.editable
                                color: ScoreDisplayColors.colorFor(colorRow.modelData.id, root.scoreDisplayColors.colors)
                                navigation.panel: scoreColorNavigation
                                navigation.row: colorRow.index
                                navigation.accessible.name: root.word(colorRow.modelData.en, colorRow.modelData.it) + ", " + color
                                onNewColorSelected: function(newColor) { root.editDisplayColor(colorRow.modelData.id, newColor); }
                                Connections {
                                    target: colorSwatch.navigation
                                    function onActiveChanged() {
                                        if (target.active)
                                            colorList.positionViewAtIndex(colorRow.index, ListView.Contain);
                                    }
                                }
                            }
                        }
                    }
                }
            }
            RepriseUi.ActionButton {
                objectName: "resetScoreDisplayColors"
                enabled: root.editable && Object.keys(root.scoreDisplayColors.colors || {}).length > 0
                text: root.word("Restore Finale colors", "Ripristina i colori di Finale")
                navigation.panel: scoreColorNavigation
                navigation.row: ScoreDisplayColors.categories.length
                onClicked: root.updateDisplayColors(true, ({}))
            }
        }
        Rule {}
        SectionTitle { text: root.word("Palettes", "Tavolozze") }
        HelpText {
            text: root.word("These options change only the built-in MuseScore palettes. Custom palettes and the score are not affected.",
                            "Queste opzioni riguardano solo le tavolozze predefinite di MuseScore. Le tavolozze personalizzate e la partitura non cambiano.")
        }
        Disclosure {
            objectName: "reprisePreferencesGroup_palettes"
            heading: root.word("Entire palettes", "Tavolozze intere")
            summary: root.word("Clefs, time signatures and key signatures", "Chiavi, indicazioni di tempo e tonalità")
            Repeater {
                model: root.nativePaletteOptions
                delegate: PaletteToggle {}
            }
        }
        Disclosure {
            objectName: "reprisePreferencesGroup_symbols"
            heading: root.word("Individual symbols", "Singoli simboli")
            summary: root.word("Duplicate dynamics, slurs, articulations and repeats", "Dinamiche, legature, articolazioni e ritornelli già disponibili")
            HelpText {
                text: root.word("Hides only the symbols listed below, including combinations of the listed articulations. The rest of each palette stays visible.",
                                "Nasconde solo i simboli indicati qui sotto, comprese le combinazioni delle articolazioni elencate. Il resto di ogni tavolozza rimane visibile.")
            }
            Repeater {
                model: root.nativeSymbolOptions
                delegate: PaletteToggle {}
            }
        }
        Rule { visible: root.finaleReaderAvailable }
        SectionTitle {
            visible: root.finaleReaderAvailable
            text: root.word("Finale import", "Importazione Finale")
        }
        DescribedControl {
            visible: root.finaleReaderAvailable
            Toggle {
                Layout.fillWidth: false
                Layout.preferredWidth: root.width >= 480 ? Math.floor((root.width - 16) * 0.46) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignTop
                objectName: "finaleImportEnabled"
                visible: root.finaleReaderAvailable
                enabled: root.editable && root.finaleReaderAvailable
                checked: root.finaleImportEnabled
                text: root.word("Allow opening Finale scores (.musx)", "Consenti l’apertura delle partiture Finale (.musx)")
                onClicked: {
                    if (root.finaleReaderAvailable)
                        root.write("finaleImportEnabled", !checked)
                }
            }
            HelpText {
                Layout.preferredWidth: root.width >= 480 ? Math.ceil((root.width - 16) * 0.54) : root.width
                Layout.maximumWidth: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
                visible: root.finaleReaderAvailable
                text: root.word("Experimental, read-only import. Notes and supported markings are converted; the original layout, custom symbols and linked parts may not be preserved. Turn this off to hide the Finale filter and disable opening by drag and drop.",
                                "Importazione sperimentale, in sola lettura. Vengono convertiti le note e i segni supportati; l'impaginazione originale, i simboli personalizzati e le parti collegate potrebbero non essere conservati. Disattiva l'opzione per nascondere il filtro Finale e impedire l'apertura tramite trascinamento.")
            }
        }

        Rule { visible: root.desktopShortcutAvailable }
        SectionTitle {
            visible: root.desktopShortcutAvailable
            text: root.word("Desktop shortcut", "Collegamento sul desktop")
        }
        RepriseUi.ActionButton {
            objectName: "repriseCreateDesktopShortcut"
            Layout.alignment: Qt.AlignLeft
            visible: root.desktopShortcutAvailable
            text: root.desktopShortcutLabel
            navigation.name: "CreateRepriseDesktopShortcut"
            navigation.panel: root.desktopShortcutNavigationPanel
            navigation.row: 0
            onClicked: if (typeof root.desktopShortcutAction === "function") root.desktopShortcutAction()
        }
        MuseControls.StyledTextLabel {
            objectName: "repriseDesktopShortcutResult"
            Layout.fillWidth: true
            visible: root.desktopShortcutAvailable && text.length > 0
            text: root.desktopShortcutResult
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
    }


    // Expanded is presentation only. The original controls remain bound to
    // the same Preferences draft while their group is closed.
    component Disclosure: ColumnLayout {
        id: group
        required property string heading
        required property string summary
        property bool expanded: false
        default property alias entries: groupContents.data

        Layout.fillWidth: true
        Layout.minimumWidth: 0
        spacing: 6

        Button {
            id: disclosure
            objectName: group.objectName + "_header"
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: 0
            padding: 8
            focusPolicy: Qt.StrongFocus
            text: group.heading
            Accessible.name: group.heading
            Accessible.description: group.summary + ". " + (group.expanded
                ? root.word("Expanded", "Espanso") : root.word("Collapsed", "Chiuso"))
            function toggleFromKey(event) {
                event.accepted = true;
                if (!event.isAutoRepeat)
                    group.expanded = !group.expanded;
            }
            onClicked: group.expanded = !group.expanded
            Keys.onReturnPressed: event => toggleFromKey(event)
            Keys.onEnterPressed: event => toggleFromKey(event)
            Keys.onSpacePressed: event => toggleFromKey(event)

            background: Rectangle {
                radius: 3
                color: disclosure.hovered || disclosure.down ? ui.theme.buttonColor : ui.theme.backgroundPrimaryColor
                border.width: 1
                border.color: disclosure.activeFocus ? ui.theme.accentColor : ui.theme.strokeColor
            }
            contentItem: RowLayout {
                spacing: 10
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    spacing: 2
                    SectionTitle { text: group.heading; wrapMode: Text.Wrap }
                    HelpText { text: group.summary; font.italic: false }
                }
                MuseControls.StyledTextLabel {
                    text: group.expanded ? "\u25BE" : "\u25B8"
                    Accessible.ignored: true
                }
            }
        }

        ColumnLayout {
            id: groupContents
            visible: group.expanded
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.leftMargin: 12
            spacing: 7
        }
    }

    component GestureToggle: Toggle {
        required property var modelData
        objectName: "finaleBehavior_" + modelData[0]
        text: root.word(modelData[1], modelData[2])
        enabled: root.editable && (modelData[0] !== "partialCtrlClickCopy"
            || root.state.value?.finaleBehaviors?.measureCopyGestures !== false)
            && (modelData[0] !== "singleArticulationClick" || (root.state.value?.finaleBehaviors?.leftRectangleSelection !== false
                && root.state.value?.finaleBehaviors?.filteredMarkSelection !== false))
        checked: root.state.value?.finaleBehaviors?.[modelData[0]] !== false
        onClicked: root.setFinaleBehavior(modelData[0], !checked)
    }

    component PaletteToggle: Toggle {
        required property var modelData
        objectName: modelData[0]
        enabled: root.editable
        text: root.word(modelData[1], modelData[2])
        checked: root.state.value?.[modelData[0]] === true
        onClicked: root.write(modelData[0], !checked)
    }

    component EditorPanel: MuseControls.StyledDialogView {
        id: frame
        property Item opener
        default property alias panelData: editorColumn.data
        contentWidth: Math.min(640, Math.max(320, root.Screen.desktopAvailableWidth - 72))
        contentHeight: Math.min(editorColumn.implicitHeight + 48, Math.max(240, root.Screen.desktopAvailableHeight - 124))
        margins: 16
        modal: true
        onClosed: if (opener && opener.visible) opener.forceActiveFocus()

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            MuseControls.StyledFlickable {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: width
                contentHeight: editorColumn.implicitHeight
                ScrollBar.vertical: MuseControls.StyledScrollBar {}
                ColumnLayout {
                    id: editorColumn
                    width: parent ? Math.max(0, parent.width - 14) : 0
                }
            }

            RepriseUi.ActionButton {
                Layout.alignment: Qt.AlignRight
                text: root.word("Close", "Chiudi")
                navigation.name: "Close"
                navigation.panel: closeNavigation
                navigation.row: 0
                activeFocusOnTab: true
                Keys.onReturnPressed: frame.close()
                Keys.onSpacePressed: frame.close()
                onClicked: frame.close()
            }
        }
        MuseUi.NavigationPanel {
            id: closeNavigation
            name: "CloseReprisePreferencesEditor"
            section: frame.navigationSection
            enabled: frame.isOpened
            order: 20
        }
    }

    EditorPanel {
        id: shortcutsPanel
        objectName: "repriseShortcutsPanel"
        opener: shortcutsButton
        title: root.word("Reprise Shortcuts", "Scorciatoie di Reprise")
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 9
            HelpText {
                text: root.word("These Reprise shortcuts use the additional APIs. With Finale 27, they take precedence over identical MuseScore shortcuts only in the contexts shown. Elsewhere, the native assignments still work. Editing this table does not change the active MuseScore profile.",
                    "Queste scorciatoie di Reprise usano le nuove API. Con Finale 27 hanno la precedenza sulle combinazioni identiche di MuseScore solo nei contesti indicati. Altrove continuano a funzionare le assegnazioni native. Le modifiche a questa tabella non cambiano il profilo di MuseScore.")
            }
            RepriseUi.PreferenceTable {
                id: bindingTable
                objectName: "repriseScoreShortcutTable"
                Layout.fillWidth: true
                Layout.preferredHeight: 278
                italian: root.italian
                editable: root.editable
                onEditRequested: token => root.editBinding(token)
                onSelected: token => selectedKey = token
                onActionRequested: (action, token) => root.setScoreShortcut(token, action === "remove" ? "" : undefined)
                rows: ScoreShortcuts.rows().map(row => {
                    const score = ScoreShortcuts.assignedKeys(root.state?.value, row.id, "score");
                    const speedy = ScoreShortcuts.assignedKeys(root.state?.value, row.id, "speedy");
                    const assigned = [...new Set(score.concat(speedy))];
                    const separate = score.join(", ") !== speedy.join(", ") && row.keys.score && row.keys.speedy;
                    const contexts = [
                        row.keys.score ? (row.tablatureEntry ? root.word("Simple Entry · Tablature", "Inserimento semplice · Tablatura")
                            : row.simpleEntry ? root.word("Simple Entry", "Inserimento semplice") : root.word("Score", "Spartito"))
                            + (separate && score.length ? ": " + score.join(", ") : "") : "",
                        row.keys.speedy ? "Speedy Entry" + (separate && speedy.length ? ": " + speedy.join(", ") : "") : ""
                    ].filter(Boolean);
                    return {token: row.id, label: root.word(row.en, row.it), assigned,
                            key: separate ? (assigned[0] || root.word("None", "Nessuno")) : (assigned.join(", ") || root.word("None", "Nessuno")),
                            context: contexts.join("\n"), removable: assigned.length > 0,
                            modified: typeof root.state.value?.scoreShortcuts?.[row.id] === "string",
                            warning: root.shortcutWarning(assigned)};
                })

                Loader {
                    id: shortcutLoader
                    active: false
                    sourceComponent: MuseControls.StyledDialogView {
                        id: shortcutEditor
                        objectName: "repriseShortcutEditor"
                        title: root.word("Enter shortcut sequence", "Inserisci la scorciatoia")
                        contentWidth: 538
                        contentHeight: 216
                        margins: 20
                        property string bindingId: ""
                        property string functionName: ""
                        property string oldKeys: ""
                        property var pending
                        property string note: ""
                        onNavigationActivateRequested: shortcutContent.requestActive()
                        MuseShortcuts.EditShortcutDialogContent {
                            id: shortcutContent
                            navigationSection: shortcutEditor.navigationSection
                            headerText: shortcutEditor.functionName
                            originShortcutText: shortcutEditor.pending === "" ? "" : shortcutEditor.oldKeys
                            newShortcutText: shortcutEditor.pending || ""
                            informationText: shortcutEditor.note
                            onCancelRequested: shortcutEditor.reject()
                            onClearRequested: { shortcutEditor.pending = ""; shortcutEditor.note = ""; }
                            onSaveRequested: {
                                if (shortcutEditor.pending !== undefined)
                                    root.setScoreShortcut(shortcutEditor.bindingId, shortcutEditor.pending);
                                shortcutEditor.accept();
                            }
                            onKeyPressed: event => {
                                if (event.isAutoRepeat || event.key === Qt.Key_Escape || event.key === Qt.Key_Tab) return;
                                const stroke = root.captureShortcut(event.key, event.modifiers);
                                if (!stroke) return;
                                if (ScoreShortcuts.isReserved(stroke) ||
                                    ScoreShortcuts.duplicateAssignment(root.state?.value, shortcutEditor.bindingId, stroke)) {
                                    shortcutEditor.pending = undefined;
                                    shortcutEditor.note = root.word("This key is reserved or is used by another Reprise function.", "Tasto riservato o usato da un’altra funzione di Reprise.");
                                    return;
                                }
                                shortcutEditor.pending = stroke;
                                shortcutEditor.note = root.shortcutWarning([stroke]);
                            }
                        }
                    }
                }
            }
            RepriseUi.ActionButton {
                objectName: "repriseResetAllShortcuts"
                text: root.word("Restore default shortcuts", "Ripristina scorciatoie predefinite")
                enabled: root.editable && root.shortcutsCustomized
                onClicked: root.resetShortcuts()
            }
        }
    }

    EditorPanel {
        id: metaPanel
        objectName: "repriseMetaToolsPanel"
        opener: metaButton
        title: root.word("Configure Metatools", "Configura MetaTool")
        onClosed: root.refresh()
        Loader {
            Layout.fillWidth: true
            active: metaPanel.isOpened
            sourceComponent: Metatools.PreferencesSection {
                storage: root.metatoolsStorage
                clefStorage: root.clefStorage
                meterStorage: root.meterStorage
                keyStorage: root.keyStorage
                languageTag: root.languageTag
                showToolbarOptions: false
                embeddedEditor: true
                expanded: true
            }
        }
    }

    Label {
        Layout.fillWidth: true
        visible: root.conflict
        wrapMode: Text.WordWrap
        text: root.word("Could not save your changes. Try again.", "Impossibile salvare le modifiche. Riprova.")
    }
}
