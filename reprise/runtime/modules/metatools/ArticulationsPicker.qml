// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import "policy.js" as Policy
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "../shared-ui/PaletteOrder.js" as PaletteOrder

Item {
    id: root
    required property var scoreEdits
    required property var storage
    property var paletteOrderSnapshot: ({})
    readonly property var assignedBadges: Policy.shortcutsByMark("A", paletteOrderSnapshot.value)
    property string dropSection: ""
    property string dropId: ""
    property string dropOrigin: ""
    property string insertionSection: ""
    property string insertionId: ""
    property bool orderConflict: false
    function readPaletteOrder() {
        paletteOrderSnapshot = typeof storage?.read === "function" ? storage.read() : ({})
    }
    function orderedRows(section, list) {
        return PaletteOrder.mergeOrder(list, paletteOrderSnapshot.value?.pickerTileOrder?.[section], reorderId)
    }
    function moveTile(section, list, origin, destination) {
        const next = PaletteOrder.moveOrder(list, origin, destination, reorderId)
        if (!next) return
        const seen = paletteOrderSnapshot
        if (typeof seen.revision !== "string") return
        const orders = Object.assign({}, seen.value?.pickerTileOrder || ({}), {[section]: next})
        orderConflict = !storage.compareAndSet(seen.revision, Object.assign({}, seen.value, {pickerTileOrder: orders}))
        readPaletteOrder()
    }
    signal finished(bool applied)
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: textFor("Articulations", "Articolazioni")
    readonly property bool range: (scoreEdits?.hasMarkRange() ?? false)
    property var selected: null
    property var favorites: []
    readonly property var collapsed: paletteOrderSnapshot.value?.articulationClosedGroups ?? ({})
    readonly property var hiddenGroups: paletteOrderSnapshot.value?.articulationHiddenGroups ?? ({})
    property var currentMore: null
    readonly property bool grouped: paletteOrderSnapshot.value?.articulationGrouped !== false
    property bool failed: false
    property bool settingsConflict: false
    implicitWidth: 536
    implicitHeight: 420
    property url notationFontSource: "qrc:/fonts/leland/Leland.otf"

    FontLoader { id: notationFont; source: root.notationFontSource }
    readonly property var glyphs: ({
        articAccentAbove: "\uE4A0", articTenutoAbove: "\uE4A4", articStaccatoAbove: "\uE4A2",
        articTenutoStaccatoAbove: "\uE4B2", articAccentStaccatoAbove: "\uE4B0", articTenutoAccentAbove: "\uE4B4",
        articMarcatoAbove: "\uE4AC", articMarcatoStaccatoAbove: "\uE4AE", stringsHarmonic: "\uE614",
        fermataAbove: "\uE4C0", ornamentTurn: "\uE567", ornamentMordent: "\uE56D", ornamentTrill: "\uE566",
        articStaccatissimoAbove: "\uE4A6", ornamentTurnInverted: "\uE568", ornamentShortTrill: "\uE56C",
        normal: "\uEAA9", up: "\uEAAD", down: "\uEAAE"
    })

    readonly property var catalog: [
        ["articulation","articAccentAbove","Accent","Accento",0],
        ["articulation","articTenutoAbove","Tenuto","Tenuto",0],
        ["articulation","articStaccatoAbove","Staccato","Staccato",0],
        ["articulation","articTenutoStaccatoAbove","Tenuto-staccato","Tenuto-staccato",0],
        ["articulation","articAccentStaccatoAbove","Accent-staccato","Accento-staccato",0],
        ["articulation","articTenutoAccentAbove","Accent-tenuto","Accento-tenuto",0],
        ["articulation","articMarcatoAbove","Marcato","Marcato",0],
        ["articulation","articMarcatoStaccatoAbove","Marcato-staccato","Marcato-staccato",0],
        ["articulation","articStaccatissimoAbove","Staccatissimo","Staccatissimo",0],
        ["articulation","stringsHarmonic","Natural harmonic","Armonico naturale",0],
        ["fermata","fermataAbove","Fermata","Corona",5],
        ["fermata","fermataShortAbove","Short fermata","Corona breve",5],
        ["fermata","fermataLongAbove","Long fermata","Corona lunga",5],
        ["fermata","fermataVeryShortAbove","Very short fermata","Corona molto breve",5],
        ["fermata","fermataVeryLongAbove","Very long fermata","Corona molto lunga",5],
        ["ornament","ornamentTurn","Turn","Gruppetto",1],
        ["ornament","ornamentTurnInverted","Inverted turn","Gruppetto rovesciato",1],
        ["ornament","ornamentShortTrill","Short trill","Trillo breve",1],
        ["ornament","ornamentMordent","Mordent","Mordente",1],
        ["ornament","ornamentTrill","Trill","Trillo",1],
        ["fingering","1","Fingering 1","Diteggiatura 1",2],
        ["fingering","2","Fingering 2","Diteggiatura 2",2],
        ["fingering","3","Fingering 3","Diteggiatura 3",2],
        ["fingering","4","Fingering 4","Diteggiatura 4",2],
        ["fingering","5","Fingering 5","Diteggiatura 5",2],
        ["arpeggio","normal","Arpeggio","Arpeggio",3],
        ["arpeggio","up","Up arpeggio","Arpeggio ascendente",3],
        ["arpeggio","down","Down arpeggio","Arpeggio discendente",3],
        ["arpeggio","upStraight","Straight up arpeggio","Arpeggio rettilineo ascendente",3],
        ["arpeggio","downStraight","Straight down arpeggio","Arpeggio rettilineo discendente",3],
        ["tremolo","8","Eighth-note tremolo","Tremolo di croma",6],
        ["tremolo","16","Sixteenth-note tremolo","Tremolo di semicroma",6],
        ["tremolo","32","Thirty-second-note tremolo","Tremolo di biscroma",6],
        ["tremolo","64","Sixty-fourth-note tremolo","Tremolo di semibiscroma",6],
        ["tremolo","128","128th-note tremolo","Tremolo di 1/128",6],
        ["tremolo","256","256th-note tremolo","Tremolo di 1/256",6],
        ["tremolo","buzzRoll","Buzz roll","Rullo pressato",6],
        ...Array.from("pimac", id => ["guitarRightFingering",id,"Right-hand fingering "+id,"Diteggiatura mano destra "+id,7]),
        ...Array.from("012345T", id => ["guitarLeftFingering",id,"Left-hand fingering "+id,"Diteggiatura mano sinistra "+id,7]),
        ...Array.from("1234560789", id => ["stringNumber",id,"String "+id,"Corda "+id,7]),
        ["chordLine","fall","Fall","Fall",4],
        ["chordLine","doit","Doit","Doit",4],
        ["chordLine","plop","Plop","Plop",4],
        ["chordLine","scoop","Scoop","Scoop",4],
        ...["fall","doit","plop","scoop"].map(id => ["chordLine",id+"Straight",id+" (straight)",id+" (dritto)",4]),
        ...["fall","doit","plop","scoop"].map(id => ["chordLine",id+"Wavy",id+" (wavy)",id+" (ondulato)",4]),
        ["articulation","handbellsMartellato","Martellato","Martellato",8],
        ["articulation","handbellsMartellatoLift","Martellato lift","Martellato con sollevamento",8],
        ["articulation","handbellsMalletBellSuspended","Suspended bell with mallet","Campana sospesa con mazzuolo",8],
        ["articulation","handbellsMalletBellOnTable","Bell on table with mallet","Campana sul tavolo con mazzuolo",8],
        ["articulation","handbellsMalletLft","Mallet lift","Mazzuolo con sollevamento",8],
        ["articulation","handbellsPluckLift","Pluck lift","Pizzicato con sollevamento",8],
        ["articulation","handbellsGyro","Gyro","Gyro",8],
        ...["TD","BD","RT","PL","SB","VIB"].map(id => ["articulationText",id,id,id,8]),
        ["articulation","handbellsHandMartellato","Hand martellato","Martellato a mano",8],
        ["articulation","handbellsMutedMartellato","Muted martellato","Martellato smorzato",8]
    ]
    readonly property var groups: [
        [textFor("Articulations","Articolazioni"),0], [textFor("Ornaments","Abbellimenti"),1],
        [textFor("Breaths & caesuras","Respiri & cesure"),5],
        [textFor("Arpeggios & glissandos","Arpeggi & glissando"),3],
        [textFor("Tremolos","Tremoli"),6], [textFor("Guitar","Chitarra"),7],
        [textFor("Fingerings","Diteggiature"),2], [textFor("Handbells","Campane a mano"),8]
    ]

    function textFor(en, it) { return /^it(?:[-_]|$)/i.test(languageTag) ? it : en; }
    function idFor(row) { return row[0] + ":" + row[1]; }
    function groupFor(row) { return row[4] === 4 ? 3 : row[4]; }
    function permitted(row) { return !range || ["articulation", "articulationText", "ornament", "fermata", "fingering", "guitarRightFingering", "guitarLeftFingering", "stringNumber", "arpeggio", "chordLine", "tremolo"].includes(row[0]); }
    function loadFavorites() {
        const stored = storage.read().value || ({})
        const source = stored.articulationPickerFavorites
        const seen = []
        if (source && typeof source === "object" && Number.isInteger(source.length) && source.length <= catalog.length) {
            for (let i=0; i<source.length; ++i) {
                if (typeof source[i] === "string" && !seen.includes(source[i]) && catalog.some(row => idFor(row) === source[i]))
                    seen.push(source[i])
            }
            favorites = seen
        } else {
            favorites = [
                "articulation:articStaccatoAbove", "articulation:articAccentAbove",
                "articulation:articAccentStaccatoAbove", "articulation:articTenutoAbove",
                "articulation:articTenutoStaccatoAbove", "articulation:articTenutoAccentAbove",
                "fermata:fermataAbove", "articulation:articMarcatoAbove", "articulation:articStaccatissimoAbove",
                "ornament:ornamentTrill", "ornament:ornamentTurn", "ornament:ornamentTurnInverted",
                "ornament:ornamentShortTrill", "articulation:stringsHarmonic"
            ]
        }
    }
    function flagFavorite(row = selected) {
        if (!row) return
        const id = idFor(row)
        const next = favorites.includes(id) ? favorites.filter(item => item !== id) : favorites.concat(id)
        const snapshot = storage.read()
        if (!snapshot || snapshot.revision !== favoriteRevision) {
            settingsConflict = true
            refresh()
            return
        }
        const value = Object.assign({}, snapshot.value || ({}), {articulationPickerFavorites: next})
        settingsConflict = !storage.compareAndSet(snapshot.revision, value)
        refresh()
    }
    property string favoriteRevision: ""
    function reorderId(row) { return idFor(row) }
    function refresh() {
        readPaletteOrder()
        favoriteRevision = storage.read().revision || ""
        loadFavorites()
    }
    Component.onCompleted: refresh()

    function favoriteRows() {
        return favorites.map(id => catalog.find(row => idFor(row) === id)).filter(Boolean)
    }
    function rowsFor(group) {
        if (group === -1) return favoriteRows()
        return catalog.filter(row => groupFor(row) === group)
    }
    function primaryCount(group) {
        switch (group) {
        case 0: return 6
        case 1: return 4
        case 3: return 9
        case 5: return 3
        case 7: return rowsFor(group).length - 4
        case 8: return 13
        default: return rowsFor(group).length
        }
    }
    function placementFor(group) {
        const value = paletteOrderSnapshot.value?.articulationTilePlacement
        return PaletteOrder.splitPlacement(rowsFor(group), primaryCount(group), value, reorderId)
    }
    function transferTile(row, toPrimary) { transferTiles(groupFor(row), [idFor(row)], toPrimary); }
    function transferTiles(group, ids, toPrimary, before) {
        const seen = paletteOrderSnapshot
        if (typeof seen.revision !== "string") return
        let patch
        if (group === -1) {
            const source = toPrimary ? catalog.filter(row => !favorites.includes(idFor(row))) : favoriteRows()
            const from = orderedRows("articulation:-1:" + (toPrimary ? "more" : "primary"), source).map(idFor)
            const moving = from.filter(id => ids.includes(id))
            if (!moving.length) return
            const current = orderedRows("articulation:-1:primary", favoriteRows()).map(idFor)
            const next = toPrimary ? PaletteOrder.insertBefore(current, moving, before)
                                   : current.filter(id => !moving.includes(id))
            const orders = Object.assign({}, seen.value?.pickerTileOrder || ({}), {"articulation:-1:primary": next})
            patch = {articulationPickerFavorites: next, pickerTileOrder: orders}
        } else {
            const next = PaletteOrder.transferPlacement(rowsFor(group), primaryCount(group),
                seen.value?.articulationTilePlacement, seen.value?.pickerTileOrder,
                "articulation:" + group, ids, toPrimary, reorderId, before)
            if (!next) return
            patch = {articulationTilePlacement: next.overrides, pickerTileOrder: next.orders}
        }
        orderConflict = !storage.compareAndSet(seen.revision, Object.assign({}, seen.value, patch))
        refresh()
    }
    function isCollapsed(group) { return collapsed[group] ?? (group !== -1); }
    function toggleCollapsed(group) {
        closeMore()
        const next = Object.assign({}, collapsed)
        next[group] = !isCollapsed(group)
        setGroupPreference({articulationClosedGroups: next})
    }
    function setGroupPreference(patch) {
        const seen = paletteOrderSnapshot
        if (typeof seen.revision !== "string") return
        orderConflict = !storage.compareAndSet(seen.revision, Object.assign({}, seen.value, patch))
        refresh()
    }
    function toggleGroup(group) {
        closeMore()
        const next = Object.assign({}, hiddenGroups)
        if (next[group] === true) delete next[group]
        else next[group] = true
        setGroupPreference({articulationHiddenGroups: next})
    }
    function closeMore() {
        if (currentMore && currentMore.isOpened) currentMore.close()
    }

    component ArticulationTile: RepriseUi.PaletteTile {
        id: cell
        required property var row
        metatoolBadge: root.assignedBadges[root.idFor(row)] ?? ""
        property bool inFavorites: false
        property bool extra: false
        property bool collected: false
        signal collectRequested(string id)
        readonly property string orderKey: root.reorderId(row)
        property Item reorderGrid: null
        property Item reorderViewport: null
        property var reorderRepeater: null
        property string reorderSection: ""
        property var reorderRows: []
        readonly property string transferTarget: "@transfer"
        property Item moreControl: null
        property Item primaryTray: null
        property var primaryRepeater: null
        property string primarySection: ""
        readonly property bool inserting: reorderSection !== "" && root.insertionSection === reorderSection
        opacity: articulationDrag.ghostVisible && (shift.sourceHidden || (extra && root.dropSection === reorderSection
            && root.insertionSection !== "" && root.dropOrigin === orderKey)) ? 0 : 1
        z: shift.shifted ? 1 : 0
        transform: RepriseUi.PalettePreviewShift {
            id: shift
            index: cell.reorderRows.findIndex(row => root.reorderId(row) === cell.orderKey)
            columns: cell.reorderGrid?.columns ?? 1
            cellWidth: cell.width
            cellHeight: cell.height
            origin: root.dropSection === cell.reorderSection
                ? cell.reorderRows.findIndex(row => root.reorderId(row) === root.dropOrigin) : -1
            destination: {
                if (cell.inserting) {
                    const pos = cell.reorderRows.findIndex(row => root.reorderId(row) === root.insertionId)
                    return pos < 0 ? cell.reorderRows.length : pos
                }
                return root.dropSection === cell.reorderSection
                    ? cell.reorderRows.findIndex(row => root.reorderId(row) === root.dropId) : -1
            }
            insert: cell.inserting
        }
        property Item popupTray: null
        property int reorderGroup: -2
        function externalDropTarget(position) {
            const point = mapToGlobal(mapFromItem(null, position.x, position.y))
            const inside = item => item && item.visible && item.contains(item.mapFromGlobal(point))
            if (extra && reorderGroup !== -2 && !inside(popupTray)
                && inside(scroll) && inside(primaryTray))
                return transferTarget + ":" + PaletteOrder.slotAt(primaryTray, primaryRepeater, point)
            if (!extra && inside(scroll) && inside(moreControl)) return transferTarget
            return ""
        }

        RepriseUi.PaletteReorderDrag {
            id: articulationDrag
            grid: cell.reorderGrid
            repeater: cell.reorderRepeater
            viewport: cell.reorderViewport
            originId: cell.orderKey
            enabled: cell.enabled && !!cell.reorderGrid && !!cell.reorderRepeater
                     && typeof root.paletteOrderSnapshot.revision === "string"
            externalTarget: position => cell.externalDropTarget(position)
            onDropPreview: destination => {
                root.dropSection = destination ? cell.reorderSection : ""
                root.dropId = destination
                root.dropOrigin = destination ? cell.orderKey : ""
                const insertion = cell.extra && destination.startsWith(cell.transferTarget + ":")
                root.insertionSection = insertion ? cell.primarySection : ""
                root.insertionId = insertion ? destination.slice(cell.transferTarget.length + 1) : ""
            }
            onMoveRequested: (origin, destination) => {
                if (destination === cell.transferTarget || destination.startsWith(cell.transferTarget + ":"))
                    Qt.callLater(root.transferTiles, cell.reorderGroup, [origin], cell.extra,
                                 destination.slice(cell.transferTarget.length + 1))
                else
                    Qt.callLater(root.moveTile, cell.reorderSection, cell.reorderRows, origin, destination)
            }
        }
        readonly property string title: root.textFor(row[2], row[3])
        readonly property var stockRequest: {
            switch (row[0]) {
            case "articulation": return [row[4] === 8 ? "handbells" : "articulations", row[1]]
            case "articulationText": return ["handbells", "text:" + row[1]]
            case "ornament": return ["ornaments", row[1]]
            case "fermata": return ["breaths-fermatas", row[1]]
            case "fingering": return ["fingerings", row[1]]
            case "guitarRightFingering": case "guitarLeftFingering": case "stringNumber": return ["guitar", row[0] + ":" + row[1]]
            case "tremolo": return ["tremolos", row[1]]
            case "arpeggio": return ["arpeggios-glissandos", "arpeggio:" + row[1]]
            case "chordLine": return ["arpeggios-glissandos", "chord-line:" + row[1]]
            default: return []
            }
        }
        readonly property var stockIcon: stockRequest.length && typeof root.scoreEdits?.stockPaletteIcon === "function"
                                         ? root.scoreEdits.stockPaletteIcon(stockRequest[0], stockRequest[1], ({})).icon
                                         : undefined
        readonly property string musical: notationFont.status === FontLoader.Ready ? (root.glyphs[row[1]] || "") : ""
        objectName: (extra ? "articulationExtra_" : inFavorites ? "articulationTile_" : "articulationGroupTile_") + root.idFor(row)
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.minimumWidth: 0
        subtleGrid: true
        Layout.preferredHeight: 38
        margins: 0
        backgroundRadius: 0
        drawFocusBorderInsideRect: true
        enabled: root.permitted(row)
        text: title
        toolTipTitle: title
        accentButton: extra ? collected : root.selected !== null && root.idFor(root.selected) === root.idFor(row)
        contentItem: Item {
            width: Math.max(1, cell.width - 4)
            height: cell.height
            clip: true
            MuseControls.IconView {
                anchors.fill: parent
                anchors.margins: 2
                visible: cell.stockIcon !== undefined
                icon: cell.stockIcon
            }
            MuseControls.StyledTextLabel {
                objectName: "articulationGlyph"
                anchors.fill: parent
                visible: cell.stockIcon === undefined
                text: cell.musical || (cell.row[0] === "fingering" ? cell.row[1] : cell.title)
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                font.family: cell.musical ? notationFont.name : cell.textFont.family
                font.pixelSize: cell.musical ? 32 : cell.row[0] === "fingering" ? 22 : 12
            }
        }
        MuseControls.ContextMenuLoader {
            id: tileMenu
            objectName: (cell.extra ? "moreTileMenu_" : "paletteTileMenu_") + cell.orderKey
            items: {
                const commands = []
                const favorite = root.favorites.includes(cell.orderKey)
                commands.push({id: "favorite", icon: favorite ? IconCode.MINUS : IconCode.PLUS,
                               title: favorite ? root.textFor("Remove from Favorites", "Rimuovi dai preferiti")
                                               : root.textFor("Add to Favorites", "Aggiungi ai preferiti")})
                if (cell.reorderGroup >= 0)
                    commands.push({id: "transfer", icon: cell.extra ? IconCode.PLUS : IconCode.MINUS, title: cell.extra
                        ? root.textFor("Move to main grid", "Sposta nella griglia principale")
                        : root.textFor("Move to More", "Sposta in Altro")})
                return commands
            }
            onHandleMenuItem: action => {
                if (action === "favorite") {
                    Qt.callLater(root.flagFavorite, cell.row)
                    return
                }
                if (action === "transfer") {
                    Qt.callLater(root.transferTiles, cell.reorderGroup, [cell.orderKey], cell.extra)
                    return
                }
            }
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => tileMenu.show(point.position)
        }
        Keys.onPressed: function(event) {
            if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                tileMenu.show(Qt.point(0, cell.height))
                event.accepted = true
            }
        }
        onClicked: {
            root.selected = row
            root.failed = false
            if (extra) collectRequested(root.idFor(row))
        }
    }

    component ArticulationSection: ColumnLayout {
        id: section
        required property int group
        required property string title
        readonly property bool expanded: !root.isCollapsed(group)
        readonly property string primarySection: "articulation:" + group + ":primary"
        readonly property string extraSection: "articulation:" + group + ":more"
        readonly property var visiblePrimary: root.orderedRows(primarySection, primaryRows)
        readonly property var visibleExtra: root.orderedRows(extraSection, extraRows)
        readonly property var placement: group < 0 ? null : root.placementFor(group)
        readonly property var primaryRows: group < 0 ? root.favoriteRows() : placement.primary
        readonly property var extraRows: group === -1 ? root.catalog.filter(row => !root.favorites.includes(root.idFor(row)))
                                                       : placement.extra
        Layout.fillWidth: true
        spacing: 0

        RepriseUi.ActionButton {
            id: sectionHeader
            objectName: "articulationSection_" + section.group
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(34, ui.theme.defaultButtonSize)
            transparent: true
            text: section.title
            margins: 0
            contentItem: MuseControls.StyledTextLabel {
                width: sectionHeader.width
                height: sectionHeader.height
                leftPadding: 6
                horizontalAlignment: Text.AlignLeft
                text: (section.expanded ? "\u25be  " : "\u25b8  ") + section.title
                font.bold: true
            }
            onClicked: root.toggleCollapsed(section.group)
        }

        Item {
            id: paletteFold
            property real openHeight: section.expanded ? paletteGrid.implicitHeight : 0
            Layout.fillWidth: true
            Layout.minimumHeight: 0
            Layout.preferredHeight: openHeight
            enabled: section.expanded
            visible: openHeight > 0
            clip: true
            Behavior on openHeight {
                NumberAnimation { duration: 135; easing.type: Easing.InOutQuad }
            }
            Rectangle { anchors.fill: parent; color: ui.theme.textFieldColor }
            GridLayout {
                id: paletteGrid
                width: parent.width
            columns: 6
            columnSpacing: 0
            rowSpacing: 0
            Repeater {
                id: primaryCells
                objectName: "articulationPrimaryTiles_" + section.group
                // Build tiles only for this open group. Keep them during the
                // closing animation so it never collapses an empty frame.
                model: root.hiddenGroups[section.group] !== true && (section.expanded || paletteFold.openHeight > 0)
                       ? section.visiblePrimary : []
                ArticulationTile {
                    required property var modelData
                    row: modelData
                    inFavorites: section.group === -1
                    reorderGrid: paletteGrid
                    reorderViewport: scroll
                    reorderRepeater: primaryCells
                    reorderSection: section.primarySection
                    reorderRows: section.visiblePrimary
                    moreControl: more
                    reorderGroup: section.group
                }
            }
            MuseControls.FlatButton {
                id: more
                Layout.column: 5
                Layout.row: Math.floor(section.visiblePrimary.length / 6)
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 38
                minWidth: 0
                margins: 2
                transparent: root.dropSection !== section.primarySection || root.dropId !== "@transfer"
                accentButton: true
                objectName: section.group === -1 ? "articulationMore" : "articulationMore_" + section.group
                text: root.textFor("More", "Altro")
                enabled: true
                onClicked: {
                    if (popup.isOpened) {
                        popup.close()
                    } else {
                        root.closeMore()
                        root.currentMore = popup
                        const y = more.mapToItem(root, 0, 0).y
                        const below = root.height - y - more.height
                        const requiredHeight = Math.min(228, Math.ceil(section.visibleExtra.length / 6) * 38) + 85
                        popup.showAbove = below < requiredHeight && y > below
                        popup.gridBudget = Math.max(76, (popup.showAbove ? y : below) - 78)
                        popup.open()
                    }
                }
                MuseControls.StyledPopupView {
                    id: popup
                    objectName: "articulationMorePopup_" + section.group
                    parent: more
                    anchorItem: root
                    x: -more.x - 12
                    contentWidth: Math.max(151, section.width - 24)
                    property bool showAbove: false
                    property real gridBudget: 228
                    placementPolicies: showAbove ? MuseControls.PopupView.PreferAbove : MuseControls.PopupView.PreferBelow
                    contentHeight: extraContent.implicitHeight
                    property var marked: []
                    onClosed: {
                        marked = []
                        if (root.currentMore === popup) root.currentMore = null
                    }
                    ColumnLayout {
                        id: extraContent
                        width: popup.contentWidth
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: section.title
                            font.bold: true
                        }
                        MuseControls.FlatButton {
                            Layout.fillWidth: true
                            objectName: "articulationAddMore_" + section.group
                            text: root.textFor("Add to ", "Aggiungi a ") + section.title
                            enabled: popup.marked.length > 0
                            onClicked: {
                                root.transferTiles(section.group, popup.marked, true)
                                popup.marked = []
                            }
                        }
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.WordWrap
                            text: root.textFor("Drag symbols between this panel and the main grid to move them.", "Trascina i simboli tra questo pannello e la griglia principale per spostarli.")
                        }
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            visible: section.visibleExtra.length === 0
                            text: root.textFor("No additional tools", "Nessuno strumento aggiuntivo")
                        }
                        Flickable {
                            id: moreScroll
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(228, popup.gridBudget, moreGrid.implicitHeight)
                            visible: section.visibleExtra.length > 0
                            clip: true
                            contentWidth: width
                            contentHeight: moreGrid.implicitHeight
                            boundsBehavior: Flickable.StopAtBounds
                            flickableDirection: Flickable.VerticalFlick
                            acceptedButtons: Qt.NoButton
                            ScrollBar.vertical: MuseControls.StyledScrollBar {
                                id: moreBar
                                policy: ScrollBar.AlwaysOn
                            }
                        GridLayout {
                            id: moreGrid
                            width: Math.max(0, moreScroll.width - (moreBar.isScrollbarNeeded ? moreBar.width : 0))
                            columns: 6
                            columnSpacing: 0
                            rowSpacing: 0
                            Repeater {
                                id: extraCells
                                model: popup.isOpened ? section.visibleExtra : []
                                ArticulationTile {
                                    required property var modelData
                                    row: modelData
                                    extra: true
                                    collected: popup.marked.includes(orderKey)
                                    onCollectRequested: id => {
                                        popup.marked = collected ? popup.marked.filter(key => key !== id) : popup.marked.concat(id)
                                    }
                                    reorderGrid: moreGrid
                                    reorderViewport: moreScroll
                                    reorderRepeater: extraCells
                                    reorderSection: section.extraSection
                                    reorderRows: section.visibleExtra
                                    primaryTray: paletteGrid
                                    primaryRepeater: primaryCells
                                    primarySection: section.primarySection
                                    popupTray: extraContent
                                    reorderGroup: section.group
                                }
                            }
                            Repeater {
                                model: popup.isOpened && section.visibleExtra.length > 0
                                       ? (6 - section.visibleExtra.length % 6) % 6 : 0
                                Item { Layout.fillWidth: true; Layout.preferredWidth: 1 }
                            }
                        }
                        }
                    }
                }
            }
        }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.italic: true
            visible: root.range
            text: root.range
                ? root.textFor("Choose a mark to apply to the selected notes and chords.",
                               "Scegli un segno da applicare alle note e agli accordi selezionati.")
                : root.textFor("Choose a mark to apply to the selected note.", "Scegli un segno da applicare alla nota selezionata.")
        }
        Flickable {
            id: scroll
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            contentWidth: width
            acceptedButtons: Qt.NoButton
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            contentHeight: panel.implicitHeight
            ScrollBar.vertical: MuseControls.StyledScrollBar {
                id: panelBar
                objectName: "articulationScrollbar"
                policy: ScrollBar.AlwaysOn
            }
            clip: true
            ColumnLayout {
                id: panel
                width: Math.max(0, scroll.width - (panelBar.isScrollbarNeeded ? panelBar.width : 0))
                spacing: 5
                ArticulationSection {
                    group: -1
                    title: root.textFor("Favorites", "Preferiti")
                    visible: root.hiddenGroups[-1] !== true
                }
                Repeater {
                    model: root.grouped ? root.groups : []
                    ArticulationSection {
                        required property var modelData
                        group: modelData[1]
                        title: modelData[0]
                        visible: root.hiddenGroups[group] !== true
                    }
                }
                GridLayout {
                    id: ungroupedGrid
                    readonly property string section: "articulation:ungrouped"
                    readonly property var rows: root.orderedRows(section, root.catalog)
                    visible: !root.grouped
                    Layout.fillWidth: true
                    columns: 6
                    columnSpacing: 0
                    rowSpacing: 0
                    Repeater {
                        id: ungroupedCells
                        model: root.grouped ? [] : ungroupedGrid.rows
                        ArticulationTile {
                            required property var modelData
                            row: modelData
                            reorderGrid: ungroupedGrid
                            reorderViewport: scroll
                            reorderRepeater: ungroupedCells
                            reorderSection: ungroupedGrid.section
                            reorderRows: ungroupedGrid.rows
                        }
                    }
                }
            }
        }
        Connections {
            target: scroll
            ignoreUnknownSignals: true
            function onMovementStarted() { root.closeMore() }
        }
        MuseControls.StyledTextLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            visible: root.failed || root.settingsConflict || root.orderConflict
            text: root.failed ? root.textFor("The mark could not be applied to this selection.", "Impossibile applicare il segno alla selezione.")
                              : root.textFor("Preferences changed in another window. Try again.", "I preferiti sono cambiati in un’altra finestra. Riprova.")
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.minimumHeight: implicitHeight
            RepriseUi.ActionButton {
                id: groupsButton
                objectName: "articulationShowGroups"
                accentButton: groupPopup.isOpened
                text: root.textFor("Show groups", "Mostra gruppi")
                onClicked: {
                    root.closeMore()
                    if (groupPopup.isOpened) groupPopup.close()
                    else groupPopup.open()
                }
                MuseControls.StyledPopupView {
                    id: groupPopup
                    objectName: "articulationGroupsPopup"
                    parent: groupsButton
                    anchorItem: root
                    x: 0
                    placementPolicies: MuseControls.PopupView.PreferAbove
                    contentWidth: 245
                    contentHeight: Math.min(groupChecks.implicitHeight, Math.max(110, root.height - groupsButton.height - 24))
                    Flickable {
                        width: groupPopup.contentWidth
                        height: groupPopup.contentHeight
                        contentWidth: width
                        contentHeight: groupChecks.implicitHeight
                        clip: true
                        boundsBehavior: Flickable.StopAtBounds
                        flickableDirection: Flickable.VerticalFlick
                        acceptedButtons: Qt.NoButton
                        ScrollBar.vertical: MuseControls.StyledScrollBar {
                            id: groupsBar
                            policy: ScrollBar.AlwaysOn
                        }
                    ColumnLayout {
                        id: groupChecks
                        width: Math.max(1, parent.width - (groupsBar.isScrollbarNeeded ? groupsBar.width : 0))
                        spacing: 3
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            Layout.bottomMargin: 5
                            horizontalAlignment: Text.AlignLeft
                            font: ui.theme.bodyBoldFont
                            text: root.textFor("Visible groups", "Gruppi visibili")
                        }
                        RepriseUi.CheckToggle {
                            Layout.fillWidth: true
                            Layout.minimumHeight: 34
                            text: root.textFor("Group by category", "Raggruppa per categoria")
                            checked: root.grouped
                            onClicked: root.setGroupPreference({articulationGrouped: !root.grouped})
                        }
                        Repeater {
                            model: [[root.textFor("Favorites", "Preferiti"), -1]].concat(root.groups)
                            RepriseUi.CheckToggle {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.minimumHeight: 34
                                objectName: "articulationGroupVisible_" + modelData[1]
                                text: modelData[0]
                                enabled: modelData[1] === -1 || root.grouped
                                checked: root.hiddenGroups[modelData[1]] !== true
                                onClicked: root.toggleGroup(modelData[1])
                            }
                        }
                    }
                }
            }
            }
            Item { Layout.fillWidth: true }
            RepriseUi.ActionButton { text: root.textFor("Cancel", "Annulla"); onClicked: root.finished(false) }
            RepriseUi.ActionButton {
                objectName: "articulationApply"
                text: "OK"
                accentButton: true
                enabled: root.selected !== null && root.permitted(root.selected) && (root.scoreEdits?.canApplySelectedMark() ?? false)
                onClicked: {
                    if (root.scoreEdits?.applySelectedMark(root.selected[0], root.selected[1])) root.finished(true)
                    else root.failed = true
                }
            }
        }
    }
}
