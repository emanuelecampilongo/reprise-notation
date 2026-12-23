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
    readonly property var assignedBadges: MeasureMeta.shortcutsById("clef", paletteSnapshot.value)
    signal finished(bool applied)

    implicitWidth: 384
    implicitHeight: Math.min(476, Math.max(172, (root.measureCount === 1 ? 42 : 68) + 65 * Math.ceil((primaryClefs.length + (extras.length ? 2 : 0)) / 8)))
    property var paletteSnapshot: ({})
    property var clefContext: ({})
    property int extraSelection: -1
    property var propertiesDialog: null

    readonly property var catalog: choices.filter(clef => compatible(clef))
    readonly property var pinnedClefs: knownIds(paletteSnapshot.value?.pinnedClefs)
    readonly property var hiddenClefs: knownIds(paletteSnapshot.value?.hiddenClefs)
    readonly property var defaultPrimary: catalog.filter(clef => !hiddenClefs.includes(clef.id)
        && clef.defaultTile && (clefContext.staffGroup || clef.group === "standard"))
    readonly property var primaryClefs: defaultPrimary.concat(pinnedClefs.map(id => catalog.find(clef => clef.id === id))
        .filter(clef => clef && !hiddenClefs.includes(clef.id) && !defaultPrimary.some(primary => primary.id === clef.id)))
    readonly property var extras: catalog.filter(clef => !primaryClefs.some(primary => primary.id === clef.id))
    readonly property string staffOrderKey: clefContext.staffGroup || "standard"
    readonly property var orderedPrimary: PaletteOrder.mergeOrder(primaryClefs, paletteSnapshot.value?.clefPrimaryOrder?.[staffOrderKey], clefOrderId)
    readonly property var orderedExtras: PaletteOrder.mergeOrder(extras, paletteSnapshot.value?.clefExtraOrder?.[staffOrderKey], clefOrderId)
    property string primaryDrop: ""
    property string extraDrop: ""
    property string dragOrigin: ""
    property bool dragFromMore: false
    readonly property int tileWidth: 48
    readonly property int tileHeight: 65
    readonly property bool insertingPrimary: dragFromMore && primaryDrop.startsWith(transferToGrid)
    readonly property int primaryGap: gapIndex(false)
    readonly property int extraGap: gapIndex(true)
    readonly property string transferToMore: "__more__"
    readonly property string transferToGrid: "__grid__"

    function applyClef(selection) {
        const clef = choices[selection]
        if (!canSelect(clef)) return false
        const outcome = scoreEdits?.changeSelectedClef(clef.id) ?? "stale"
        if (outcome !== "applied") {
            status = outcome
            return false
        }
        // Close before finished tears down the dialog and its popup anchor.
        if (morePopup.isOpened) morePopup.close()
        finished(true)
        return true
    }
    // Hit-test the original slots, not the animated tiles. Otherwise a tile
    // sliding under a stationary pointer can repeatedly change the destination.
    function slotId(extra, point) {
        const grid = extra ? otherClefs : primaryGrid
        const columns = grid.columns
        const column = Math.floor(point.x / tileWidth)
        const row = Math.floor(point.y / tileHeight)
        const items = extra ? orderedExtras : orderedPrimary
        return row >= 0 && column >= 0 && column < columns
            ? items[row * columns + column]?.id ?? "" : ""
    }
    function previewClef(extra, id, destination) {
        dragOrigin = destination ? id : ""
        dragFromMore = extra
        primaryDrop = extra
            ? (destination.startsWith(transferToGrid) ? destination : "")
            : destination
        extraDrop = extra && !destination.startsWith(transferToGrid) ? destination : ""
    }
    function gapIndex(extra) {
        if (!dragOrigin) return -1
        const items = extra ? orderedExtras : orderedPrimary
        if (!extra && insertingPrimary) {
            const index = items.findIndex(clef => clef.id === primaryDrop.slice(transferToGrid.length))
            return index < 0 ? items.length : index
        }
        if (dragFromMore !== extra) return -1
        const destination = extra ? extraDrop : primaryDrop
        if (destination === dragOrigin) return -1
        return items.findIndex(clef => clef.id === destination)
    }
    function visualIndex(extra, index) {
        const gap = extra ? extraGap : primaryGap
        if (gap < 0) return index
        if (!extra && insertingPrimary) return index >= gap ? index + 1 : index
        const items = extra ? orderedExtras : orderedPrimary
        const origin = items.findIndex(clef => clef.id === dragOrigin)
        if (origin === index) return gap
        if (origin < gap && index > origin && index <= gap) return index - 1
        if (origin > gap && index < origin && index >= gap) return index + 1
        return index
    }

    function crossGridTarget(tile, position) {
        const point = tile.mapToGlobal(tile.mapFromItem(null, position.x, position.y))
        const inside = item => item && item.visible && item.contains(item.mapFromGlobal(point))
        if (tile.extra) {
            if (!morePopup.isOpened || inside(extraContent) || inside(moreClefs)
                || !inside(scroll) || !inside(primaryGrid)) return ""
            return transferToGrid + slotId(false, primaryGrid.mapFromGlobal(point))
        }
        return inside(scroll) && inside(moreClefs) ? transferToMore : ""
    }
    function moveClef(extra, id, destination) {
        previewClef(extra, id, "")
        if (extra && destination.startsWith(transferToGrid)) {
            const target = destination.slice(transferToGrid.length)
            const order = orderedPrimary.map(clefOrderId)
            const index = order.indexOf(target)
            order.splice(index < 0 ? order.length : index, 0, id)
            pinClef(id, order)
        } else if (!extra && destination === transferToMore) {
            removeFromGrid(id)
        } else {
            reorderClefs(extra, id, destination)
        }
    }
    function pinClef(id, order) {
        if (!extras.some(clef => clef.id === id)) return false
        const groups = Object.assign({}, paletteSnapshot.value?.clefPrimaryOrder || ({}), {[staffOrderKey]: order})
        return savePalette({
            pinnedClefs: pinnedClefs.includes(id) ? pinnedClefs : pinnedClefs.concat(id),
            hiddenClefs: hiddenClefs.filter(value => value !== id),
            clefPrimaryOrder: groups
        })
    }

    function clefOrderId(clef) { return clef.id }
    function reorderClefs(extra, origin, destination) {
        const name = extra ? "clefExtraOrder" : "clefPrimaryOrder"
        const items = extra ? orderedExtras : orderedPrimary
        const next = PaletteOrder.moveOrder(items, origin, destination, clefOrderId)
        if (!next) return
        const groups = Object.assign({}, paletteSnapshot.value?.[name] || ({}), {[staffOrderKey]: next})
        savePalette({[name]: groups})
    }
    readonly property bool canUseExtra: canSelect(choices[extraSelection])
    readonly property bool canPinExtra: canUseExtra && typeof paletteSnapshot.revision === "string"

    function compatible(clef) {
        const group = clefContext.staffGroup
        return !group || clef.group === group || (group === "jianpu" && clef.group === "standard")
    }
    function canSelect(clef) {
        return !!clef && measureCount > 0 && compatible(clef)
            && (measureCount === 1 || (clef.group === "standard"
                && (!clefContext.staffGroup || clefContext.staffGroup === "standard")))
    }
    function knownIds(value) {
        const result = []
        for (let i = 0; i < Math.min(value?.length ?? 0, choices.length); ++i) {
            const id = value[i]
            if (choiceIndex(id) >= 0 && !result.includes(id)) result.push(id)
        }
        return result
    }
    function choiceIndex(clefId) { return choices.findIndex(clef => clef.id === clefId) }
    function finiteWithin(value, fallback, min, max) {
        return typeof value === "number" && Number.isFinite(value) && value >= min && value <= max ? value : fallback
    }
    function appearance(clefId) {
        const p = paletteSnapshot.value?.clefCellProperties?.[clefId]
        return {
            name: typeof p?.name === "string" && p.name.length <= 64 ? p.name : "",
            scale: finiteWithin(p?.scale, 1, 0.1, 10),
            drawStaff: typeof p?.drawStaff === "boolean" ? p.drawStaff : true,
            xOffset: finiteWithin(p?.xOffset, 0, -10, 10),
            yOffset: finiteWithin(p?.yOffset, 0, -10, 10)
        }
    }
    function readPalette() {
        paletteSnapshot = typeof storage?.read === "function" ? storage.read() : ({})
    }
    function savePalette(changes) {
        const saved = typeof paletteSnapshot.revision === "string"
            && storage.compareAndSet(paletteSnapshot.revision, Object.assign({}, paletteSnapshot.value, changes))
        readPalette()
        status = saved ? "" : "palette-conflict"
        return saved
    }
    function useExtra(pin) {
        if (!canUseExtra || (pin && !canPinExtra)) return
        if (!pin) {
            // On failure expose the reason in the popup and keep the score intact.
            applyClef(extraSelection)
            return
        }
        const id = choices[extraSelection].id
        if (pinClef(id, orderedPrimary.map(clefOrderId).concat(id))) {
            selected = choiceIndex(id)
            extraSelection = -1
        }
    }
    function clefMenu(clefId, extra) {
        const items = (extra ? orderedExtras : orderedPrimary).map(clefOrderId)
        const index = items.indexOf(clefId)
        const editable = typeof paletteSnapshot.revision === "string" && index >= 0
        return [
            {id: "transfer", icon: extra ? IconCode.PLUS : IconCode.MINUS,
             title: tr(extra ? "Add to grid" : "Move to More"), enabled: editable},
            {id: "properties", title: tr("Properties…"), icon: IconCode.SETTINGS_COG}
        ]
    }
    function clefMenuAction(action, clefId, extra) {
        if (action === "properties") { openProperties(clefId); return }
        if (action === "transfer") {
            moveClef(extra, clefId, extra ? transferToGrid : transferToMore)
            return
        }
    }
    function removeFromGrid(clefId) {
        if (!primaryClefs.some(clef => clef.id === clefId)) return
        if (savePalette({pinnedClefs: pinnedClefs.filter(id => id !== clefId), hiddenClefs: hiddenClefs.concat(clefId)})
            && choices[selected]?.id === clefId) selected = -1
    }
    function openProperties(clefId) {
        const index = choiceIndex(clefId)
        if (index < 0 || propertiesDialog) return
        readPalette()
        const revision = paletteSnapshot.revision
        if (typeof revision !== "string") return
        const appearanceDraft = appearance(clefId)
        const displayName = appearanceDraft.name || tr(choices[index].title)
        if (morePopup.isOpened) morePopup.close()
        // Load the native palette dialog only when it is needed. The picker
        // itself can also be loaded by the non-graphical settings tests.
        const nativeProperties = Qt.createComponent(Qt.resolvedUrl("NativeCellProperties.qml"), Component.PreferSynchronous, root)
        if (nativeProperties.status !== Component.Ready) {
            console.error(nativeProperties.errorString())
            nativeProperties.destroy()
            return
        }
        propertiesDialog = nativeProperties.createObject(root, {
            properties: JSON.stringify(Object.assign({}, appearanceDraft, {name: displayName}))
        })
        const dialog = propertiesDialog
        if (!dialog) {
            nativeProperties.destroy()
            return
        }
        dialog.draftAccepted.connect(values => saveProperties(clefId, revision, values, displayName))
        dialog.closed.connect(() => {
            propertiesDialog = null
            dialog.destroy()
            nativeProperties.destroy()
        })
        dialog.show()
    }
    function saveProperties(clefId, revision, values, displayName) {
        if (choiceIndex(clefId) < 0 || typeof revision !== "string" || revision !== paletteSnapshot.revision) {
            status = "palette-conflict"
            return
        }
        const data = Object.assign({}, paletteSnapshot.value?.clefCellProperties)
        const previous = appearance(clefId)
        const name = values.name.trim().slice(0, 64)
        data[clefId] = {
            name: name === displayName ? previous.name : name,
            scale: finiteWithin(values.scale, previous.scale, 0.1, 10),
            drawStaff: !!values.drawStaff,
            xOffset: finiteWithin(values.xOffset, previous.xOffset, -10, 10),
            yOffset: finiteWithin(values.yOffset, previous.yOffset, -10, 10)
        }
        savePalette({clefCellProperties: data})
    }

    Component.onCompleted: {
        readPalette()
        clefContext = typeof scoreEdits?.clefContext === "function" ? scoreEdits.clefContext() || ({}) : ({})
        selected = choiceIndex(clefContext.currentClef ?? "G")
        if (!canSelect(choices[selected])) selected = -1
    }
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: tr("Change clef")
    readonly property bool bundleDialogResizable: false
    readonly property int measureCount: scoreEdits?.clefMeasureCount() ?? 0
    property int selected: 0
    property string status: ""
    readonly property var errors: ({
        "palette-conflict": "The clef grid could not be saved. Reopen the dialog and try again.",
        "stale": "The selection or score changed. Open the picker again.",
        "unsupported": "The selected staff or range does not support this clef change.",
        "internal-change": "The selected measures include another clef change. Nothing was changed.",
        "failed": "The old clef could not be preserved at the boundary. Nothing was changed."
    })
    readonly property var italian: ({
        "Change clef": "Cambia chiave",
        "Treble": "Chiave di violino", "Bass": "Chiave di basso",
        "Alto": "Chiave di contralto", "Tenor": "Chiave di tenore",
        "Percussion": "Chiave di percussione", "Tablature": "Tablatura",
        "Treble 8 below": "Chiave di violino con ottava sotto", "Treble 8 above": "Chiave di violino con ottava sopra",
        "Treble 15 above": "Chiave di violino con quindicesima sopra", "Bass 8 below": "Chiave di basso con ottava sotto",
        "Bass 8 above": "Chiave di basso con ottava sopra", "More": "Altro", "Less": "Meno",
        "Choose the clef for the selected staff, from the start of its measure.": "Scegli la chiave del rigo selezionato, dall’inizio della battuta.",
        "Change the clef on one staff for %1 complete measures. The following clef is preserved.": "Cambia la chiave di un solo rigo per %1 battute intere. La chiave successiva resta invariata.",
        "Select at least two complete measures on just one staff.": "Seleziona almeno due battute intere su un solo rigo.",
        "The selection or score changed. Open the picker again.": "La selezione o la partitura è cambiata. Riapri il selettore.",
        "The selected staff or range does not support this clef change.": "Il rigo o l’intervallo selezionato non supporta questo cambio di chiave.",
        "The selected measures include another clef change. Nothing was changed.": "Le battute selezionate contengono già un cambio di chiave. Non è stato modificato nulla.",
        "The old clef could not be preserved at the boundary. Nothing was changed.": "Impossibile conservare la chiave precedente al confine dell’intervallo. Non è stato modificato nulla.",
        "Use clef": "Usa chiave", "Add to grid": "Aggiungi alla griglia",
        "Drag clefs to reorder them or move them to the main grid. Drag a main-grid clef onto More to move it here.": "Trascina le chiavi per riordinarle o spostarle nella griglia principale. Per spostare qui una chiave della griglia, trascinala su Altro.",
        "The clef grid could not be saved. Reopen the dialog and try again.": "Impossibile salvare la griglia delle chiavi. Riapri la finestra e riprova.",
        "Treble 15 below": "Chiave di violino con quindicesima sotto",
        "Double treble 8 below": "Doppia chiave di violino con ottava sotto",
        "Treble 8 below with C clef": "Chiave di violino con ottava sotto e chiave di Do",
        "Treble with optional 8 below": "Chiave di violino con ottava sotto facoltativa",
        "French violin": "Chiave di violino francese",
        "Soprano": "Chiave di soprano",
        "Mezzo-soprano": "Chiave di mezzosoprano",
        "Tenor 8 below": "Chiave di tenore con ottava sotto",
        "Baritone (C clef)": "Chiave di baritono (Do)",
        "C clef, H shape (19th century)": "Chiave di Do a forma di H (XIX secolo)",
        "Soprano (French, 18th century)": "Chiave di soprano francese (XVIII secolo)",
        "Alto (French, 18th century)": "Chiave di contralto francese (XVIII secolo)",
        "Tenor (French, 18th century)": "Chiave di tenore francese (XVIII secolo)",
        "Soprano (French, 20th century)": "Chiave di soprano francese (XX secolo)",
        "Alto (French, 20th century)": "Chiave di contralto francese (XX secolo)",
        "Tenor (French, 20th century)": "Chiave di tenore francese (XX secolo)",
        "Bass 15 above": "Chiave di basso con quindicesima sopra",
        "Bass 15 below": "Chiave di basso con quindicesima sotto",
        "Baritone (F clef)": "Chiave di baritono (Fa)",
        "Subbass": "Chiave di sottobasso",
        "F clef (French, 18th century)": "Chiave di Fa francese (XVIII secolo)",
        "F clef (19th century)": "Chiave di Fa (XIX secolo)",
        "Percussion 2": "Chiave di percussione 2",
        "Tablature (4 strings)": "Tablatura (4 corde)",
        "Tablature Serif": "Tablatura con grazie",
        "Tablature Serif (4 strings)": "Tablatura con grazie (4 corde)",
        "Properties…": "Proprietà…", "Move to More": "Sposta in Altro",
        "Clef tile properties": "Proprietà della tessera", "Name": "Nome", "Scale": "Scala",
        "Horizontal offset": "Spostamento orizzontale", "Vertical offset": "Spostamento verticale",
        "Draw staff": "Mostra pentagramma",
        "Cancel": "Annulla"
    })
    function tr(text) { return /^it(?:[-_]|$)/i.test(languageTag) ? italian[text] || text : text }
    // Historical master order; render each ID through MuseScore's stock palette.
    readonly property var choices: [
        { id: "G", title: "Treble", group: "standard", defaultTile: true },
        { id: "G8va", title: "Treble 8 above", group: "standard", defaultTile: true },
        { id: "G15ma", title: "Treble 15 above", group: "standard", defaultTile: true },
        { id: "G8vb", title: "Treble 8 below", group: "standard", defaultTile: true },
        { id: "G15mb", title: "Treble 15 below", group: "standard" },
        { id: "G8vbo", title: "Double treble 8 below", group: "standard" },
        { id: "G8vbc", title: "Treble 8 below with C clef", group: "standard" },
        { id: "G8vbp", title: "Treble with optional 8 below", group: "standard" },
        { id: "G1", title: "French violin", group: "standard" },
        { id: "C1", title: "Soprano", group: "standard" },
        { id: "C2", title: "Mezzo-soprano", group: "standard" },
        { id: "C3", title: "Alto", group: "standard", defaultTile: true },
        { id: "C4", title: "Tenor", group: "standard", defaultTile: true },
        { id: "C4_8VB", title: "Tenor 8 below", group: "standard" },
        { id: "C5", title: "Baritone (C clef)", group: "standard" },
        { id: "C_19C", title: "C clef, H shape (19th century)", group: "standard" },
        { id: "C1_F18C", title: "Soprano (French, 18th century)", group: "standard" },
        { id: "C3_F18C", title: "Alto (French, 18th century)", group: "standard" },
        { id: "C4_F18C", title: "Tenor (French, 18th century)", group: "standard" },
        { id: "C1_F20C", title: "Soprano (French, 20th century)", group: "standard" },
        { id: "C3_F20C", title: "Alto (French, 20th century)", group: "standard" },
        { id: "C4_F20C", title: "Tenor (French, 20th century)", group: "standard" },
        { id: "F", title: "Bass", group: "standard", defaultTile: true },
        { id: "F8va", title: "Bass 8 above", group: "standard", defaultTile: true },
        { id: "F15ma", title: "Bass 15 above", group: "standard" },
        { id: "F8vb", title: "Bass 8 below", group: "standard", defaultTile: true },
        { id: "F15mb", title: "Bass 15 below", group: "standard" },
        { id: "F3", title: "Baritone (F clef)", group: "standard" },
        { id: "F5", title: "Subbass", group: "standard" },
        { id: "F_F18C", title: "F clef (French, 18th century)", group: "standard" },
        { id: "F_19C", title: "F clef (19th century)", group: "standard" },
        { id: "PERC", title: "Percussion", group: "percussion", defaultTile: true },
        { id: "PERC2", title: "Percussion 2", group: "percussion" },
        { id: "TAB", title: "Tablature", group: "tablature", defaultTile: true },
        { id: "TAB4", title: "Tablature (4 strings)", group: "tablature", defaultTile: true },
        { id: "TAB2", title: "Tablature Serif", group: "tablature" },
        { id: "TAB4_SERIF", title: "Tablature Serif (4 strings)", group: "tablature" }
    ]

    component ClefTile: RepriseUi.PaletteTile {
        id: tile
        required property var entry
        property bool selectedTile: false
        property bool extra: false
        metatoolBadge: root.assignedBadges[entry.id] ?? ""
        readonly property string orderKey: entry.id
        required property int index
        readonly property int columns: extra ? otherClefs.columns : primaryGrid.columns
        readonly property int visualIndex: root.visualIndex(extra, index)
        readonly property bool previewSource: orderKey === root.dragOrigin && extra === root.dragFromMore
            && ((extra ? root.extraGap : root.primaryGap) >= 0 || (extra && root.insertingPrimary))
        opacity: previewSource && clefDrag.ghostVisible ? 0 : 1
        z: visualIndex !== index && !previewSource ? 1 : 0
        transform: Translate {
            x: ((tile.visualIndex % tile.columns) - (tile.index % tile.columns)) * root.tileWidth
            y: (Math.floor(tile.visualIndex / tile.columns) - Math.floor(tile.index / tile.columns)) * root.tileHeight
            Behavior on x { NumberAnimation { duration: 150 } }
            Behavior on y { NumberAnimation { duration: 150 } }
        }
        readonly property var appearance: root.appearance(entry.id)
        text: appearance.name || root.tr(entry.title)
        toolTipTitle: text
        accentButton: selectedTile
        minWidth: 0
        margins: 0
        Layout.preferredWidth: 48
        Layout.preferredHeight: 65
        contentItem: Component {
            Item {
                implicitWidth: 45
                implicitHeight: 60
                clip: true
                MuseControls.IconView {
                    anchors.fill: parent
                    icon: root.scoreEdits && typeof root.scoreEdits.stockPaletteIcon === "function"
                          ? root.scoreEdits.stockPaletteIcon("clefs", tile.entry.id, tile.appearance).icon : undefined
                }
            }
        }
        RepriseUi.PaletteReorderDrag {
            id: clefDrag
            grid: tile.extra ? otherClefs : primaryGrid
            repeater: tile.extra ? extraClefCells : primaryClefCells
            originId: tile.orderKey
            viewport: tile.extra ? extrasScroll : scroll
            externalTarget: position => root.crossGridTarget(tile, position)
            localTarget: point => {
                const id = root.slotId(tile.extra, point)
                return id === tile.orderKey ? "" : id
            }
            enabled: tile.enabled && typeof root.paletteSnapshot.revision === "string"
            onDropPreview: destination => root.previewClef(tile.extra, tile.orderKey, destination)
            onMoveRequested: (origin, destination) => Qt.callLater(root.moveClef, tile.extra, origin, destination)
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => tileMenu.show(point.position)
        }
        Keys.onPressed: function(event) {
            if (event.key === Qt.Key_Menu) {
                tileMenu.show(Qt.point(0, tile.height))
                event.accepted = true
            }
        }
        MuseControls.ContextMenuLoader {
            id: tileMenu
            objectName: "clefTileMenu_" + tile.orderKey
            items: root.clefMenu(tile.orderKey, tile.extra)
            onHandleMenuItem: action => Qt.callLater(root.clefMenuAction, action, tile.orderKey, tile.extra)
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
                MuseControls.StyledTextLabel {
                    Layout.fillWidth: true
                    visible: root.measureCount !== 1
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.WordWrap
                    text: root.measureCount > 1
                          ? root.tr("Change the clef on one staff for %1 complete measures. The following clef is preserved.").arg(root.measureCount)
                          : root.tr(root.measureCount === 1 ? "Choose the clef for the selected staff, from the start of its measure."
                                    : "Select at least two complete measures on just one staff.")
                }

                Item {
                    implicitWidth: primaryGrid.implicitWidth
                    implicitHeight: primaryGrid.implicitHeight
                    Layout.alignment: Qt.AlignHCenter
                    Rectangle { anchors.fill: parent; color: ui.theme.textFieldColor }
                    GridLayout {
                        id: primaryGrid
                        anchors.fill: parent
                        columns: Math.min(8, Math.max(1, Math.floor(fields.width / 48)))
                        columnSpacing: 0
                        rowSpacing: 0
                        Repeater {
                            id: primaryClefCells
                            model: root.orderedPrimary
                            delegate: ClefTile {
                                required property var modelData
                                entry: modelData
                                Layout.column: index % primaryGrid.columns
                                Layout.row: Math.floor(index / primaryGrid.columns)
                                objectName: "clef_" + entry.id
                                enabled: root.canSelect(entry)
                                selectedTile: root.choices[root.selected]?.id === entry.id
                                onClicked: {
                                    root.selected = root.choiceIndex(entry.id)
                                    root.status = ""
                                }
                            }
                        }
                        MuseControls.FlatButton {
                            id: moreClefs
                            objectName: "clefMore"
                            transparent: true
                            accentButton: true
                            readonly property int cells: Math.min(2, primaryGrid.columns)
                            readonly property int used: root.orderedPrimary.length
                            readonly property int remainder: used % primaryGrid.columns
                            Layout.column: primaryGrid.columns - cells
                            Layout.row: Math.floor(used / primaryGrid.columns) + (remainder > Layout.column ? 1 : 0)
                            Layout.columnSpan: cells
                            Layout.preferredWidth: cells * 48
                            Layout.preferredHeight: 64
                            text: root.tr("More")
                            onClicked: {
                                if (morePopup.isOpened) {
                                    morePopup.close();
                                } else {
                                    root.readPalette();
                                    root.status = "";
                                    root.extraSelection = -1;
                                    morePopup.open();
                                }
                            }
                            onVisibleChanged: if (!visible && morePopup.isOpened) morePopup.close()

                            MuseControls.StyledPopupView {
                                id: morePopup
                                objectName: "clefMorePopup"
                                parent: moreClefs
                                contentWidth: 386
                                contentHeight: extraContent.implicitHeight
                                ColumnLayout {
                                    id: extraContent
                                    width: morePopup.contentWidth
                                    spacing: 12

                                    RepriseUi.ActionButton {
                                        objectName: "clefExtraAdd"
                                        Layout.fillWidth: true
                                        text: root.tr("Add to grid")
                                        enabled: root.canPinExtra
                                        onClicked: root.useExtra(true)
                                    }

                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: Math.min(260, otherClefs.implicitHeight) + 2
                                        color: ui.theme.backgroundPrimaryColor
                                        border.color: ui.theme.strokeColor
                                        border.width: 1

                                        ScrollView {
                                            id: extrasScroll
                                            anchors.fill: parent
                                            anchors.margins: 1
                                            ScrollBar.vertical: MuseControls.StyledScrollBar {}
                                            contentWidth: availableWidth
                                            contentHeight: otherClefs.implicitHeight
                                            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                            clip: true
                                            GridLayout {
                                                id: otherClefs
                                                width: extrasScroll.availableWidth
                                                columns: Math.max(1, Math.floor(width / 48))
                                                rowSpacing: 0
                                                columnSpacing: 0
                                                Repeater {
                                                    id: extraClefCells
                                                    model: root.orderedExtras
                                                    delegate: ClefTile {
                                                        required property var modelData
                                                        Layout.column: index % otherClefs.columns
                                                        Layout.row: Math.floor(index / otherClefs.columns)
                                                        entry: modelData
                                                        extra: true
                                                        objectName: "extraClef_" + entry.id
                                                        enabled: root.canSelect(entry)
                                                        selectedTile: root.choices[root.extraSelection]?.id === entry.id
                                                        onClicked: root.extraSelection = root.choiceIndex(entry.id)
                                                    }
                                                }
                                            }
                                        }
                                    }
                                    MuseControls.StyledTextLabel {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignHCenter
                                        wrapMode: Text.WordWrap
                                        text: root.tr("Drag clefs to reorder them or move them to the main grid. Drag a main-grid clef onto More to move it here.")
                                    }
                                    MuseControls.StyledTextLabel {
                                        Layout.fillWidth: true
                                        visible: root.status.length > 0
                                        horizontalAlignment: Text.AlignLeft
                                        wrapMode: Text.WordWrap
                                        text: root.tr(root.errors[root.status] || root.errors["failed"])
                                    }
                                    RepriseUi.ActionButton {
                                        objectName: "clefExtraUse"
                                        text: root.tr("Use clef")
                                        Layout.alignment: Qt.AlignRight
                                        enabled: root.canUseExtra
                                        accentButton: true
                                        onClicked: root.useExtra(false)
                                    }
                                }
                            }
                        }
                    }
                }

                MuseControls.StyledTextLabel {
                    Layout.fillWidth: true
                    visible: root.selected >= 0 && !root.primaryClefs.some(clef => clef.id === root.choices[root.selected]?.id)
                    text: root.appearance(root.choices[root.selected]?.id).name || root.tr(root.choices[root.selected]?.title ?? "")
                    font.bold: true
                }

            }
        }

        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            objectName: "clefStatus"
            visible: !morePopup.isOpened && root.status.length > 0
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: root.tr(root.errors[root.status] || root.errors["failed"])
        }

        RowLayout {
            id: footer
            Layout.alignment: Qt.AlignRight
            Layout.minimumHeight: implicitHeight
            RepriseUi.ActionButton { objectName: "clefCancel"; text: root.tr("Cancel"); onClicked: root.finished(false) }
            RepriseUi.ActionButton {
                id: confirmation
                objectName: "clefApply"
                text: "OK"
                Layout.preferredWidth: 88
                accentButton: true
                enabled: root.canSelect(root.choices[root.selected])
                onClicked: root.applyClef(root.selected)
            }
        }
    }
}
