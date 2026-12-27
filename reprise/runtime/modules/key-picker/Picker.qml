// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "../shared-ui/PaletteOrder.js" as PaletteOrder
import "../shared-ui/MeasureMetaPolicy.js" as MeasureMeta

Item {
    id: root
    required property var scoreEdits
    required property var storage
    readonly property var assignedBadges: MeasureMeta.shortcutsById("key", paletteSnapshot.value)
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: tr("Change key signature")
    readonly property bool bundleDialogResizable: false
    signal finished(bool applied)

    implicitWidth: 304
    // The host sizes its window before the scroll view has a width. Do not
    // size it from wrapped labels or a temporarily single-column grid.
    implicitHeight: root.measureCount > 1 ? 390 : 344
    property int selected: 14
    readonly property bool atonal: selected === choices.length
    property string status: ""
    readonly property int measureCount: scoreEdits?.keyMeasureCount() ?? 0
    readonly property var transposeContext: typeof scoreEdits?.selectedKeyTransposeContextWithPolicy === "function"
                                             ? scoreEdits.selectedKeyTransposeContextWithPolicy(true, true)
                                             : typeof scoreEdits?.selectedKeyTransposeContext === "function"
                                             ? scoreEdits.selectedKeyTransposeContext() : ({})
    readonly property bool fullTransposeAvailable: measureCount > 0
        && (transposeContext.available ?? scoreEdits?.canTransposeSelectedKey() ?? false)
    readonly property var choices: [1, 2, 3, 4, 5, 6, 7, -7, -6, -5, -4, -3, -2, -1, 0]
    property var paletteSnapshot: ({})
    property string keyDrop: ""
    property string keyDrag: ""
    readonly property var orderedKeys: PaletteOrder.mergeOrder(choices.concat(["atonal"]), paletteSnapshot.value?.keyOrder, keyOrderId)
    function keyOrderId(value) { return String(value) }
    function readPalette() { paletteSnapshot = typeof storage?.read === "function" ? storage.read() : ({}) }
    function reorderKeys(origin, destination) {
        const next = PaletteOrder.moveOrder(orderedKeys, origin, destination, keyOrderId)
        if (!next || typeof paletteSnapshot.revision !== "string") return
        const saved = storage.compareAndSet(paletteSnapshot.revision, Object.assign({}, paletteSnapshot.value, {keyOrder: next}))
        readPalette()
        status = saved ? "" : "palette-conflict"
    }
    Component.onCompleted: readPalette()
    readonly property var errors: ({
        "palette-conflict": "The palette order could not be saved. Reopen the dialog and try again.",
        "stale": "The selection or score changed. Open the picker again.",
        "unsupported": "This interval is not supported. Select complete measures with no internal key or instrument changes in the main score.",
        "transpose-unavailable": "This selection cannot be transposed as a whole.",
        "boundary-tie": "A tie crosses the selection boundary. Nothing was changed.",
        "failed": "The key or notes could not be changed safely. Nothing was changed."
    })
    readonly property var italian: ({
        "Change key signature": "Cambia tonalità",
        "Transposition is not available for an atonal key signature.": "La trasposizione non è disponibile con un’armatura atonale.",
        "The palette order could not be saved. Reopen the dialog and try again.": "Impossibile salvare l'ordine della tavolozza. Riapri la finestra e riprova.",
        "Set the concert key signature across pitched staves for %1 complete measures. The following key is preserved.": "Imposta l’armatura in tonalità di concerto su tutti i righi intonati per %1 battute intere. La tonalità successiva resta invariata.",
        "Transpose notes to the selected key (Closest interval)": "Trasponi le note (intervallo più vicino)",
        "To transpose, select all staves for the complete interval without voice or note filters, key changes, links or ties across the boundaries.": "Per trasporre, seleziona l’intero intervallo su tutti i righi, senza filtri su voci o note, cambi di tonalità, collegamenti o legature di valore oltre i confini.",
        "With this option on, notes are transposed up to the next key change or the end of the score. Chord symbols are unchanged.": "Se attivi questa opzione, le note vengono trasposte fino al prossimo cambio di tonalità o alla fine della partitura. Le sigle degli accordi non cambiano.",
        "Chord symbols are unchanged.": "Le sigle degli accordi non cambiano.",
        "Transpose notes across all pitched staves for the selected measure only. Chord symbols are unchanged.": "Trasponi le note di tutti i righi intonati per la sola battuta selezionata. Le sigle degli accordi non cambiano.",
        "Transpose notes across all pitched staves from this measure to the next key change or the end of the score (one measure). Chord symbols are unchanged.": "Trasponi le note di tutti i righi intonati da questa battuta al prossimo cambio di tonalità o alla fine della partitura (una battuta). Le sigle degli accordi non cambiano.",
        "Transpose notes across all pitched staves for the selected %1 complete measures. Chord symbols are unchanged.": "Trasponi le note di tutti i righi intonati per le %1 battute selezionate. Le sigle degli accordi non cambiano.",
        "Transpose notes across all pitched staves from this measure to the next key change or the end of the score (%1 measures). Chord symbols are unchanged.": "Trasponi le note di tutti i righi intonati da questa battuta al prossimo cambio di tonalità o alla fine della partitura (%1 battute). Le sigle degli accordi non cambiano.",
        "Select the complete passage on all staves to transpose it. The current staff range is partial.": "Per trasporre, seleziona il passaggio completo su tutti i righi. La selezione attuale comprende solo alcuni righi.",
        "Enable all voices and notes in the selection filter to transpose this passage.": "Per trasporre il passaggio, abilita tutte le voci e le note nel filtro di selezione.",
        "This passage has linked parts that cannot be transposed safely by this operation.": "Il passaggio contiene parti collegate che questa operazione non può trasporre in sicurezza.",
        "The selection or score changed. Open the picker again.": "La selezione o la partitura è cambiata. Riapri il selettore.",
        "The selected interval does not align with complete measures.": "L'intervallo selezionato non coincide con battute intere.",
        "The passage contains linked staves that cannot be changed safely.": "Il passaggio contiene righi collegati che non si possono modificare in sicurezza.",
        "A staff has no valid instrument in this passage.": "Un rigo non ha uno strumento valido in questo passaggio.",
        "An instrument change occurs at the first measure of this interval.": "Un cambio di strumento coincide con l'inizio dell'intervallo.",
        "An instrument change occurs within this interval.": "L'intervallo contiene un cambio di strumento.",
        "An instrument change occurs at the right boundary of this interval.": "Un cambio di strumento coincide con la fine dell'intervallo.",
        "The passage contains a collapsed multimeasure rest. Expand multimeasure rests before changing key.": "Il passaggio contiene una pausa multipla compressa. Espandi le pause multiple prima di cambiare tonalit\u00e0.",
        "A staff changes between pitched and unpitched notation in this passage.": "Nel passaggio un rigo cambia tra notazione intonata e non intonata.",
        "A key signature at the start or end of this interval cannot be restored safely.": "Una delle armature ai confini dell'intervallo non si pu\u00f2 ripristinare in sicurezza.",
        "This interval contains an internal key change.": "L'intervallo contiene un cambio di tonalit\u00e0 interno.",
        "An instrument-derived key signature would need to be rewritten.": "L'operazione modificherebbe un'armatura derivata da un cambio di strumento.",
        "The passage has no pitched staves.": "Il passaggio non contiene righi intonati.",
        "The passage contains an independently keyed sounding staff, or no common sounding reference key.": "Il passaggio contiene un rigo con note in una tonalit\u00e0 indipendente, o non ha una tonalit\u00e0 di riferimento comune.",
        "Independent key signatures on staves without notes in this passage are preserved.": "Le armature indipendenti dei righi senza note in questo passaggio restano invariate.",
        "This interval is not supported. Select complete measures with no internal key or instrument changes in the main score.": "Intervallo non supportato. Nella partitura principale, seleziona battute intere senza cambi interni di tonalità o di strumento.",
        "This selection cannot be transposed as a whole.": "Non è possibile trasporre la selezione per intero.",
        "A tie crosses the selection boundary. Nothing was changed.": "Una legatura di valore attraversa il confine della selezione. Non è stato modificato nulla.",
        "The key or notes could not be changed safely. Nothing was changed.": "Impossibile cambiare l’armatura o le note in sicurezza. Non è stato modificato nulla.",
        "Cancel": "Annulla"
    })
    function tr(text) { return /^it(?:[-_]|$)/i.test(languageTag) ? italian[text] || text : text }
    function withPreservedKeys(text) {
        return (transposeContext.preservedKeyStaffCount ?? 0) > 0
            ? text + " " + tr("Independent key signatures on staves without notes in this passage are preserved.")
            : text
    }
    function transposeExplanation() {
        if (atonal) return tr("Transposition is not available for an atonal key signature.")
        if (fullTransposeAvailable) {
            if (transposeContext.measureCount > 0) {
                const single = transposeContext.measureCount === 1
                const description = transposeContext.bounded
                    ? single ? "Transpose notes across all pitched staves for the selected measure only. Chord symbols are unchanged."
                             : "Transpose notes across all pitched staves for the selected %1 complete measures. Chord symbols are unchanged."
                    : single ? "Transpose notes across all pitched staves from this measure to the next key change or the end of the score (one measure). Chord symbols are unchanged."
                             : "Transpose notes across all pitched staves from this measure to the next key change or the end of the score (%1 measures). Chord symbols are unchanged."
                return withPreservedKeys(single ? tr(description) : tr(description).arg(transposeContext.measureCount))
            }
            return withPreservedKeys(tr(measureCount === 1
                      ? "With this option on, notes are transposed up to the next key change or the end of the score. Chord symbols are unchanged."
                      : "Chord symbols are unchanged."))
        }
        const reason = transposeContext.reason
        if (reason === "requires-all-staves")
            return tr("Select the complete passage on all staves to transpose it. The current staff range is partial.")
        if (reason === "selection-filter")
            return tr("Enable all voices and notes in the selection filter to transpose this passage.")
        if (reason === "boundary-tie")
            return tr("A tie crosses the selection boundary. Nothing was changed.")
        const structuralReasons = ({
            "invalid-span": "The selected interval does not align with complete measures.",
            "linked-staff": "The passage contains linked staves that cannot be changed safely.",
            "missing-instrument": "A staff has no valid instrument in this passage.",
            "instrument-at-start": "An instrument change occurs at the first measure of this interval.",
            "instrument-inside": "An instrument change occurs within this interval.",
            "instrument-at-end": "An instrument change occurs at the right boundary of this interval.",
            "multi-measure-rest": "The passage contains a collapsed multimeasure rest. Expand multimeasure rests before changing key.",
            "percussion-change": "A staff changes between pitched and unpitched notation in this passage.",
            "unsupported-key": "A key signature at the start or end of this interval cannot be restored safely.",
            "internal-key-change": "This interval contains an internal key change.",
            "derived-restore": "An instrument-derived key signature would need to be rewritten.",
            "no-pitched-staves": "The passage has no pitched staves.",
            "independent-active-key": "The passage contains an independently keyed sounding staff, or no common sounding reference key."
        })
        if (structuralReasons[reason]) return tr(structuralReasons[reason])
        if (reason === "unsupported-span")
            return tr("This interval is not supported. Select complete measures with no internal key or instrument changes in the main score.")
        if (reason === "linked-parts")
            return tr("This passage has linked parts that cannot be transposed safely by this operation.")
        return tr("To transpose, select all staves for the complete interval without voice or note filters, key changes, links or ties across the boundaries.")
    }


    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        ScrollView {
            id: scroll
            objectName: "keyPickerScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: root.width
            Layout.maximumWidth: root.width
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
                    visible: root.measureCount > 1
                    text: root.tr("Set the concert key signature across pitched staves for %1 complete measures. The following key is preserved.").arg(root.measureCount)
                }

                GridLayout {
                    id: keyGrid
                    columns: Math.min(4, Math.max(1, Math.floor(fields.width / 76)))
                    rowSpacing: 0
                    columnSpacing: 0
                    Layout.alignment: Qt.AlignHCenter
                    Repeater {
                        id: keyCells
                        model: root.orderedKeys
                        delegate: Button {
                            id: keyTile
                            RepriseUi.MetaToolBadge { text: root.assignedBadges[keyTile.orderKey] ?? "" }
                            required property var modelData
                            readonly property string orderKey: String(modelData)
                            readonly property bool isAtonal: modelData === "atonal"
                            readonly property int choiceIndex: isAtonal ? root.choices.length : root.choices.indexOf(modelData)
                            required property int index
                            objectName: isAtonal ? "keyAtonal" : "keyFifths_" + modelData
                            enabled: !isAtonal || (root.measureCount > 0 && typeof root.scoreEdits?.changeSelectedAtonalKey === "function")
                            Layout.column: index % keyGrid.columns
                            Layout.row: Math.floor(index / keyGrid.columns)
                            opacity: keyShift.sourceHidden && keyDragHandler.ghostVisible ? 0 : 1
                            z: keyShift.shifted ? 1 : 0
                            transform: RepriseUi.PalettePreviewShift {
                                id: keyShift
                                index: keyTile.index
                                columns: keyGrid.columns
                                cellWidth: keyTile.width
                                cellHeight: keyTile.height
                                origin: root.orderedKeys.findIndex(value => root.keyOrderId(value) === root.keyDrag)
                                destination: root.orderedKeys.findIndex(value => root.keyOrderId(value) === root.keyDrop)
                            }
                            Layout.preferredWidth: 76
                            Layout.preferredHeight: 52
                            readonly property var stockCell: typeof root.scoreEdits?.stockPaletteIcon === "function"
                                                             ? root.scoreEdits.stockPaletteIcon("key-signatures", orderKey, {})
                                                             : ({})
                            text: stockCell.name ?? ""
                            Accessible.name: text
                            highlighted: root.selected === choiceIndex
                            background: Rectangle {
                                color: ui.theme.textFieldColor
                                Rectangle {
                                    anchors.fill: parent
                                    visible: keyTile.highlighted || keyTile.down || keyTile.hovered
                                    color: keyTile.highlighted ? ui.theme.accentColor : ui.theme.buttonColor
                                    opacity: keyTile.highlighted
                                             ? (keyTile.down ? ui.theme.accentOpacityHit
                                                : keyTile.hovered ? ui.theme.accentOpacityHover : ui.theme.accentOpacityNormal)
                                             : (keyTile.down ? ui.theme.buttonOpacityHit : ui.theme.buttonOpacityHover)
                                }
                                Rectangle {
                                    anchors.fill: parent
                                    color: "transparent"
                                    border.color: keyTile.visualFocus
                                                  ? ui.theme.accentColor : Qt.rgba(0, 0, 0, 0.13)
                                    border.width: keyTile.visualFocus ? 2 : 1
                                }
                            }
                            hoverEnabled: true
                            onHoveredChanged: {
                                if (hovered && enabled && text.length > 0)
                                    ui.tooltip.show(keyTile, text)
                                else
                                    ui.tooltip.hide(keyTile)
                            }
                            onPressed: ui.tooltip.hide(keyTile, true)
                            contentItem: MuseControls.IconView { icon: keyTile.stockCell.icon }
                            RepriseUi.PaletteReorderDrag {
                                id: keyDragHandler
                                grid: keyGrid
                                repeater: keyCells
                                originId: keyTile.orderKey
                                enabled: typeof root.paletteSnapshot.revision === "string"
                                viewport: scroll
                                onDropPreview: destination => {
                                    root.keyDrag = destination ? keyTile.orderKey : ""
                                    root.keyDrop = destination
                                }
                                onMoveRequested: (origin, destination) => Qt.callLater(root.reorderKeys, origin, destination)
                            }
                            onClicked: {
                                root.selected = choiceIndex
                                root.status = ""
                            }
                        }
                    }
                }

                RepriseUi.CheckToggle {
                    id: transpose
                    objectName: "keyTranspose"
                    visible: root.measureCount > 0
                    enabled: root.fullTransposeAvailable && !root.atonal
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    text: root.tr("Transpose notes to the selected key (Closest interval)")
                    onClicked: { transpose.checked = !transpose.checked; root.status = "" }
                }
                Label {
                    objectName: "keyTransposeExplanation"
                    Layout.fillWidth: true
                    visible: root.measureCount > 0
                    wrapMode: Text.WordWrap
                    font.italic: true
                    text: root.transposeExplanation()
                }
                Label {
                    objectName: "keyFailure"
                    Layout.fillWidth: true
                    visible: root.status.length > 0
                    wrapMode: Text.WordWrap
                    text: root.tr(root.errors[root.status] || root.errors["failed"])
                }
            }
        }

        RowLayout {
            id: footer
            Layout.alignment: Qt.AlignRight
            Layout.minimumHeight: implicitHeight
            RepriseUi.ActionButton { objectName: "keyCancel"; text: root.tr("Cancel"); onClicked: root.finished(false) }
            RepriseUi.ActionButton {
                id: confirmation
                objectName: "keyApply"
                text: "OK"
                Layout.preferredWidth: 132
                accentButton: true
                onClicked: {
                    const value = typeof root.storage?.read === "function" ? root.storage.read()?.value : null
                    const transposeNotes = transpose.enabled && transpose.checked
                    const edits = root.scoreEdits
                    const status = root.atonal
                                 ? edits?.changeSelectedAtonalKey(value?.cancellationNaturals !== false,
                                                                 value?.doubleBarline !== false) ?? "stale"
                                 : typeof edits?.changeSelectedConcertKeyWithPolicy === "function"
                                 ? edits.changeSelectedConcertKeyWithPolicy(root.choices[root.selected], transposeNotes,
                                                                            value?.cancellationNaturals !== false,
                                                                            value?.doubleBarline !== false, true, true)
                                 : typeof edits?.changeSelectedConcertKeyWithAppearance === "function"
                                 ? edits.changeSelectedConcertKeyWithAppearance(root.choices[root.selected], transposeNotes,
                                                                                value?.cancellationNaturals !== false,
                                                                                value?.doubleBarline !== false)
                                 : edits?.changeSelectedConcertKey(root.choices[root.selected], transposeNotes) ?? "stale"
                    if (status === "applied")
                        root.finished(true)
                    else
                        root.status = status
                }
            }
        }
    }
}
