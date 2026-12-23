// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "../shared-ui/PaletteOrder.js" as PaletteOrder
import "policy.js" as Policy
import "strings.js" as Localize

Item {
    id: root
    required property var scoreEdits
    required property var storage
    property var paletteOrderSnapshot: ({})
    readonly property var assignedBadges: Policy.shortcutsByMark("E", paletteOrderSnapshot.value)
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
    property var strings: ({})
    property string languageTag: Qt.locale().name
    readonly property string bundleDialogTitle: textFor("Expressions")
    property string chosen: ""
    property string chosenKind: ""
    property string chosenId: ""
    property var tempoState: ({})
    property string initialBpmDraft: ""
    readonly property var tempoChoices: Policy.legacyTempoChoices()
    property int tempoIndex: 0
    // Existing profiles start expanded; subsequent folds are saved per group.
    readonly property var collapsed: paletteOrderSnapshot.value?.expressionClosedGroups ?? ({})
    readonly property var hiddenGroups: paletteOrderSnapshot.value?.expressionHiddenGroups ?? ({})
    property var activePopup: null
    readonly property var dynamics: Policy.legacyDynamics().map(code => ({code}))
    readonly property var moreDynamics: ["pppppp", "ppppp", "pppp", "ppp", "fff", "ffff", "fffff", "ffffff",
                                          "pf", "sf", "sff", "sfff", "sfffz", "sfpp", "rfz", "rf", "fz"].map(code => ({code}))
    readonly property bool italian: /^it(?:[-_]|$)/i.test(languageTag)
    readonly property var techniques: [
        technique("legato", "legato", "legato", "legato"),
        technique("pizzicato", "pizzicato", "pizz.", "pizz."),
        technique("arco", "natural", "arco", "arco"),
        technique("tremolo", "tremolo", "tremolo", "tremolo"),
        technique("mute", "mute", "mute", "sordina"),
        technique("open", "open", "open", "aperta"),
        technique("harmonics", "harmonics", "harmonics", "armonici"),
        technique("normal", "natural", "normal", "normale")
    ]
    readonly property var extraTechniques: [
        technique("distortion", "distortion", "distort", "distorsione"),
        technique("overdrive", "overdrive", "overdrive", "sovramodulazione"),
        technique("jazz_tone", "jazz_tone", "jazz tone", "tono jazzistico")
    ]
    readonly property var rhythmPresets: [
        {key: "swing", kind: "swing", code: "eighth", caption: "Swing"},
        {key: "straight", kind: "swing", code: "straight", caption: italian ? "Regolare" : "Straight"}
    ]
    readonly property var directions: techniques.concat(Policy.legacyExpressionTexts().map(code => ({code})))
    function technique(key, code, en, it) {
        return {key, kind: "playingTechnique", code, caption: italian ? it : en}
    }
    readonly property var tempi: tempoChoices.map((choice, index) => ({choice, index}))
    // These are written indications only: never synthesize tempo playback.
    readonly property var agogics: Policy.agogicTexts().map(code => ({key: "agogic:" + code, code, noLine: true}))
    readonly property var groups: [
        {key: "dynamic", title: textFor("Dynamics"), primary: dynamics, extras: moreDynamics},
        {key: "expressionText", title: textFor("Text indications"), primary: directions, extras: extraTechniques},
        {key: "tempo", title: textFor("Tempo"), primary: tempi.concat(agogics), extras: rhythmPresets}
    ]
    readonly property var tempoChoice: tempoChoices[tempoIndex]
    property url notationFontSource: "qrc:/fonts/leland/Leland.otf"
    readonly property bool tempoRequested: Boolean(tempoState.selected) || chosenKind === "tempo"
    readonly property bool relativeTempo: !tempoState.selected && tempoChoice.right.length > 0
    readonly property bool restoresTempo: !tempoState.selected && Boolean(tempoChoice.restore)
    readonly property bool needsBpm: !relativeTempo && !restoresTempo
    readonly property var tempoLimits: tempoState.selected ? tempoState : (scoreEdits?.tempoBpmLimits(tempoChoice.beat) ?? ({}))
    readonly property string bpmDraft: bpm.currentText.trim()
    readonly property real enteredBpm: Number(bpmDraft.replace(",", "."))
    readonly property bool validBpm: /^\d+(?:[.,]\d)?$/.test(bpmDraft)
                                      && enteredBpm >= tempoLimits.minimum && enteredBpm <= tempoLimits.maximum
    function reorderId(entry) { return entry.key ?? entry.code ?? String(entry.index) }
    function entriesFor(group) { return group.primary.concat(group.extras) }
    function overridesFor(group) { return group.key === "tempo" ? undefined : paletteOrderSnapshot.value?.expressionTilePlacement?.[group.key] }
    function transferTiles(group, ids, toPrimary, before) {
        if (group.key === "tempo") return
        const seen = paletteOrderSnapshot
        if (typeof seen.revision !== "string") return
        const next = PaletteOrder.transferPlacement(entriesFor(group), group.primary.length, overridesFor(group),
            seen.value?.pickerTileOrder, "expression:" + group.key, ids, toPrimary, reorderId, before)
        if (!next) return
        const placement = Object.assign({}, seen.value?.expressionTilePlacement || ({}), {[group.key]: next.overrides})
        orderConflict = !storage.compareAndSet(seen.revision, Object.assign({}, seen.value, {
            expressionTilePlacement: placement, pickerTileOrder: next.orders
        }))
        readPaletteOrder()
    }
    Component.onCompleted: {
        readPaletteOrder()
        tempoState = scoreEdits?.selectedTempoInfo() ?? ({})
        if (tempoState.editable) {
            bpm.currentText = String(Math.round(tempoState.bpm * 10) / 10)
            initialBpmDraft = bpm.currentText
        }
    }
    property bool failed: false
    readonly property bool targetAvailable: scoreEdits?.canApplySelectedMark() ?? false
    signal finished(bool applied)

    implicitWidth: 536
    implicitHeight: tempoState.selected ? 220 : 420

    FontLoader { id: notationFont; source: root.notationFontSource }
    function textFor(text) { return Localize.tr(languageTag, text, strings) }
    function dynamicGlyph(text) {
        const glyphs = {p:"\uE520", m:"\uE521", f:"\uE522", r:"\uE523", s:"\uE524", z:"\uE525"}
        return [...text].map(letter => glyphs[letter] || letter).join("")
    }

    function selectTempo(index) {
        tempoIndex = index
        bpm.currentText = tempoChoice.right.length ? "" : String(tempoChoice.bpm)
        chosenKind = "tempo"
        failed = false
        Qt.callLater(revealBpm)
    }
    component TempoNote: Canvas {
        id: note
        required property string beat
        required property color ink
        width: beat.startsWith("dotted-") ? 21 : 16
        height: 23
        onBeatChanged: requestPaint()
        onInkChanged: requestPaint()
        onPaint: {
            const c = getContext("2d");
            c.reset();
            c.fillStyle = note.ink;
            c.strokeStyle = note.ink;
            c.lineWidth = 1.15;
            // Keep the note's actual ink inside the tile. The line metrics of
            // SMuFL metronome glyphs are much taller than this compact cell.
            const base = note.beat.replace("dotted-", "");
            c.beginPath();
            c.moveTo(1.5, 18.5);
            c.bezierCurveTo(2.2, 15.6, 8.6, 14.5, 9.5, 17.1);
            c.bezierCurveTo(10.3, 19.6, 3.1, 21.8, 1.5, 18.5);
            if (base === "half") c.stroke();
            else c.fill();
            c.beginPath();
            c.moveTo(9.4, 17.5);
            c.lineTo(9.4, 3.5);
            if (base === "eighth") c.quadraticCurveTo(16.4, 9, 14.5, 15);
            c.stroke();
            if (note.beat.startsWith("dotted-")) {
                c.beginPath(); c.arc(17.5, 17.2, 1.1, 0, Math.PI * 2); c.fill();
            }
        }
    }
    function toggleGroup(key) {
        closeMore()
        const next = Object.assign({}, collapsed)
        next[key] = !next[key]
        const seen = paletteOrderSnapshot
        if (typeof seen.revision !== "string") return
        orderConflict = !storage.compareAndSet(seen.revision, Object.assign({}, seen.value, {expressionClosedGroups: next}))
        readPaletteOrder()
    }
    function closeMore() {
        if (activePopup?.isOpened) activePopup.close()
    }
    function toggleGroupVisibility(key) {
        const seen = paletteOrderSnapshot
        if (typeof seen.revision !== "string") return
        const next = Object.assign({}, hiddenGroups)
        if (next[key] === true) delete next[key]
        else next[key] = true
        orderConflict = !storage.compareAndSet(seen.revision, Object.assign({}, seen.value, {expressionHiddenGroups: next}))
        readPaletteOrder()
    }

    component ExpressionTile: RepriseUi.PaletteTile {
        id: tile
        required property string kind
        required property var entry
        property bool inMore: false
        required property var groupData
        property bool collected: false
        signal collectRequested(string id)
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.minimumWidth: 0
        subtleGrid: true
        Layout.preferredHeight: 38
        margins: 0
        backgroundRadius: 0
        drawFocusBorderInsideRect: true
        enabled: root.targetAvailable
        metatoolBadge: root.assignedBadges["dynamic:" + entry.code] ?? ""
        readonly property string effectiveKind: entry.noLine ? "expressionText" : (entry.kind ?? kind)
        readonly property string identity: entry.key ?? entry.code ?? String(entry.index)
        readonly property string orderKey: root.reorderId(entry)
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
        opacity: expressionDrag.ghostVisible && (shift.sourceHidden || (inMore && root.dropSection === reorderSection
            && root.insertionSection !== "" && root.dropOrigin === orderKey)) ? 0 : 1
        z: shift.shifted ? 1 : 0
        transform: RepriseUi.PalettePreviewShift {
            id: shift
            index: tile.reorderRows.findIndex(row => root.reorderId(row) === tile.orderKey)
            columns: tile.reorderGrid?.columns ?? 1
            cellWidth: tile.width
            cellHeight: tile.height
            origin: root.dropSection === tile.reorderSection
                ? tile.reorderRows.findIndex(row => root.reorderId(row) === root.dropOrigin) : -1
            destination: {
                if (tile.inserting) {
                    const pos = tile.reorderRows.findIndex(row => root.reorderId(row) === root.insertionId)
                    return pos < 0 ? tile.reorderRows.length : pos
                }
                return root.dropSection === tile.reorderSection
                    ? tile.reorderRows.findIndex(row => root.reorderId(row) === root.dropId) : -1
            }
            insert: tile.inserting
        }
        property Item popupTray: null

        function externalDropTarget(position) {
            const point = mapToGlobal(mapFromItem(null, position.x, position.y))
            const inside = item => item && item.visible && item.contains(item.mapFromGlobal(point))
            if (inMore && groupData && !inside(popupTray)
                && inside(scroll) && inside(primaryTray))
                return transferTarget + ":" + PaletteOrder.slotAt(primaryTray, primaryRepeater, point)
            if (!inMore && inside(scroll) && inside(moreControl)) return transferTarget
            return ""
        }

        RepriseUi.PaletteReorderDrag {
            id: expressionDrag
            grid: tile.reorderGrid
            repeater: tile.reorderRepeater
            viewport: tile.reorderViewport
            originId: tile.orderKey
            enabled: tile.enabled && !!tile.reorderGrid && !!tile.reorderRepeater
                     && typeof root.paletteOrderSnapshot.revision === "string"
            externalTarget: position => tile.externalDropTarget(position)
            onDropPreview: destination => {
                root.dropSection = destination ? tile.reorderSection : ""
                root.dropId = destination
                root.dropOrigin = destination ? tile.orderKey : ""
                const insertion = tile.inMore && destination.startsWith(tile.transferTarget + ":")
                root.insertionSection = insertion ? tile.primarySection : ""
                root.insertionId = insertion ? destination.slice(tile.transferTarget.length + 1) : ""
            }
            onMoveRequested: (origin, destination) => {
                if (destination === tile.transferTarget || destination.startsWith(tile.transferTarget + ":"))
                    Qt.callLater(root.transferTiles, tile.groupData, [origin], tile.inMore,
                                 destination.slice(tile.transferTarget.length + 1))
                else
                    Qt.callLater(root.moveTile, tile.reorderSection, tile.reorderRows, origin, destination)
            }
        }
        text: entry.caption ?? (entry.choice ? root.textFor(entry.choice.label) : entry.code)
        toolTipTitle: text
        objectName: entry.noLine ? "expressionAgogic_" + entry.code : entry.kind ? "expressionPlayback_" + identity
                    : kind === "tempo" ? "expressionTempo_" + entry.index
                    : (kind === "dynamic" ? "dynamic_" : "expression_") + identity
        accentButton: inMore ? collected : effectiveKind === root.chosenKind
                      && (effectiveKind === "tempo" ? root.tempoIndex === entry.index : root.chosenId === identity)
        contentItem: Item {
            id: notation
            objectName: "expressionNotation"
            width: Math.max(1, tile.width - 4)
            height: tile.height
            clip: true
            readonly property var choice: tile.entry.choice
            readonly property bool symbolic: !!choice?.beat
            readonly property bool smufl: tile.kind === "dynamic" && notationFont.status === FontLoader.Ready
            Row {
                objectName: "tempoNotationRow"
                anchors.centerIn: parent
                spacing: 3
                visible: notation.symbolic
                TempoNote { beat: notation.choice?.beat ?? ""; ink: inscription.color }
                MuseControls.StyledTextLabel {
                    height: 23
                    text: !notation.choice ? "" : notation.choice.right.length ? "=" : "= " + notation.choice.bpm
                    font.family: "Times New Roman"
                    font.bold: true
                    font.pixelSize: 15
                }
                TempoNote {
                    visible: !!notation.choice?.right
                    beat: notation.choice?.right ?? ""
                    ink: inscription.color
                }
            }
            readonly property var stockIcon: notation.smufl && root.scoreEdits && typeof root.scoreEdits.stockPaletteIcon === "function"
                                             ? root.scoreEdits.stockPaletteIcon("dynamics", tile.entry.code, ({})).icon : undefined
            MuseControls.IconView {
                anchors.fill: parent
                anchors.margins: 2
                visible: parent.stockIcon !== undefined
                icon: parent.stockIcon
            }
            MuseControls.StyledTextLabel {
                id: inscription
                objectName: "expressionGlyph"
                visible: !notation.symbolic && notation.stockIcon === undefined
                anchors.fill: parent
                text: notation.smufl ? root.dynamicGlyph(tile.entry.code) : tile.text
                font.family: notation.smufl ? notationFont.name : "Times New Roman"
                font.bold: tile.kind === "tempo"
                font.italic: !notation.smufl && tile.effectiveKind === "expressionText" && tile.kind !== "tempo"
                font.pixelSize: notation.smufl ? Math.round(Math.min(27, Math.max(13, (width - 1) / Math.max(1, text.length) * 1.6))) : 12
                elide: Text.ElideRight
            }
        }
        MuseControls.ContextMenuLoader {
            id: tileMenu
            objectName: (tile.inMore ? "moreTileMenu_" : "paletteTileMenu_") + tile.orderKey
            items: tile.groupData.key === "tempo" ? [] : [{id: "transfer", icon: tile.inMore ? IconCode.PLUS : IconCode.MINUS, title: tile.inMore
                ? (root.italian ? "Sposta nella griglia principale" : "Move to main grid")
                : (root.italian ? "Sposta in Altro" : "Move to More")}]
            onHandleMenuItem: action => {
                if (action === "transfer") {
                    Qt.callLater(root.transferTiles, tile.groupData, [tile.orderKey], tile.inMore)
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
                tileMenu.show(Qt.point(0, tile.height))
                event.accepted = true
            }
        }
        onClicked: {
            if (effectiveKind === "tempo")
                root.selectTempo(entry.index)
            else {
                root.chosenKind = effectiveKind
                root.chosenId = identity
                root.chosen = entry.kind ? entry.code + "|" + entry.caption : entry.code
                root.failed = false
            }
            if (inMore) collectRequested(orderKey)
        }
    }

    component ExpressionSection: ColumnLayout {
        id: part
        required property var group
        readonly property bool expanded: !root.collapsed[group.key]
        readonly property string primarySection: "expression:" + group.key + ":primary"
        readonly property string extraSection: "expression:" + group.key + ":more"
        readonly property var placement: PaletteOrder.splitPlacement(root.entriesFor(group), group.primary.length,
                                                                        root.overridesFor(group), root.reorderId)
        readonly property var visiblePrimary: root.orderedRows(primarySection, placement.primary)
        readonly property var visibleExtra: root.orderedRows(extraSection, placement.extra)
        Layout.fillWidth: true
        spacing: 0
        RepriseUi.ActionButton {
            id: heading
            objectName: "expressionSection_" + part.group.key
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(34, ui.theme.defaultButtonSize)
            transparent: true
            text: part.group.title
            margins: 0
            contentItem: MuseControls.StyledTextLabel {
                width: heading.width
                height: heading.height
                leftPadding: 6
                horizontalAlignment: Text.AlignLeft
                text: (part.expanded ? "\u25be  " : "\u25b8  ") + part.group.title
                font.bold: true
            }
            onClicked: root.toggleGroup(part.group.key)
        }
        Item {
            id: paletteFold
            property real openHeight: part.expanded ? paletteGrid.implicitHeight : 0
            Layout.fillWidth: true
            Layout.minimumHeight: 0
            Layout.preferredHeight: openHeight
            enabled: part.expanded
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
                objectName: "expressionPrimaryTiles_" + part.group.key
                // Build tiles only for this open group. Keep them during the
                // closing animation so it never collapses an empty frame.
                model: (part.expanded || paletteFold.openHeight > 0)
                       ? part.visiblePrimary : []
                ExpressionTile {
                    required property var modelData
                    kind: part.group.key
                    groupData: part.group
                    entry: modelData
                    reorderGrid: paletteGrid
                    reorderViewport: scroll
                    reorderRepeater: primaryCells
                    reorderSection: part.primarySection
                    reorderRows: part.visiblePrimary
                    moreControl: more
                }
            }
            MuseControls.FlatButton {
                id: more
                Layout.column: 5
                Layout.row: Math.floor(part.visiblePrimary.length / 6)
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 38
                minWidth: 0
                margins: 2
                transparent: root.dropSection !== part.primarySection || root.dropId !== "@transfer"
                accentButton: true
                objectName: part.group.key === "tempo" ? "expressionTempoMore" : "expressionMore_" + part.group.key
                text: /^it(?:[-_]|$)/i.test(root.languageTag) ? "Altro" : "More"
                enabled: true
                onClicked: {
                    if (popup.isOpened) {
                        popup.close()
                    } else {
                        root.closeMore()
                        root.activePopup = popup
                        const y = more.mapToItem(root, 0, 0).y
                        const below = root.height - y - more.height
                        const requiredHeight = Math.min(228, Math.ceil(part.visibleExtra.length / 6) * 38) + 85
                        popup.showAbove = below < requiredHeight && y > below
                        popup.gridBudget = Math.max(76, (popup.showAbove ? y : below) - 78)
                        popup.open()
                    }
                }
                MuseControls.StyledPopupView {
                    id: popup
                    objectName: "expressionMorePopup_" + part.group.key
                    parent: more
                    anchorItem: root
                    x: -more.x - 12
                    contentWidth: Math.max(151, part.width - 24)
                    property bool showAbove: false
                    property real gridBudget: 228
                    placementPolicies: showAbove ? MuseControls.PopupView.PreferAbove : MuseControls.PopupView.PreferBelow
                    contentHeight: extraContent.implicitHeight
                    property var marked: []
                    onClosed: {
                        marked = []
                        if (root.activePopup === popup) root.activePopup = null
                    }
                    ColumnLayout {
                        id: extraContent
                        width: popup.contentWidth
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            text: part.group.title
                            font.bold: true
                        }
                        MuseControls.FlatButton {
                            Layout.fillWidth: true
                            objectName: "expressionAddMore_" + part.group.key
                            text: root.italian ? "Aggiungi a " + part.group.title : "Add to " + part.group.title
                            enabled: popup.marked.length > 0
                            onClicked: {
                                root.transferTiles(part.group, popup.marked, true)
                                popup.marked = []
                            }
                        }
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.WordWrap
                            text: (root.italian ? "Trascina i simboli tra questo pannello e la griglia principale per spostarli." : "Drag symbols between this panel and the main grid to move them.")
                        }
                        MuseControls.StyledTextLabel {
                            Layout.fillWidth: true
                            visible: part.visibleExtra.length === 0
                            text: root.italian ? "Nessuno strumento aggiuntivo" : "No additional tools"
                        }
                        Flickable {
                            id: moreScroll
                            Layout.fillWidth: true
                            Layout.preferredHeight: Math.min(228, popup.gridBudget, moreGrid.implicitHeight)
                            visible: part.visibleExtra.length > 0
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
                                model: popup.isOpened ? part.visibleExtra : []
                                ExpressionTile {
                                    required property var modelData
                                    kind: part.group.key
                                    groupData: part.group
                                    entry: modelData
                                    inMore: true
                                    collected: popup.marked.includes(orderKey)
                                    onCollectRequested: id => {
                                        popup.marked = collected ? popup.marked.filter(key => key !== id) : popup.marked.concat(id)
                                    }
                                    reorderGrid: moreGrid
                                    reorderViewport: moreScroll
                                    reorderRepeater: extraCells
                                    reorderSection: part.extraSection
                                    reorderRows: part.visibleExtra
                                    primaryTray: paletteGrid
                                    primaryRepeater: primaryCells
                                    primarySection: part.primarySection
                                    popupTray: extraContent
                                }
                            }
                            Repeater {
                                model: popup.isOpened && part.visibleExtra.length > 0
                                       ? (6 - part.visibleExtra.length % 6) % 6 : 0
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

    function revealBpm() {
        const view = scroll
        if (!bpm.visible || !view || view.contentHeight <= view.height)
            return
        const rect = bpm.mapToItem(view.contentItem, 0, 0)
        if (rect.y < view.contentY)
            view.contentY = rect.y
        else if (rect.y + bpm.height > view.contentY + view.height)
            view.contentY = Math.min(view.contentHeight - view.height, rect.y + bpm.height - view.height)
    }

    ColumnLayout {
        anchors.fill: parent

        Flickable {
            id: scroll
            objectName: "expressionsScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            clip: true
            contentWidth: width
            acceptedButtons: Qt.NoButton
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.VerticalFlick
            contentHeight: fields.implicitHeight
            ScrollBar.vertical: MuseControls.StyledScrollBar {
                id: panelBar
                objectName: "expressionScrollbar"
                policy: ScrollBar.AlwaysOn
            }

            ColumnLayout {
                id: fields
                width: Math.max(0, scroll.width - (panelBar.isScrollbarNeeded ? panelBar.width : 0))
                spacing: 5
                MuseControls.StyledTextLabel {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.WordWrap
                    visible: root.tempoState.selected || !root.targetAvailable
                    text: root.tempoState.selected
                          ? root.textFor(root.tempoState.editable ? "Edit the selected tempo." : "This relative or special tempo cannot be edited here.")
                          : root.targetAvailable
                          ? root.textFor("Choose an expression for the selected notes, rests or measures.")
                          : root.textFor("Select one note or rest to add an expression, or select a tempo to edit it.")
                }
                Repeater {
                    model: root.tempoState.selected ? [] : root.groups.filter(group => root.hiddenGroups[group.key] !== true)
                    ExpressionSection {
                        required property var modelData
                        group: modelData
                    }
                }
                RowLayout {
                    visible: root.tempoRequested && root.needsBpm && (!root.tempoState.selected || root.tempoState.editable)
                    MuseControls.StyledTextLabel { text: root.textFor("Playback tempo (BPM)") }
                    MuseControls.TextInputField {
                        id: bpm
                        objectName: "expressionBpm"
                        currentText: "120"
                        Layout.preferredWidth: 75
                        onTextEdited: value => { currentText = value; root.failed = false }
                    }
                    MuseControls.StyledTextLabel {
                        visible: !root.validBpm
                        text: root.textFor("From %1 to %2").arg(root.tempoLimits.minimum).arg(root.tempoLimits.maximum)
                    }
                }
                MuseControls.StyledTextLabel {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignLeft
                    visible: root.failed || root.orderConflict
                    wrapMode: Text.WordWrap
                    text: root.failed ? root.textFor("Could not apply the expression to the selection.") : (root.italian ? "Le preferenze sono cambiate in un’altra finestra. Riprova." : "Preferences changed in another window. Try again.")
                }
            }
        }
        Connections {
            target: scroll
            ignoreUnknownSignals: true
            function onMovementStarted() { root.closeMore() }
        }
        RowLayout {
            objectName: "expressionsFooter"
            Layout.fillWidth: true
            Layout.minimumHeight: implicitHeight
            RepriseUi.ActionButton {
                id: groupSettings
                objectName: "expressionShowGroups"
                accentButton: expressionGroupsPopup.isOpened
                visible: !root.tempoState.selected
                text: root.italian ? "Mostra gruppi" : "Show groups"
                onClicked: {
                    root.closeMore()
                    if (expressionGroupsPopup.isOpened) expressionGroupsPopup.close()
                    else expressionGroupsPopup.open()
                }
                MuseControls.StyledPopupView {
                    id: expressionGroupsPopup
                    objectName: "expressionGroupsPopup"
                    parent: groupSettings
                    anchorItem: root
                    x: 0
                    placementPolicies: MuseControls.PopupView.PreferAbove
                    contentWidth: 245
                    contentHeight: Math.min(groupChecks.implicitHeight, Math.max(110, root.height - groupSettings.height - 24))
                    Flickable {
                        width: expressionGroupsPopup.contentWidth
                        height: expressionGroupsPopup.contentHeight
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
                            text: root.italian ? "Gruppi visibili" : "Visible groups"
                        }
                        Repeater {
                            model: root.groups
                            delegate: RepriseUi.CheckToggle {
                                required property var modelData
                                Layout.fillWidth: true
                                Layout.minimumHeight: 34
                                objectName: "expressionGroupVisible_" + modelData.key
                                text: modelData.title
                                checked: root.hiddenGroups[modelData.key] !== true
                                onClicked: root.toggleGroupVisibility(modelData.key)
                            }
                        }
                    }
                }
            }
            }
            Item { Layout.fillWidth: true }
            RepriseUi.ActionButton {
                objectName: "dynamicsCancel"
                text: root.textFor("Cancel")
                onClicked: root.finished(false)
            }
            RepriseUi.ActionButton {
                objectName: "dynamicsApply"
                text: root.textFor("OK")
                accentButton: true
                enabled: root.tempoState.selected ? root.tempoState.editable && root.validBpm
                         : root.targetAvailable && (root.tempoRequested ? !root.needsBpm || root.validBpm : root.chosen.length > 0)
                onClicked: {
                    if (!enabled)
                        return
                    const choice = root.tempoChoice
                    const applied = root.tempoState.selected ? (root.bpmDraft === root.initialBpmDraft || root.scoreEdits.changeSelectedTempo(root.enteredBpm))
                        : root.tempoRequested ? (root.restoresTempo ? root.scoreEdits.insertSelectedTempoRestoration(choice.restore, choice.caption)
                            : root.scoreEdits.insertSelectedTempo(choice.beat,
                                root.relativeTempo ? 0 : root.enteredBpm, choice.caption, choice.right))
                        : root.scoreEdits.applySelectedMark(root.chosenKind, root.chosen)
                    if (applied)
                        root.finished(true)
                    else
                        root.failed = true
                }
            }
        }
    }
}
