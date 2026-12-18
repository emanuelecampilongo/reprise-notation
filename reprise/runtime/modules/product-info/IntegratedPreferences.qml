// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui as MuseUi
import Muse.UiComponents as MuseControls
import Muse.Shortcuts as MuseShortcuts
import "score-shortcuts.js" as ScoreShortcuts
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
    property bool shortcutsExpanded: false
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
        height: 1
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
    RepriseUi.ActionButton {
        objectName: "repriseShortcutsConfigure"
        visible: typeof root.captureShortcut === "function" && typeof root.lookupShortcut === "function"
        text: root.word("Reprise Shortcuts", "Scorciatoie di Reprise")
        accessible.description: root.shortcutsExpanded ? root.word("Expanded", "Espanso") : root.word("Collapsed", "Richiuso")
        onClicked: root.shortcutsExpanded = !root.shortcutsExpanded
        contentItem: Component {
            RowLayout {
                spacing: 8
                MuseControls.StyledTextLabel { text: root.word("Reprise Shortcuts", "Scorciatoie di Reprise") }
                MuseControls.StyledTextLabel { text: root.shortcutsExpanded ? "\u25BE" : "\u25B8"; Accessible.ignored: true }
            }
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        visible: root.shortcutsExpanded && typeof root.captureShortcut === "function" && typeof root.lookupShortcut === "function"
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
        }
        RepriseUi.ActionButton {
            objectName: "repriseResetAllShortcuts"
            text: root.word("Restore default shortcuts", "Ripristina scorciatoie predefinite")
            enabled: root.editable && root.shortcutsCustomized
            onClicked: root.resetShortcuts()
        }
    }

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

    Rule {}
    SectionTitle { text: root.word("Metatools", "Metatool") }
    Metatools.PreferencesSection {
        Layout.fillWidth: true
        storage: root.metatoolsStorage
        clefStorage: root.clefStorage
        meterStorage: root.meterStorage
        keyStorage: root.keyStorage
        languageTag: root.languageTag
        showToolbarOptions: false
    }
    Rule {}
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
        columns: root.width >= 390 ? 2 : 1
        rowSpacing: 8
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
    SectionTitle { text: root.word("Tool settings", "Impostazioni degli strumenti") }
    SectionTitle { text: "Speed Entry" }
    HelpText {
        text: root.word("With compatible MIDI input connected, hold one or more notes on the MIDI keyboard and then choose a duration. When no compatible input is connected, Speed Entry uses the computer keyboard.",
                        "Con un ingresso MIDI compatibile collegato, tieni premute una o più note e poi scegli la durata. Senza un ingresso compatibile, Speed Entry usa la tastiera del computer.")
    }
    Toggle {
        objectName: "useHeldMidiPitches"
        Layout.fillWidth: true
        text: root.word("Use held MIDI notes to enter pitches", "Usa le note MIDI tenute premute per inserire le altezze")
        checked: root.speed.useHeldMidiPitches !== false
        onClicked: {
            const previous = root.speedEntryStorage.read();
            if (typeof previous.revision !== "string") return;
            const update = Object.assign({}, previous.value, {useHeldMidiPitches: !checked});
            root.conflict = !root.speedEntryStorage.compareAndSet(previous.revision, update);
            root.refresh();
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
    Rule {}
    SectionTitle { text: root.word("Palettes", "Tavolozze") }
    HelpText {
        text: root.word("These options change only the built-in MuseScore palettes. Custom palettes and the score are not affected.",
                        "Queste opzioni riguardano solo le tavolozze predefinite di MuseScore. Le tavolozze personalizzate e la partitura non cambiano.")
    }
    SectionTitle { text: root.word("Entire palettes", "Tavolozze intere") }
    Repeater {
        model: root.nativePaletteOptions
        delegate: PaletteToggle {}
    }
    SectionTitle { text: root.word("Individual symbols", "Singoli simboli") }
    HelpText {
        text: root.word("Hides only the symbols listed below, including combinations of the listed articulations. The rest of each palette stays visible.",
                        "Nasconde solo i simboli indicati qui sotto, comprese le combinazioni delle articolazioni elencate. Il resto di ogni tavolozza rimane visibile.")
    }
    Repeater {
        model: root.nativeSymbolOptions
        delegate: PaletteToggle {}
    }
    component PaletteToggle: Toggle {
        required property var modelData
        objectName: modelData[0]
        enabled: root.editable
        text: root.word(modelData[1], modelData[2])
        checked: root.state.value?.[modelData[0]] === true
        onClicked: root.write(modelData[0], !checked)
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
    Label {
        Layout.fillWidth: true
        visible: root.conflict
        wrapMode: Text.WordWrap
        text: root.word("Could not save your changes. Try again.", "Impossibile salvare le modifiche. Riprova.")
    }
}
