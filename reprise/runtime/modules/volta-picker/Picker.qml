// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import "catalog.js" as MetaTools
import QtQuick.Window
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi

Item {
    id: root
    required property var scoreEdits
    required property var storage
    signal finished(bool applied)

    implicitWidth: editingEnding || startWithCustom ? 500 : 690
    implicitHeight: editingEnding ? 288 : startWithCustom ? 300 : 514
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: tr("Repeats")
    readonly property bool bundleDialogResizable: false
    property bool editingEnding: false
    property int measureCount: 0
    property int repeatPlayCount: 2
    property string placement: "stale"
    property bool startWithCustom: false
    property bool creatingEnding: false
    property var endingPreset: null
    property bool placingNavigation: false
    property bool pairingEndings: false
    readonly property var targetSpan: typeof scoreEdits?.selectedWholeMeasureNumbers === "function"
                                      ? scoreEdits.selectedWholeMeasureNumbers() : ({})
    property string navigationResult: ""
    property int navigationIndex: 0
    readonly property var navigationChoice: navigationOptions[navigationIndex]
    readonly property string navigationAvailability: placingNavigation && navigationChoice
        ? scoreEdits.navigationMarkAvailability(navigationChoice.kind, navigationChoice.id) : ""
    readonly property bool canPair: typeof scoreEdits?.canCreatePairedEndings === "function" && scoreEdits.canCreatePairedEndings()
    readonly property bool canCommit: placingNavigation ? navigationAvailability === "available"
                                    : pairingEndings ? canPair
                                    : endingPreset ? placement === "available"
                                    : creatingEnding ? inlineEnding.canCommit : selected >= 0

    function parsePasses(input) {
        const parts = input.trim().split(",")
        if (parts.length > 32) return []
        const parsed = []
        for (const raw of parts) {
            const part = raw.trim()
            if (!/^\d{1,2}$/.test(part)) return []
            const pass = Number(part)
            if (pass < 1 || pass > 99 || parsed.indexOf(pass) >= 0) return []
            parsed.push(pass)
        }
        return parsed.sort((a, b) => a - b)
    }
    readonly property var navigationOptions: [
        { kind: "marker", id: "segno", title: "Segno", help: "Placed at the beginning of the selected measure." },
        { kind: "marker", id: "varsegno", title: "Double Segno", help: "Placed at the beginning of the selected measure." },
        { kind: "marker", id: "codab", title: "Coda", help: "Placed at the beginning of the selected measure." },
        { kind: "marker", id: "varcoda", title: "Coda variation", help: "Placed at the beginning of the selected measure." },
        { kind: "marker", id: "fine", title: "Fine", help: "Placed at the end of the selected measure." },
        { kind: "marker", id: "coda", title: "To Coda", help: "Placed at the end of the selected measure." },
        { kind: "marker", id: "codasym", title: "To Coda (symbol)", help: "Placed at the end of the selected measure." },
        { kind: "marker", id: "dacoda", title: "Da Coda", help: "Placed at the end of the selected measure." },
        { kind: "marker", id: "dadblcoda", title: "Da Doppia Coda", help: "Placed at the end of the selected measure." },
        { kind: "jump", id: "dc", title: "D.C.", help: "Returns to the beginning of the score." },
        { kind: "jump", id: "dc-fine", artId: "dcalfine", title: "D.C. al Fine", help: "Requires one earlier Fine after the beginning." },
        { kind: "jump", id: "dc-coda", artId: "dcalcoda", title: "D.C. al Coda", help: "Requires one earlier To Coda and one Coda after the jump." },
        { kind: "jump", id: "ds-coda", artId: "dsalcoda", title: "D.S. al Coda", help: "Requires Segno, then To Coda before the jump, and Coda after it." },
        { kind: "jump", id: "ds-fine", artId: "dsalfine", title: "D.S. al Fine", help: "Requires one earlier Segno followed by one Fine before the jump." },
        { kind: "jump", id: "ds", title: "D.S.", help: "Requires one earlier Segno." },
        { kind: "jump", id: "dc-dblcoda", artId: "dcaldblcoda", title: "D.C. al Doppia Coda", help: "Requires one earlier Coda variation and one regular Coda after the jump." },
        { kind: "jump", id: "ds-dblcoda", artId: "dsaldblcoda", title: "D.S. al Doppia Coda", help: "Requires Segno, then Coda variation before the jump, and regular Coda after it." },
        { kind: "jump", id: "dss", title: "D.D.S.", help: "Requires one earlier Double Segno." },
        { kind: "jump", id: "dss-coda", artId: "dssalcoda", title: "D.D.S. al Coda", help: "Requires Double Segno, then To Coda before the jump, and Coda after it." },
        { kind: "jump", id: "dss-dblcoda", artId: "dssaldblcoda", title: "D.D.S. al Doppia Coda", help: "Requires Double Segno, then Coda variation before the jump, and regular Coda after it." },
        { kind: "jump", id: "dss-fine", artId: "dssalfine", title: "D.D.S. al Fine", help: "Requires one earlier Double Segno followed by one Fine before the jump." }
    ]
    readonly property var navigationErrors: ({
        "stale": "The selection or score changed. Close this window and select the target again.",
        "unsupported": "This measure cannot accept the selected symbol.",
        "duplicate-label": "That marker’s playback label is already used in this score.",
        "other-jump": "This score already has a jump. Use the native palette to build a multi-jump form.",
        "sections": "This picker accepts jumps only in a score with one section.",
        "no-backward-target": "Place this jump after the measure it returns to.",
        "invalid-references": "The required markers must be unique and in the order shown above.",
        "failed": "The symbol could not be added safely. Nothing was changed."
    })
    readonly property var italian: ({
        "Markers and jumps": "Salti e marcatori",
        "Measure %1": "Battuta %1",
        "Barlines and endings": "Stanghette e volte",
        "Markers": "Marcatori", "Jumps": "Salti",
        "Total plays": "Passaggi totali",
        "Includes the first play.": "Include il primo passaggio.",
        "Create first and second endings": "Crea prima e seconda volta",
        "The second ending goes in the next measure.": "La seconda volta viene inserita nella battuta successiva.",
        "To Coda": "Alla Coda",
        "Double Segno": "Doppio Segno",
        "Coda variation": "Variante di Coda",
        "Requires one earlier Coda variation and one regular Coda after the jump.": "Serve una variante di Coda prima del salto e una Coda normale dopo.",
        "Requires Segno, then Coda variation before the jump, and regular Coda after it.": "Servono Segno e poi variante di Coda prima del salto, e Coda normale dopo.",
        "Requires one earlier Double Segno.": "Serve un Doppio Segno prima del salto.",
        "Requires Double Segno, then To Coda before the jump, and Coda after it.": "Servono Doppio Segno e poi Alla Coda prima del salto, e Coda dopo.",
        "Requires Double Segno, then Coda variation before the jump, and regular Coda after it.": "Servono Doppio Segno e poi variante di Coda prima del salto, e Coda normale dopo.",
        "Requires one earlier Double Segno followed by one Fine before the jump.": "Servono Doppio Segno e poi Fine prima del salto.",
        "To Coda (symbol)": "Alla Coda (simbolo)",
        "Placed at the beginning of the selected measure.": "Si inserisce all’inizio della battuta selezionata.",
        "Placed at the end of the selected measure.": "Si inserisce alla fine della battuta selezionata.",
        "Returns to the beginning of the score.": "Torna all’inizio della partitura.",
        "Requires one earlier Segno.": "Richiede un solo Segno prima del salto.",
        "Requires one earlier Fine after the beginning.": "Richiede un solo Fine, dopo l’inizio e prima del salto.",
        "Requires one earlier Segno followed by one Fine before the jump.": "Richiede un Segno seguito da un Fine, entrambi prima del salto.",
        "Requires one earlier To Coda and one Coda after the jump.": "Richiede un Alla Coda prima del salto e una Coda dopo.",
        "Requires Segno, then To Coda before the jump, and Coda after it.": "Richiede Segno e Alla Coda in quest’ordine prima del salto, poi Coda dopo il salto.",
        "This measure cannot accept the selected symbol.": "Non è possibile inserire il simbolo scelto in questa battuta.",
        "That marker’s playback label is already used in this score.": "L’etichetta di riproduzione del marker è già usata nella partitura.",
        "This score already has a jump. Use the native palette to build a multi-jump form.": "La partitura ha già un salto. Per aggiungerne altri usa la tavolozza nativa.",
        "This picker accepts jumps only in a score with one section.": "Questo selettore inserisce salti solo in una partitura con una sezione.",
        "Place this jump after the measure it returns to.": "Inserisci il salto dopo la battuta a cui deve tornare.",
        "The required markers must be unique and in the order shown above.": "I marker richiesti devono essere univoci e nell’ordine indicato sopra.",
        "The symbol could not be added safely. Nothing was changed.": "Impossibile aggiungere il simbolo in sicurezza. Non è stato modificato nulla.",
        "Repeats": "Ripetizioni", "Cancel": "Annulla",
        "First ending, closed": "Prima volta, chiusa", "First ending, open": "Prima volta, aperta",
        "Second ending, closed": "Seconda volta, chiusa", "Second ending, open": "Seconda volta, aperta",
        "Third ending, closed": "Terza volta, chiusa", "Third ending, open": "Terza volta, aperta",
        "Start repeat": "Inizio ritornello", "End repeat": "Fine ritornello",
        "End and start repeat": "Fine e inizio ritornello",
        "Create a simple repeat": "Crea un ritornello semplice",
        "Choose the playback pass and end hook for the selected repeat ending.": "Scegli il passaggio e la chiusura della volta selezionata.",
        "Choose repeat barlines for the selected measure.": "Scegli le stanghette di ritornello per la battuta selezionata.",
        "Barlines": "Stanghette", "Add ending": "Volta personalizzata",
        "Add a numbered ending spanning %1 complete measures.": "Aggiungi una volta numerata su %1 battute intere.",
        "Add a numbered ending to the selected measure.": "Aggiungi una volta numerata alla battuta selezionata.",
        "Playback passes": "Passaggi di riproduzione",
        "Enter distinct passes from 1 to 99, separated by commas (up to 32 entries).": "Inserisci passaggi distinti da 1 a 99, separati da virgole (massimo 32).",
        "Open end hook": "Estremità aperta",
        "The ending does not add repeat barlines or change the repeat count.": "La volta non aggiunge stanghette di ritornello e non cambia il numero di ripetizioni.",
        "The range already has an overlapping repeat ending.": "Un’altra volta si sovrappone all’intervallo selezionato.",
        "This selection cannot accept a new repeat ending.": "Non è possibile aggiungere una volta a questa selezione.",
        "No repeat barlines can be set for this selection. Select one note or rest in a supported measure.": "Non è possibile impostare stanghette di ritornello per questa selezione. Seleziona una nota o una pausa in una battuta supportata.",
        "Start repeat begins this measure. End repeat closes it. End and start also begins the next measure.": "Inizio ritornello apre questa battuta. Fine ritornello la chiude. Fine e inizio apre anche la battuta successiva.",
        "Choose a preset to replace this repeat ending, or cancel to keep it.": "Scegli un modello per sostituire questa volta, oppure annulla per conservarla.",
        "The selection or score changed. Close this window and select the target again.": "La selezione o la partitura è cambiata. Chiudi la finestra e seleziona di nuovo l’elemento."
    })
    function tr(text) { return /^it(?:[-_]|$)/i.test(languageTag) ? italian[text] || text : text }
    readonly property var boundaries: [
        { title: "Create a simple repeat", graphic: "both", before: true, end: true, after: false },
        { title: "Start repeat", graphic: "start", before: true, end: false, after: false },
        { title: "End repeat", graphic: "end", before: false, end: true, after: false },
        { title: "End and start repeat", graphic: "end-start", before: false, end: true, after: true }
    ]
    property var availableBoundaries: []
    property int selected: -1
    property int initial: -1
    property bool failed: false
    readonly property bool endingBarlineSelected: !editingEnding && !creatingEnding && !placingNavigation
                                                && selected >= 0 && selected < availableBoundaries.length
                                                && availableBoundaries[selected].end
    readonly property var choices: [
        { graphic: "volta", pass: 1, open: false, title: "First ending, closed", label: "1." },
        { graphic: "volta", pass: 1, open: true, title: "First ending, open", label: "1." },
        { graphic: "volta", pass: 2, open: false, title: "Second ending, closed", label: "2." },
        { graphic: "volta", pass: 2, open: true, title: "Second ending, open", label: "2." },
        { graphic: "volta", pass: 3, open: false, title: "Third ending, closed", label: "3." },
        { graphic: "volta", pass: 3, open: true, title: "Third ending, open", label: "3." }
    ]

    readonly property var pairedTile: ({ graphic: "pair", title: "Create first and second endings" })
    readonly property var customTile: ({ graphic: "custom", title: "Add ending" })
    readonly property var repeatTiles: [boundaries[0], pairedTile, boundaries[1], boundaries[2], boundaries[3], customTile]
                                       .concat([choices[0], choices[3], choices[2], choices[4], choices[1], choices[5]])

    function stockRepeatArt(option) {
        if (typeof scoreEdits?.stockPaletteIcon !== "function") return []
        function icon(id, scale) {
            return scoreEdits.stockPaletteIcon("repeat-navigation", id, scale ? {scale: scale} : {}).icon
        }
        let ids = []
        let scale = 0
        if (option.kind) {
            ids = [option.kind + ":" + (option.artId || option.id)]
            scale = option.title.length > 18 ? 0.88 : 0
        } else if (option.graphic === "both") {
            ids = ["barline:start-repeat", "barline:end-repeat"]
        } else if (option.graphic === "pair") {
            ids = ["volta:1:closed", "barline:end-repeat", "volta:2:open"]
            scale = 0.84
        } else if (["start", "end", "end-start"].includes(option.graphic)) {
            ids = ["barline:" + option.graphic + "-repeat"]
        } else if (option.graphic === "volta") {
            ids = ["volta:" + option.pass + ":" + (option.open ? "open" : "closed")]
        }
        const items = ids.map(id => icon(id, scale))
        return items.every(item => !!item) ? items : []
    }

    component SectionCaption: MuseControls.StyledTextLabel {
        Layout.fillWidth: true
        Layout.preferredHeight: 28
        horizontalAlignment: Text.AlignLeft
        font: ui.theme.bodyBoldFont
    }

    function applyCustomEnding(form) {
        if (!form.canCommit)
            return false
        const passes = form.passes
        const label = passes.map(pass => pass + ".").join(", ")
        return scoreEdits.insertSelectedVolta(passes, form.openEnd, label)
    }

    component EndingFields: ColumnLayout {
        id: form
        property alias passText: passInput.currentText
        property alias openEnd: openEndToggle.checked
        readonly property var passes: root.parsePasses(passInput.currentText)
        readonly property bool canCommit: root.placement === "available" && passes.length > 0
        property bool failed: false

        signal escapeRequested()
        property bool floating: false
        function focusInput() { passInput.ensureActiveFocus() }

        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: root.measureCount > 1
                ? root.tr("Add a numbered ending spanning %1 complete measures.").arg(root.measureCount)
                : root.tr("Add a numbered ending to the selected measure.")
        }
        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            visible: root.placement !== "available"
            wrapMode: Text.WordWrap
            text: root.tr(root.placement === "overlap"
                          ? "The range already has an overlapping repeat ending."
                          : "This selection cannot accept a new repeat ending.")
        }

        RowLayout {
            Layout.fillWidth: true
            enabled: root.placement === "available"
            MuseControls.StyledTextLabel { text: root.tr("Playback passes") }
            MuseControls.TextInputField {
                id: passInput
                objectName: form.floating ? "customVoltaPasses" : "voltaPasses"
                Layout.fillWidth: true
                currentText: "1"
                maximumLength: 128
                hint: root.tr("Playback passes")
                onTextEdited: value => { currentText = value; form.failed = false }
                onEscaped: form.escapeRequested()
            }
        }
        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            visible: form.passes.length === 0 && root.placement === "available"
            text: root.tr("Enter distinct passes from 1 to 99, separated by commas (up to 32 entries).")
        }
        RepriseUi.CheckToggle {
            id: openEndToggle
            objectName: form.floating ? "customVoltaOpen" : "voltaOpen"
            text: root.tr("Open end hook")
            enabled: root.placement === "available"
            onClicked: { form.openEnd = !form.openEnd; form.failed = false }
        }
        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            font.italic: true
            text: root.tr("The ending does not add repeat barlines or change the repeat count.")
        }
        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            objectName: form.floating ? "customVoltaError" : "voltaError"
            visible: form.failed
            text: root.tr("The selection or score changed. Close this window and select the target again.")
        }
    }

    // Keep the scoped parent editor and its original selection alive while the
    // custom ending is edited. Only a successful child write finishes the parent.
    readonly property alias customEndingDialog: customDialog
    Window {
        id: customDialog
        objectName: "repeatCustomEndingDialog"
        visible: false
        transientParent: root.Window.window
        modality: Qt.WindowModal
        flags: Qt.Dialog | Qt.CustomizeWindowHint | Qt.WindowTitleHint | Qt.WindowSystemMenuHint | Qt.WindowCloseButtonHint | Qt.MSWindowsFixedSizeDialogHint
        title: root.tr("Add ending")
        color: ui.theme.backgroundPrimaryColor
        width: 430
        minimumWidth: 430
        maximumWidth: 430
        readonly property real naturalHeight: customFields.implicitHeight + customButtons.implicitHeight + 48
        height: naturalHeight
        minimumHeight: naturalHeight
        maximumHeight: naturalHeight
        onVisibleChanged: {
            if (visible) {
                customFields.passText = "1"
                customFields.openEnd = false
                customFields.failed = false
                customFields.focusInput()
            }
        }

        FocusScope {
            anchors.fill: parent
            focus: true
            Keys.onEscapePressed: customDialog.close()

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 16
                EndingFields {
                    id: customFields
                    floating: true
                    Layout.fillWidth: true
                    onEscapeRequested: customDialog.close()
                }
                RowLayout {
                    id: customButtons
                    Layout.alignment: Qt.AlignRight
                    RepriseUi.ActionButton {
                        objectName: "repeatCustomEndingCancel"
                        text: root.tr("Cancel")
                        onClicked: customDialog.close()
                    }
                    RepriseUi.ActionButton {
                        objectName: "repeatCustomEndingOK"
                        text: "OK"
                        accentButton: true
                        enabled: customFields.canCommit
                        onClicked: {
                            if (!customDialog.visible || !customFields.canCommit)
                                return
                            if (!root.applyCustomEnding(customFields)) {
                                customFields.failed = true
                                return
                            }
                            customDialog.close()
                            root.finished(true)
                        }
                    }
                }
            }
        }
    }

    component NotationTile: RadioButton {
        id: tile
        required property var option
        RepriseUi.MetaToolBadge { text: MetaTools.shortcutFor(tile.option.kind, tile.option.id) }
        readonly property string graphic: option.graphic || option.id || ""
        property bool compact: !!option.kind
        readonly property var stockArt: root.stockRepeatArt(option)
        readonly property bool nativeMark: stockArt.length > 0
        readonly property bool previewVisible: nativeMark || symbol.visible
        hoverEnabled: true
        onHoveredChanged: {
            if (hovered && enabled && previewVisible && text.length > 0)
                ui.tooltip.show(tile, text)
            else
                ui.tooltip.hide(tile)
        }
        onPressed: ui.tooltip.hide(tile, true)
        readonly property color ink: enabled ? palette.text : Qt.tint(palette.text, Qt.rgba(palette.mid.r, palette.mid.g, palette.mid.b, 0.30))
        leftPadding: compact ? 3 : 8
        rightPadding: compact ? 3 : 8
        topPadding: 7
        bottomPadding: 8
        spacing: 3
        implicitHeight: compact ? 48 : Math.max(symbol.visible ? 76 : 50, tile.topPadding + tile.bottomPadding
                                 + caption.contentHeight + (symbol.visible ? symbol.implicitHeight + 4 : 0))
        Layout.minimumHeight: implicitHeight
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.preferredWidth: 0
        text: root.tr(option.title)
        Accessible.name: text
        indicator: null
        background: Rectangle {
            radius: 0
            color: tile.checked ? Qt.tint(ui.theme.textFieldColor, Qt.rgba(tile.palette.highlight.r, tile.palette.highlight.g, tile.palette.highlight.b, 0.55))
                                 : tile.hovered ? ui.theme.buttonColor
                                                : ui.theme.textFieldColor
            border.width: tile.visualFocus ? 2 : 1
            border.color: tile.visualFocus ? tile.palette.highlight : ui.theme.strokeColor
        }

        contentItem: ColumnLayout {
            spacing: 3
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 32
                opacity: tile.enabled ? 1 : 0.76
                visible: tile.nativeMark
                spacing: 0
                Repeater {
                    model: tile.stockArt
                    delegate: MuseControls.IconView {
                        required property var modelData
                        required property int index
                        Layout.fillWidth: true
                        Layout.preferredHeight: 32
                        Layout.preferredWidth: tile.graphic === "pair" && index === 1 ? 17 : 43
                        icon: modelData
                    }
                }
            }
            Canvas {
                id: symbol
                readonly property string graphic: tile.graphic
                readonly property color ink: tile.ink
                readonly property string number: tile.option.label || ""
                readonly property bool openHook: tile.option.open === true
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 66
                implicitHeight: 26
                Layout.preferredHeight: implicitHeight
                visible: !tile.nativeMark && !tile.option.kind && ["both", "start", "end", "end-start", "volta"].includes(graphic)
                onGraphicChanged: requestPaint()
                onInkChanged: requestPaint()
                onNumberChanged: requestPaint()
                onOpenHookChanged: requestPaint()
                onPaint: {
                    const pen = getContext("2d")
                    pen.clearRect(0, 0, width, height)
                    pen.strokeStyle = ink
                    pen.fillStyle = ink
                    pen.lineWidth = 1.15
                    function line(x1, y1, x2, y2) {
                        pen.beginPath()
                        pen.moveTo(x1, y1)
                        pen.lineTo(x2, y2)
                        pen.stroke()
                    }
                    function dot(x, y) {
                        pen.beginPath()
                        pen.arc(x, y, 1.35, 0, 2 * Math.PI)
                        pen.fill()
                    }
                    function repeat(x, start) {
                        const direction = start ? 1 : -1
                        pen.fillRect(x - 1.25, 4, 2.5, 17)
                        line(x + direction * 4, 4, x + direction * 4, 21)
                        dot(x + direction * 8, 10)
                        dot(x + direction * 8, 15)
                    }
                    if (["both", "start", "end", "end-start"].includes(graphic)) {
                        pen.strokeStyle = Qt.rgba(ink.r, ink.g, ink.b, 0.30)
                        pen.lineWidth = 0.75
                        for (let staffY = 4; staffY <= 20; staffY += 4)
                            line(7, staffY, 59, staffY)
                        pen.strokeStyle = ink
                        pen.lineWidth = 1.15
                    }
                    if (graphic === "both") {
                        repeat(19, true)
                        repeat(47, false)
                    } else if (graphic === "start" || graphic === "end") {
                        repeat(33, graphic === "start")
                    } else if (graphic === "end-start") {
                        repeat(30, false)
                        repeat(36, true)
                    } else if (graphic === "volta") {
                        line(8, 21, 8, 5)
                        line(8, 5, 58, 5)
                        if (!openHook) line(58, 5, 58, 21)
                        pen.font = "12px serif"
                        pen.fillText(number, 11, 19)
                    }
                }
            }
            Label {
                Layout.fillWidth: true
                id: caption
                objectName: "repeatTileCaption"
                visible: !tile.compact || !tile.previewVisible
                Layout.fillHeight: true
                Layout.minimumHeight: contentHeight
                font: ui.theme.bodyFont
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WordWrap
                color: tile.ink
                text: tile.text
            }
        }
    }

    Component.onCompleted: {
        const state = scoreEdits.repeatEndingState()
        editingEnding = Boolean(state && state.passes)
        if (!editingEnding) {
            measureCount = scoreEdits.meterMeasureCount()
            placement = scoreEdits.selectedVoltaPlacement()
        }
        if (!editingEnding && scoreEdits.canSetSelectedRepeatBoundaries)
            availableBoundaries = boundaries.filter(choice => scoreEdits.canSetSelectedRepeatBoundaries(choice.before, choice.end, choice.after))
        if (!editingEnding) {
            const count = scoreEdits.selectedRepeatPlayCount()
            if (count >= 2 && count <= 99) repeatPlayCount = count
        }
        if (!editingEnding)
            creatingEnding = startWithCustom || measureCount > 1
        if (editingEnding && state.passes.length === 1) {
            initial = choices.findIndex(choice => choice.pass === state.passes[0]
                && (choice.open ? "open" : "closed") === state.hook && choice.label === state.label)
            selected = initial
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        ScrollView {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            clip: true
            contentHeight: fields.implicitHeight
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                id: fields
                width: scroll.availableWidth
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    visible: root.editingEnding || (root.measureCount !== 1 && !root.creatingEnding)
                    text: root.tr(root.editingEnding ? "Choose the playback pass and end hook for the selected repeat ending."
                                  : root.availableBoundaries.length ? "Choose repeat barlines for the selected measure."
                                  : "No repeat barlines can be set for this selection. Select one note or rest in a supported measure.")
                }

                Label {
                    Layout.fillWidth: true
                    visible: !root.editingEnding && !root.creatingEnding && root.targetSpan.first > 0
                    text: root.tr("Measure %1").arg(root.targetSpan.first ?? 0)
                }

                ButtonGroup { id: endingGroup }

                SectionCaption {
                    objectName: "repeatBarlinesSection"
                    visible: !root.creatingEnding
                    text: root.tr("Barlines and endings")
                }

                GridLayout {
                    visible: !root.creatingEnding
                    columns: root.editingEnding ? 3 : width >= 677 ? 6 : width >= 328 ? 3 : 2
                    rowSpacing: 1
                    columnSpacing: 1
                    Layout.fillWidth: true
                    Repeater {
                        model: root.editingEnding ? root.choices : root.repeatTiles
                        delegate: NotationTile {
                            required property var modelData
                            required property int index
                            readonly property bool ending: modelData.graphic === "volta"
                            readonly property bool pair: modelData.graphic === "pair"
                            readonly property bool custom: modelData.graphic === "custom"
                            readonly property int boundaryIndex: root.availableBoundaries.findIndex(entry => entry.graphic === modelData.graphic)
                            option: modelData
                            compact: !root.editingEnding
                            objectName: root.editingEnding ? "repeatExistingEnding-" + index
                                      : ending ? "repeatNewEnding-" + modelData.pass + "-" + (modelData.open ? "open" : "closed")
                                      : custom ? "repeatCustomEnding" : pair ? "repeatPairPreset" : "repeatBoundary-" + modelData.graphic
                            checked: !root.placingNavigation && (root.editingEnding ? root.selected === index
                                   : pair ? root.pairingEndings : ending ? (root.endingPreset?.pass === modelData.pass
                                     && root.endingPreset?.open === modelData.open)
                                   : !custom && boundaryIndex >= 0 && root.selected === boundaryIndex)
                            enabled: root.editingEnding || (pair ? root.canPair : custom ? root.measureCount === 1
                                     : ending ? root.placement === "available" && root.measureCount === 1 : boundaryIndex >= 0)
                            checkable: !custom
                            ButtonGroup.group: custom ? null : endingGroup
                            onClicked: {
                                if (custom) {
                                    customDialog.show()
                                    return
                                }
                                root.placingNavigation = false
                                root.pairingEndings = !root.editingEnding && pair
                                root.endingPreset = !root.editingEnding && ending ? modelData : null
                                root.selected = root.editingEnding ? index : boundaryIndex
                                root.failed = false
                            }
                        }
                    }
                }

                RowLayout {
                    visible: root.endingBarlineSelected
                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    Layout.bottomMargin: 4
                    spacing: 10

                    MuseControls.StyledTextLabel {
                        text: root.tr("Total plays")
                        horizontalAlignment: Text.AlignLeft
                    }

                    MuseControls.IncrementalPropertyControl {
                        objectName: "repeatPlayCount"
                        Layout.preferredWidth: 72
                        currentValue: root.repeatPlayCount
                        minValue: 2
                        maxValue: 99
                        decimals: 0
                        step: 1
                        navigation.accessible.name: root.tr("Total plays")
                        onValueEdited: value => {
                            if (Number.isInteger(value) && value >= minValue && value <= maxValue)
                                root.repeatPlayCount = value
                        }
                    }

                    MuseControls.StyledTextLabel {
                        Layout.fillWidth: true
                        text: root.tr("Includes the first play.")
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.WordWrap
                        opacity: 0.8
                    }
                }

                ColumnLayout {
                    visible: !root.editingEnding && root.measureCount === 1 && !root.creatingEnding
                    Layout.fillWidth: true
                    SectionCaption {
                        objectName: "repeatNavigationSection"
                        text: root.tr("Markers and jumps")
                    }
                    ButtonGroup { id: navigationGroup }
                    GridLayout {
                        id: navigationGrid
                        objectName: "repeatNavigationGrid"
                        columns: width >= 677 ? 6 : width >= 328 ? 3 : 2
                        rowSpacing: 1
                        columnSpacing: 1
                        Layout.fillWidth: true
                        Repeater {
                            model: root.navigationOptions
                            delegate: NotationTile {
                                required property var modelData
                                required property int index
                                option: modelData
                                objectName: "repeatNavigationTile-" + modelData.id
                                checked: root.placingNavigation && root.navigationIndex === index
                                ButtonGroup.group: navigationGroup
                                onClicked: {
                                    root.pairingEndings = false
                                    root.navigationIndex = index
                                    root.endingPreset = null
                                    root.placingNavigation = true
                                    root.navigationResult = ""
                                }
                            }
                        }
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        visible: root.placingNavigation
                        text: root.tr(root.navigationChoice?.help ?? "")
                    }
                    Label {
                        objectName: "repeatNavigationStatus"
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        visible: root.placingNavigation && text.length > 0
                        text: root.tr(root.navigationErrors[root.navigationResult || root.navigationAvailability] || "")
                    }
                }

                ColumnLayout {
                    visible: root.creatingEnding
                    Layout.fillWidth: true

                    RepriseUi.ActionButton {
                        objectName: "repeatCreatePair"
                        visible: root.canPair
                        text: root.tr("Create first and second endings")
                        Accessible.description: root.tr("The second ending goes in the next measure.")
                        onClicked: {
                            if (root.scoreEdits.createPairedEndings()) root.finished(true)
                            else root.failed = true
                        }
                    }

                    EndingFields {
                        id: inlineEnding
                        Layout.fillWidth: true
                    }
                }

                Label {
                    Layout.fillWidth: true
                    visible: root.failed && !root.creatingEnding
                    wrapMode: Text.WordWrap
                    text: root.tr("The selection or score changed. Close this window and select the target again.")
                }

                Label {
                    Layout.fillWidth: true
                    visible: !root.creatingEnding && !root.placingNavigation && (root.editingEnding ? root.selected < 0 : root.availableBoundaries.length > 0)
                    wrapMode: Text.WordWrap
                    text: root.tr(root.editingEnding ? "Choose a preset to replace this repeat ending, or cancel to keep it."
                                  : "Start repeat begins this measure. End repeat closes it. End and start also begins the next measure.")
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.minimumHeight: implicitHeight
            RepriseUi.ActionButton { text: root.tr("Cancel"); onClicked: root.finished(false) }
            RepriseUi.ActionButton {
                text: "OK"
                accentButton: true
                enabled: root.canCommit
                onClicked: {
                    if (!root.canCommit)
                        return
                    if (root.placingNavigation) {
                        const option = root.navigationChoice
                        const result = root.scoreEdits.insertSelectedNavigationMark(option.kind, option.id)
                        if (result === "available")
                            root.finished(true)
                        else
                            root.navigationResult = result
                        return
                    }
                    if (root.pairingEndings) {
                        if (root.scoreEdits.createPairedEndings()) root.finished(true)
                        else root.failed = true
                        return
                    }
                    if (root.endingPreset) {
                        const preset = root.endingPreset
                        if (root.scoreEdits.insertSelectedVolta([preset.pass], preset.open, preset.label))
                            root.finished(true)
                        else
                            root.failed = true
                        return
                    }
                    if (root.creatingEnding) {
                        if (root.applyCustomEnding(inlineEnding))
                            root.finished(true)
                        else
                            inlineEnding.failed = true
                        return
                    }
                    if (root.editingEnding && root.selected === root.initial) {
                        root.finished(true)
                        return
                    }
                    const selected = (root.editingEnding ? root.choices : root.availableBoundaries)[root.selected]
                    const applied = root.editingEnding
                            ? root.scoreEdits.setRepeatEnding(selected.pass, selected.open, selected.label)
                            : root.scoreEdits.setSelectedRepeatBoundariesWithCount(selected.before, selected.end, selected.after,
                                                                                 selected.end ? root.repeatPlayCount : 0)
                    if (applied)
                        root.finished(true)
                    else
                        root.failed = true
                }
            }
        }
    }
}
