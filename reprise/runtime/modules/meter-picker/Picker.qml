// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.UiComponents as MuseControls
import Muse.Ui
import "../shared-ui" as RepriseUi
import "../shared-ui/PaletteOrder.js" as PaletteOrder
import "../shared-ui/MeasureMetaPolicy.js" as MeasureMeta

Item {
    id: root
    required property var scoreEdits
    required property var storage
    readonly property var assignedBadges: MeasureMeta.shortcutsById("meter", paletteSnapshot.value)
    function metatoolFor(meter) {
        return !meter ? "" : assignedBadges[meter.appearance && meter.appearance !== "numeric"
                                          ? meter.appearance : meter.n + "/" + meter.d] ?? ""
    }
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: tr("Change time signature")
    readonly property bool bundleDialogResizable: false
    signal finished(bool applied)

    implicitWidth: 384
    implicitHeight: Math.min(476, 108 + 65 * (Math.floor(choices.length / 8) + 1
        + ((choices.length % 8) > 6 ? 1 : 0)))
    property int selected: 2
    property var paletteSnapshot: ({})
    property var chosenExtra: null
    property int moreChoice: -1
    readonly property var extras: [{n: 5, d: 4}, {n: 6, d: 4}, {n: 4, d: 8},
                                  {n: 5, d: 8}, {n: 7, d: 8}, {n: 4, d: 2},
                                  {n: 2, d: 2, appearance: "cut-bach", title: "Cut time (Bach)"},
                                  {n: 9, d: 8, appearance: "cut-triple", title: "Cut triple time (9/8)"}]
    readonly property var availableExtras: extras.filter(entry => !allPrimary.some(preset => sameMeter(preset, entry)))
        .concat(allPrimary.filter(entry => hiddenMeters.includes(meterOrderId(entry))))
    readonly property var defaultMeters: [
        {n: 2, d: 4}, {n: 3, d: 4}, {n: 4, d: 4},
        {n: 4, d: 4, appearance: "common", title: "Common time"},
        {n: 3, d: 8}, {n: 6, d: 8}, {n: 9, d: 8}, {n: 12, d: 8}, {n: 2, d: 2},
        {n: 2, d: 2, appearance: "cut", title: "Cut time"},
        {n: 3, d: 2}
    ]
    readonly property var candidate: availableExtras[moreChoice]
    function sameMeter(a, b) {
        return meterOrderId(a) === meterOrderId(b);
    }
    function meterLabel(meter) {
        return (meter.top || meter.n) + "/" + (meter.bottom || meter.d)
    }
    function createMeter() {
        const captured = scoreEdits?.requestTimeSignature() ?? {}
        if (!validMeter(captured)) return
        const entry = normalizedExtra(captured)
        const id = meterOrderId(entry)
        const existingMain = choices.findIndex(item => sameMeter(item, entry))
        if (existingMain >= 0) {
            selected = existingMain
            chosenExtra = null
            moreChoice = -1
            if (morePopup.isOpened) morePopup.close()
            return
        }
        if (!availableExtras.some(item => sameMeter(item, entry))) {
            const pinned = extraPresets(paletteSnapshot.value?.pinnedMeters)
            if (pinned.length >= 24) { result = "palette-full"; return }
            if (!saveMeterCatalog({pinnedMeters: pinned.concat(entry), hiddenMeters: hiddenMeters.concat(id),
                                   meterExtraOrder: orderedExtras.map(meterOrderId).concat(id)})) return
        }
        result = ""
        moreChoice = availableExtras.findIndex(item => sameMeter(item, entry))
        if (!morePopup.isOpened) Qt.callLater(() => { if (!morePopup.isOpened) morePopup.open() })
    }
    function normalizedExtra(entry) {
        const meter = {n: entry.n, d: entry.d}
        if (entry.appearance && entry.appearance !== "numeric") meter.appearance = entry.appearance
        if (typeof entry.top === "string" && entry.top.length <= 32 && entry.top.length) meter.top = entry.top
        if (typeof entry.bottom === "string" && entry.bottom.length <= 32 && entry.bottom.length) meter.bottom = entry.bottom
        if (entry.groups?.length > 0) meter.groups = Array.from(entry.groups).map(node => ({position: node.position, action: node.action}))
        return meter
    }
    function validMeter(entry) {
        return !!entry && Number.isInteger(entry.n) && entry.n >= 1 && entry.n <= 128 && !!denominators?.includes(entry.d);
    }
    function extraPresets(items) {
        const list = [];
        for (let i = 0; items && i < Math.min(24, items.length ?? 0); ++i) {
            const m = items[i];
            if (validMeter(m) && ((m.appearance ?? "numeric") === "numeric" || extras.some(entry => sameMeter(m, entry)))
                && !defaultMeters.some(entry => sameMeter(m, entry)) && !list.some(entry => sameMeter(m, entry)))
                list.push(extras.find(entry => sameMeter(m, entry)) ?? normalizedExtra(m));
        }
        return list;
    }
    function readPalette() {
        paletteSnapshot = typeof storage?.read === "function" ? storage.read() : ({});
    }
    function saveMeterCatalog(changes) {
        const snap = paletteSnapshot
        if (typeof snap.revision !== "string"
            || !storage.compareAndSet(snap.revision, Object.assign({}, snap.value, changes))) {
            result = "palette-conflict"
            readPalette()
            return false
        }
        readPalette()
        result = ""
        return true
    }
    function isCustomMeter(id) {
        return !defaultMeters.concat(extras).some(item => meterOrderId(item) === id)
            && extraPresets(paletteSnapshot.value?.pinnedMeters).some(item => meterOrderId(item) === id)
    }
    function deleteCustomMeter(id) {
        if (!isCustomMeter(id)) return
        const current = activeMeter
        if (!saveMeterCatalog({
            pinnedMeters: extraPresets(paletteSnapshot.value?.pinnedMeters).filter(entry => meterOrderId(entry) !== id),
            hiddenMeters: hiddenMeters.filter(key => key !== id),
            meterPrimaryOrder: orderedMeters.map(meterOrderId).filter(key => key !== id),
            meterExtraOrder: orderedExtras.map(meterOrderId).filter(key => key !== id)
        })) return
        selected = current && meterOrderId(current) !== id ? choices.findIndex(item => sameMeter(current, item)) : -1
        chosenExtra = selected < 0 && current && meterOrderId(current) !== id ? current : null
        moreChoice = -1
    }
    function chooseExtra(pin) {
        const entry = candidate
        if (!validMeter(entry) || measureCount === 0) return
        if (pin) {
            if (setMeterPlacement(entry, true, "")) {
                selected = choices.findIndex(item => sameMeter(item, entry))
                chosenExtra = null
                moreChoice = -1
            }
            return
        }
        const index = choices.findIndex(item => sameMeter(item, entry))
        chosenExtra = index < 0 ? entry : null
        selected = index
        applyMeter(true)
    }

    Component.onCompleted: {
        readPalette()
        const initialMeter = {n: 4, d: 4}
        selected = choices.findIndex(item => sameMeter(item, initialMeter))
        chosenExtra = selected < 0 ? initialMeter : null
    }
    property string result: ""
    function applyMeter(fromMore = false) {
        if (measureCount <= 0 || !validMeter(activeMeter)) return
        let outcome
        if (measureCount === 1 && typeof scoreEdits?.changeMeterFromSelection === "function") {
            outcome = scoreEdits.changeMeterFromSelection(numerator, denominator, appearance,
                          activeMeter.top ?? "", activeMeter.bottom ?? "", activeMeter.groups ?? [])
        } else if (activeMeter.top || activeMeter.bottom || activeMeter.groups?.length) {
            outcome = scoreEdits?.changeSelectedMeterWithDetails(numerator, denominator, appearance,
                          activeMeter.top ?? "", activeMeter.bottom ?? "", activeMeter.groups ?? []) ?? "stale"
        } else {
            outcome = appearance === "numeric"
                      ? scoreEdits?.changeSelectedMeter(numerator, denominator) ?? "stale"
                      : scoreEdits?.changeSelectedMeterWithAppearance(numerator, denominator, appearance) ?? "stale"
        }
        if (outcome === "applied") {
            if (morePopup.isOpened) morePopup.close()
            finished(true)
        } else {
            // The score can reject an unsafe duration change. Keep the dialog
            // open and the explanation visible, even with a scrolled grid.
            result = outcome
            if (fromMore && morePopup.isOpened) morePopup.close()
        }
    }
    readonly property int measureCount: scoreEdits?.meterMeasureCount() ?? 0
    readonly property var allPrimary: defaultMeters.concat(extraPresets(paletteSnapshot.value?.pinnedMeters))
    readonly property var hiddenMeters: {
        const saved = paletteSnapshot.value?.hiddenMeters
        const ids = []
        for (let i = 0; i < Math.min(saved?.length ?? 0, 40); ++i) {
            const id = saved[i]
            if (typeof id === "string" && !ids.includes(id)) ids.push(id)
        }
        return ids
    }
    readonly property var choices: allPrimary.filter(entry => !hiddenMeters.includes(meterOrderId(entry)))
    readonly property var orderedMeters: PaletteOrder.mergeOrder(choices, paletteSnapshot.value?.meterPrimaryOrder, meterOrderId)
    readonly property var orderedExtras: PaletteOrder.mergeOrder(availableExtras, paletteSnapshot.value?.meterExtraOrder, meterOrderId)
    property string primaryDrop: ""
    property string extraDrop: ""
    property string meterDrag: ""
    property bool dragFromMore: false
    readonly property bool insertingPrimary: dragFromMore && primaryDrop.startsWith(transferToGrid)

    function previewMeter(extra, id, destination) {
        meterDrag = destination ? id : ""
        dragFromMore = extra
        primaryDrop = extra ? (destination.startsWith(transferToGrid) ? destination : "") : destination
        extraDrop = extra && !destination.startsWith(transferToGrid) ? destination : ""
    }
    function previewDestination(extra) {
        const items = extra ? orderedExtras : orderedMeters
        const destination = extra ? extraDrop : insertingPrimary ? primaryDrop.slice(transferToGrid.length) : primaryDrop
        const index = items.findIndex(item => meterOrderId(item) === destination)
        return !extra && insertingPrimary && index < 0 ? items.length : index
    }
    readonly property string transferToMore: "__more__"
    readonly property string transferToGrid: "__grid__"

    function crossGridTarget(tile, extra, position) {
        const point = tile.mapToGlobal(tile.mapFromItem(null, position.x, position.y))
        const inside = item => item && item.visible && item.contains(item.mapFromGlobal(point))
        if (extra) {
            if (!morePopup.isOpened || inside(moreContent) || inside(more) || !inside(scroll) || !inside(meterGrid)) return ""
            return transferToGrid + PaletteOrder.slotAt(meterGrid, meterCells, point)
        }
        return inside(scroll) && inside(more) ? transferToMore : ""
    }
    function moveMeter(extra, id, destination) {
        previewMeter(extra, id, "")
        const entry = (extra ? orderedExtras : orderedMeters).find(item => meterOrderId(item) === id)
        if (!entry) return
        if (extra && destination.startsWith(transferToGrid)) setMeterPlacement(entry, true, destination.slice(transferToGrid.length))
        else if (!extra && destination === transferToMore) setMeterPlacement(entry, false, "")
        else reorderMeters(extra, id, destination)
    }
    function setMeterPlacement(entry, toPrimary, before) {
        if (!validMeter(entry) || typeof paletteSnapshot.revision !== "string") return false
        const id = meterOrderId(entry)
        const isMain = choices.some(item => sameMeter(item, entry))
        if (isMain === toPrimary) return false
        const previous = activeMeter
        const pinned = extraPresets(paletteSnapshot.value?.pinnedMeters)
        const hidden = hiddenMeters.filter(key => key !== id)
        const primaryOrder = orderedMeters.map(meterOrderId).filter(key => key !== id)
        const extraOrder = orderedExtras.map(meterOrderId).filter(key => key !== id)
        if (toPrimary) {
            if (!allPrimary.some(item => sameMeter(item, entry))) {
                if (pinned.length >= 24) { result = "palette-full"; return false }
                pinned.push(normalizedExtra(entry))
            }
            const index = primaryOrder.indexOf(before)
            primaryOrder.splice(index < 0 ? primaryOrder.length : index, 0, id)
        } else {
            hidden.push(id)
            extraOrder.push(id)
        }
        const saved = storage.compareAndSet(paletteSnapshot.revision, Object.assign({}, paletteSnapshot.value,
            {pinnedMeters: pinned, hiddenMeters: hidden, meterPrimaryOrder: primaryOrder, meterExtraOrder: extraOrder}))
        readPalette()
        selected = previous ? choices.findIndex(item => sameMeter(item, previous)) : -1
        chosenExtra = selected < 0 && validMeter(previous) ? previous : null
        moreChoice = -1
        if (!saved) result = "palette-conflict"
        else result = ""
        return saved
    }
    function meterMenu(id, extra) {
        const items = (extra ? orderedExtras : orderedMeters).map(meterOrderId)
        const index = items.indexOf(id)
        const editable = typeof paletteSnapshot.revision === "string" && index >= 0
        return [
            {id: "transfer", icon: extra ? IconCode.PLUS : IconCode.MINUS,
             title: tr(extra ? "Add to grid" : "Move to More"), enabled: editable},
            ...(isCustomMeter(id) ? [{id: "delete", icon: IconCode.DELETE_TANK,
                 title: tr("Delete custom time signature"), enabled: editable}] : [])
        ]
    }
    function meterMenuAction(action, id, extra) {
        if (action === "delete") { deleteCustomMeter(id); return }
        if (action === "transfer") {
            moveMeter(extra, id, extra ? transferToGrid : transferToMore)
            return
        }
    }
    component MeterTileMenu: MuseControls.ContextMenuLoader {
        required property string orderKey
        property bool extra: false
        items: root.meterMenu(orderKey, extra)
        onHandleMenuItem: action => Qt.callLater(root.meterMenuAction, action, orderKey, extra)
    }

    function meterOrderId(meter) {
        const base = meter.n + "/" + meter.d + ":" + (meter.appearance ?? "numeric")
        return meter.top || meter.bottom || meter.groups?.length
               ? base + ":" + JSON.stringify([meter.top ?? "", meter.bottom ?? "", Array.from(meter.groups ?? [], node => [node.position, node.action])])
               : base
    }
    function reorderMeters(extra, origin, destination) {
        const items = extra ? orderedExtras : orderedMeters
        const next = PaletteOrder.moveOrder(items, origin, destination, meterOrderId)
        if (!next || typeof paletteSnapshot.revision !== "string") return
        const key = extra ? "meterExtraOrder" : "meterPrimaryOrder"
        const saved = storage.compareAndSet(paletteSnapshot.revision, Object.assign({}, paletteSnapshot.value, {[key]: next}))
        const previous = activeMeter
        const pending = availableExtras[moreChoice]
        readPalette()
        selected = previous ? choices.findIndex(entry => sameMeter(entry, previous)) : -1
        chosenExtra = selected < 0 && validMeter(previous) ? previous : null
        moreChoice = pending ? availableExtras.findIndex(entry => sameMeter(entry, pending)) : -1
        result = saved ? "" : "palette-conflict"
    }
    component StockMeterIcon: Item {
        id: preview
        required property var meter
        required property color ink
        readonly property var art: {
            if (!meter || typeof root.scoreEdits?.stockPaletteIcon !== "function") return ({})
            const stockArt = root.scoreEdits.stockPaletteIcon("time-signatures",
                meter.n + "/" + meter.d + ":" + (meter.appearance ?? "numeric"), {})
            if (!(meter.top || meter.bottom) && stockArt.icon) return stockArt
            if ((meter.appearance ?? "numeric") === "numeric")
                return root.scoreEdits.stockPaletteIcon("time-signatures", "custom",
                    {n: meter.n, d: meter.d, top: meter.top ?? "", bottom: meter.bottom ?? ""})
            return stockArt
        }
        implicitWidth: 44
        implicitHeight: 48
        MuseControls.IconView {
            anchors.fill: parent
            visible: !!preview.art.icon
            icon: preview.art.icon
        }
        Text {
            anchors.centerIn: parent
            visible: !preview.art.icon && !!preview.meter
            text: preview.meter ? (preview.meter.top || preview.meter.n) + "\n" + (preview.meter.bottom || preview.meter.d) : ""
            horizontalAlignment: Text.AlignHCenter
            color: preview.ink
            font.pixelSize: 15
        }
    }

    readonly property var denominators: [1, 2, 4, 8, 16, 32, 64]
    readonly property var activeMeter: selected >= 0 ? choices[selected] : chosenExtra
    readonly property int numerator: activeMeter?.n ?? 0
    readonly property int denominator: activeMeter?.d ?? 0
    readonly property string appearance: activeMeter?.appearance ?? "numeric"
    readonly property var explanations: ({
        "palette-full": "The meter grid already has 24 extra entries.",
        "palette-conflict": "The meter grid could not be saved. Reopen the dialog and try again.",
        "stale": "The selection or score changed. Close this window and select the measures again.",
        "invalid-target": "This selection cannot be rewritten as a score-wide meter.",
        "invalid-signature": "Choose a numerator from 1 to 128 and a valid note value.",
        "irregular": "The selection includes a pickup or an irregular measure.",
        "internal-change": "The selection already contains an internal time signature change.",
        "local-meter": "The selection contains a local time signature.",
        "interrupted": "The selection crosses a section break or frame.",
        "incomplete": "The selected duration does not divide exactly into complete measures of that meter. Select enough complete measures or choose a compatible meter.",
        "tuplet-boundary": "A tuplet would cross a new barline. Choose another starting measure or time signature. Nothing was changed.",
        "native-rejected": "The score could not be rewritten safely. Nothing was changed."
    })
    readonly property var italian: ({
        "A tuplet would cross a new barline. Choose another starting measure or time signature. Nothing was changed.": "Un gruppo irregolare finirebbe a cavallo di una nuova stanghetta. Scegli un’altra battuta iniziale o un’altra indicazione metrica. Lo spartito non è stato modificato.",
        "Cut time (Bach)": "Tempo tagliato (Bach)",
        "Cut triple time (9/8)": "Tempo ternario tagliato (9/8)",
        "Select a note or rest, or at least two complete measures.": "Seleziona una nota, una pausa o almeno due battute intere.",
        "Apply from this measure, as in MuseScore.": "Applica da questa battuta in avanti, come in MuseScore.",
        "Change time signature": "Cambia indicazione metrica",
        "Set the meter for the selected complete measure, across all staves.": "Imposta il metro della battuta selezionata su tutti i righi.",
        "Set the meter for %1 complete measures, across all staves. The following music keeps its original position.": "Imposta il metro di %1 battute intere su tutti i righi. La musica successiva mantiene la posizione originale.",
        "Custom time signature": "Indicazione di tempo personalizzata", "More": "Altro", "Less": "Meno",
        "Numerator": "Numeratore",
        "Create time signature": "Crea indicazione metrica",
        "Use time signature": "Usa indicazione metrica",
        "Add to grid": "Aggiungi alla griglia",
        "Move to More": "Sposta in Altro",
        "Delete custom time signature": "Elimina indicazione personalizzata",
        "Drag time signatures to reorder them or move them between More and the main grid.": "Trascina le indicazioni metriche per riordinarle o spostarle tra Altro e la griglia principale.",
        "The meter grid already has 24 extra entries.": "La griglia contiene già 24 indicazioni metriche aggiuntive.",
        "The meter grid could not be saved. Reopen the dialog and try again.": "Impossibile salvare la griglia del metro. Riapri la finestra e riprova.",
        "Denominator": "Denominatore",
        "Common time": "Tempo comune", "Cut time": "Tempo tagliato",
        "Cancel": "Annulla",
        "The selection or score changed. Close this window and select the measures again.": "La selezione o la partitura è cambiata. Chiudi la finestra e seleziona di nuovo le battute.",
        "This selection cannot be rewritten as a score-wide meter.": "Non è possibile riscrivere questa selezione con un metro valido per tutti i righi.",
        "Choose a numerator from 1 to 128 and a valid note value.": "Scegli un numeratore da 1 a 128 e un valore di nota valido.",
        "The selection includes a pickup or an irregular measure.": "La selezione comprende un’anacrusi o una battuta irregolare.",
        "The selection already contains an internal time signature change.": "La selezione contiene già un cambio di metro al suo interno.",
        "The selection contains a local time signature.": "La selezione contiene un’indicazione di tempo locale.",
        "The selection crosses a section break or frame.": "La selezione attraversa un’interruzione di sezione o una cornice.",
        "The selected duration does not divide exactly into complete measures of that meter. Select enough complete measures or choose a compatible meter.": "La durata selezionata non si divide esattamente in battute intere con questo metro. Seleziona un intervallo compatibile o scegli un altro metro.",
        "The score could not be rewritten safely. Nothing was changed.": "Impossibile riscrivere la partitura in sicurezza. Non è stato modificato nulla."
    })
    function tr(text) { return /^it(?:[-_]|$)/i.test(languageTag) ? italian[text] || text : text }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            id: scroll
            clip: true
            contentHeight: fields.implicitHeight
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff

            ColumnLayout {
                id: fields
                width: scroll.availableWidth
                MuseControls.StyledTextLabel {
                    Layout.fillWidth: true
                    visible: true
                    wrapMode: Text.WordWrap
                    text: root.measureCount > 1
                          ? root.tr("Set the meter for %1 complete measures, across all staves. The following music keeps its original position.").arg(root.measureCount)
                          : root.tr(root.measureCount === 1 ? "Apply from this measure, as in MuseScore." : "Select a note or rest, or at least two complete measures.")
                }

                Item {
                    implicitWidth: meterGrid.implicitWidth
                    implicitHeight: meterGrid.implicitHeight
                    Layout.alignment: Qt.AlignHCenter
                    Rectangle { anchors.fill: parent; color: ui.theme.textFieldColor }
                    GridLayout {
                        id: meterGrid
                        anchors.fill: parent
                        columns: Math.min(8, Math.max(1, Math.floor(fields.width / 48)))
                        rowSpacing: 0
                        columnSpacing: 0
                        Repeater {
                            id: meterCells
                            model: root.orderedMeters
                            delegate: RepriseUi.PaletteTile {
                                id: meterTile
                                metatoolBadge: root.metatoolFor(modelData)
                                readonly property string orderKey: root.meterOrderId(modelData)
                                required property var modelData
                                required property int index
                                Layout.column: index % meterGrid.columns
                                Layout.row: Math.floor(index / meterGrid.columns)
                                Layout.minimumWidth: 48
                                Layout.preferredWidth: 48
                                Layout.maximumWidth: 48
                                Layout.preferredHeight: 65
                                objectName: "meter_" + (modelData.appearance ?? (modelData.n + "_" + modelData.d))
                                text: modelData.title ? root.tr(modelData.title) : root.meterLabel(modelData)
                                accentButton: root.activeMeter ? root.sameMeter(root.activeMeter, modelData) : false
                                toolTipTitle: text
                                opacity: primaryShift.sourceHidden && primaryMeterDrag.ghostVisible ? 0 : 1
                                z: primaryShift.shifted ? 1 : 0
                                transform: RepriseUi.PalettePreviewShift {
                                    id: primaryShift
                                    index: meterTile.index
                                    columns: meterGrid.columns
                                    cellWidth: meterTile.width
                                    cellHeight: meterTile.height
                                    origin: root.dragFromMore ? -1 : root.orderedMeters.findIndex(item => root.meterOrderId(item) === root.meterDrag)
                                    destination: root.previewDestination(false)
                                    insert: root.insertingPrimary
                                }
                                contentItem: Component {
                                    StockMeterIcon { meter: meterTile.modelData; ink: meterTile.iconColor }
                                }
                                RepriseUi.PaletteReorderDrag {
                                    id: primaryMeterDrag
                                    grid: meterGrid
                                    viewport: scroll
                                    repeater: meterCells
                                    originId: meterTile.orderKey
                                    externalTarget: position => root.crossGridTarget(meterTile, false, position)
                                    enabled: typeof root.paletteSnapshot.revision === "string"
                                    onDropPreview: destination => root.previewMeter(false, meterTile.orderKey, destination)
                                    onMoveRequested: (origin, destination) => Qt.callLater(root.moveMeter, false, origin, destination)
                                }
                                TapHandler {
                                    acceptedButtons: Qt.RightButton
                                    onTapped: point => primaryMenu.show(point.position)
                                }
                                Keys.onPressed: function(event) {
                                    if (event.key === Qt.Key_Menu) {
                                        primaryMenu.show(Qt.point(0, meterTile.height))
                                        event.accepted = true
                                    }
                                }
                                MeterTileMenu { id: primaryMenu; orderKey: meterTile.orderKey }
                                onClicked: {
                                    root.selected = root.choices.findIndex(entry => root.sameMeter(entry, modelData))
                                    root.result = ""
                                }
                            }
                        }
                        MuseControls.FlatButton {
                            id: more
                            objectName: "customMeter"
                            transparent: true
                            accentButton: true
                            readonly property int cells: Math.min(2, meterGrid.columns)
                            readonly property int used: root.orderedMeters.length
                            readonly property int remainder: used % meterGrid.columns
                            Layout.column: meterGrid.columns - cells
                            Layout.row: Math.floor(used / meterGrid.columns) + (remainder > Layout.column ? 1 : 0)
                            Layout.columnSpan: cells
                            Layout.preferredWidth: cells * 48
                            Layout.preferredHeight: 64
                            text: root.tr("More")
                            onClicked: {
                                if (morePopup.isOpened) { morePopup.close(); return; }
                                // Preserve the choice if another window added entries out of band.
                                const active = root.activeMeter;
                                root.readPalette();
                                const found = active ? root.choices.findIndex(entry => root.sameMeter(entry, active)) : -1;
                                root.chosenExtra = found < 0 && root.validMeter(active) ? active : null;
                                root.selected = found;
                                root.moreChoice = -1;
                                morePopup.open();
                            }
                            MuseControls.StyledPopupView {
                                id: morePopup
                                objectName: "meterMorePopup"
                                parent: more
                                contentWidth: 386
                                contentHeight: moreContent.implicitHeight
                                ColumnLayout {
                                    id: moreContent
                                    width: morePopup.contentWidth
                                    spacing: 12
                                    RepriseUi.ActionButton {
                                        objectName: "meterExtraAdd"
                                        Layout.fillWidth: true
                                        text: root.tr("Add to grid")
                                        enabled: root.measureCount > 0 && root.validMeter(root.candidate)
                                                 && typeof root.paletteSnapshot.revision === "string"
                                                 && !root.choices.some(item => root.sameMeter(item, root.candidate))
                                        onClicked: root.chooseExtra(true)
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Math.min(260, extraGrid.implicitHeight) + 2
                                        visible: root.orderedExtras.length > 0
                                        color: ui.theme.backgroundPrimaryColor
                                        border.color: ui.theme.strokeColor
                                        border.width: 1

                                        ScrollView {
                                            id: meterExtrasScroll
                                            anchors.fill: parent
                                            anchors.margins: 1
                                            contentWidth: availableWidth
                                            contentHeight: extraGrid.implicitHeight
                                            ScrollBar.vertical: MuseControls.StyledScrollBar {}
                                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                            clip: true
                                            GridLayout {
                                                id: extraGrid
                                                width: meterExtrasScroll.availableWidth
                                                columns: Math.max(1, Math.floor(width / 48))
                                                rowSpacing: 0
                                                columnSpacing: 0
                                                Repeater {
                                                    id: extraMeterCells
                                                    model: root.orderedExtras
                                                    delegate: RepriseUi.PaletteTile {
                                                        id: extraMeterTile
                                                        metatoolBadge: root.metatoolFor(modelData)
                                                        readonly property string orderKey: root.meterOrderId(modelData)
                                                        Layout.column: index % extraGrid.columns
                                                        Layout.row: Math.floor(index / extraGrid.columns)
                                                        opacity: extraMeterDrag.ghostVisible && (extraShift.sourceHidden || (root.insertingPrimary && orderKey === root.meterDrag)) ? 0 : 1
                                                        z: extraShift.shifted ? 1 : 0
                                                        transform: RepriseUi.PalettePreviewShift {
                                                            id: extraShift
                                                            index: extraMeterTile.index
                                                            columns: extraGrid.columns
                                                            cellWidth: extraMeterTile.width
                                                            cellHeight: extraMeterTile.height
                                                            origin: root.dragFromMore ? root.orderedExtras.findIndex(item => root.meterOrderId(item) === root.meterDrag) : -1
                                                            destination: root.previewDestination(true)
                                                        }
                                                        required property var modelData
                                                        required property int index
                                                        objectName: "extraMeter_" + modelData.n + "_" + modelData.d
                                                        minWidth: 48
                                                        margins: 0
                                                        Layout.preferredWidth: 48
                                                        Layout.preferredHeight: 65
                                                        text: modelData.title ? root.tr(modelData.title) : root.meterLabel(modelData)
                                                        toolTipTitle: text
                                                        contentItem: Component {
                                                            StockMeterIcon { meter: extraMeterTile.modelData; ink: extraMeterTile.iconColor }
                                                        }
                                                        RepriseUi.PaletteReorderDrag {
                                                            id: extraMeterDrag
                                                            grid: extraGrid
                                                            viewport: meterExtrasScroll
                                                            repeater: extraMeterCells
                                                            originId: extraMeterTile.orderKey
                                                            externalTarget: position => root.crossGridTarget(extraMeterTile, true, position)
                                                            enabled: typeof root.paletteSnapshot.revision === "string"
                                                            onDropPreview: destination => root.previewMeter(true, extraMeterTile.orderKey, destination)
                                                            onMoveRequested: (origin, destination) => Qt.callLater(root.moveMeter, true, origin, destination)
                                                        }
                                                        TapHandler {
                                                            acceptedButtons: Qt.RightButton
                                                            onTapped: point => extraMenu.show(point.position)
                                                        }
                                                        Keys.onPressed: function(event) {
                                                            if (event.key === Qt.Key_Menu) {
                                                                extraMenu.show(Qt.point(0, extraMeterTile.height))
                                                                event.accepted = true
                                                            }
                                                        }
                                                        MeterTileMenu { id: extraMenu; orderKey: extraMeterTile.orderKey; extra: true }
                                                        accentButton: !!root.candidate && root.sameMeter(root.candidate, modelData)
                                                        onClicked: {
                                                            root.moreChoice = root.availableExtras.findIndex(entry => root.sameMeter(entry, modelData))
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                    }
                                    MuseControls.StyledTextLabel {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignHCenter
                                        wrapMode: Text.WordWrap
                                        text: root.tr("Drag time signatures to reorder them or move them between More and the main grid.")
                                    }
                                    RepriseUi.ActionButton {
                                        objectName: "newMeter"
                                        text: root.tr("Create time signature")
                                        Layout.fillWidth: true
                                        onClicked: root.createMeter()
                                    }

                                    RepriseUi.ActionButton {
                                        objectName: "meterExtraUse"
                                        text: root.tr("Use time signature")
                                        Layout.alignment: Qt.AlignRight
                                        enabled: root.measureCount > 0 && root.validMeter(root.candidate)
                                        accentButton: true
                                        onClicked: root.chooseExtra(false)
                                    }
                                }
                            }
                        }
                    }
                }

                RepriseUi.PaletteTile {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: 48
                    Layout.preferredHeight: 65
                    visible: root.selected < 0 && !!root.chosenExtra
                    metatoolBadge: root.metatoolFor(root.chosenExtra)
                    text: root.chosenExtra ? root.meterLabel(root.chosenExtra) : ""
                    toolTipTitle: text
                    accentButton: true
                    contentItem: Component {
                        StockMeterIcon { meter: root.chosenExtra; ink: ui.theme.fontPrimaryColor }
                    }
                }

            }
        }
        MuseControls.StyledTextLabel {
            objectName: "meterFailure"
            Layout.fillWidth: true
            visible: root.result.length > 0
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: root.tr(root.explanations[root.result] || root.explanations["native-rejected"])
        }
        RowLayout {
            id: footer
            Layout.alignment: Qt.AlignRight
            Layout.minimumHeight: implicitHeight
            RepriseUi.ActionButton {
                objectName: "meterCancel"
                text: root.tr("Cancel")
                onClicked: root.finished(false)
            }
            RepriseUi.ActionButton {
                id: confirmation
                objectName: "meterApply"
                text: "OK"
                Layout.preferredWidth: 88
                accentButton: true
                enabled: root.measureCount > 0 && root.validMeter(root.activeMeter)
                onClicked: root.applyMeter()
            }
        }
    }
}
