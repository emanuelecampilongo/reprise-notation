// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Muse.Ui
import QtQuick.Layouts
import Muse.UiComponents as MuseControls
import "../shared-ui" as RepriseUi
import "../shared-ui/PaletteOrder.js" as PaletteOrder
import "catalog.js" as Catalog

ColumnLayout {
    id: root
    required property var storage
    // Optional with older hosts; the trusted explicit offer supplies it.
    property var stockPalettes: null
    // Native palette icons read the current theme when painted. Invalidate
    // their painted textures when that theme changes, even with the dock open.
    property int stockPaintRevision: 0
    function refreshStockPaint() { ++stockPaintRevision }
    Connections {
        target: ui.theme
        function onThemeChanged() { Qt.callLater(root.refreshStockPaint) }
    }
    // Same tile-width threshold as the approved legacy PaletteGridView.
    readonly property int minimumTileWidth: 75
    property string languageTag: Qt.locale().name
    readonly property bool italian: /^it(?:[-_]|$)/i.test(languageTag)
    readonly property var choices: Catalog.all()
    property var favoriteIds: []
    property string chosen: ""
    property var snapshot: ({})
    property var visibleGroups: []
    property bool favoritesVisible: true
    property string moreGroup: ""
    property var moreIds: []
    property var moreSelection: []
    property var closedGroups: ({})
    property bool failed: false
    property string draggedGroup: ""
    property string dropGroupId: ""
    property string shapeDragId: ""
    property string shapeDropGroup: ""
    readonly property string transferTarget: "@other-grid"
    property string shapeDropId: ""
    property bool shapeDropExtra: false
    signal finished(bool applied)
    spacing: 4
    implicitWidth: 350
    implicitHeight: 450

    readonly property var groups: Catalog.paletteGroups()

    function word(en, it) { return italian ? it : en; }
    function refresh() {
        snapshot = storage.read();
        const value = snapshot.value || ({});
        favoriteIds = Catalog.cleanFavorites(value.smartShapeFavorites);
        chosen = Catalog.choice(value);
        const folds = value.smartShapeClosedGroups || ({});
        const normalized = ({});
        for (const key of ["favorites"].concat(groups.map(group => group.key))) {
            const inherited = key === "pitch" ? folds.octave
                            : key === "piano" || key === "guitar" ? folds.pedals : undefined;
            normalized[key] = typeof folds[key] === "boolean" ? folds[key]
                            : typeof inherited === "boolean" ? inherited : key !== "favorites" && key !== "dynamics";
        }
        closedGroups = normalized;
        visibleGroups = Catalog.visiblePaletteKeys(value.smartShapeVisibleGroups);
        favoritesVisible = value.smartShapeFavoritesVisible !== false;
    }
    function save(key, value) { return saveChanges({[key]: value}); }
    function saveChanges(changes) {
        if (typeof snapshot.revision !== "string") return;
        const next = Object.assign({}, snapshot.value, changes);
        const ok = storage.compareAndSet(snapshot.revision, next);
        refresh();
        failed = !ok;
        return ok;
    }
    function switchGroup(name) {
        const next = visibleGroups.includes(name) ? visibleGroups.filter(key => key !== name) : visibleGroups.concat(name);
        save("smartShapeVisibleGroups", next);
    }
    function choose(id) {
        if (Catalog.supported(id) && chosen !== id) save("smartShapeChoice", id);
    }
    function toggleFavorite(id) {
        const next = favoriteIds.includes(id) ? favoriteIds.filter(value => value !== id) : favoriteIds.concat(id);
        if (save("smartShapeFavorites", next)) refreshMore("favorites");
    }
    function reorder(id, direction) {
        save("smartShapeFavorites", Catalog.moveFavorite(favoriteIds, id, direction));
    }
    function dropFavorite(source, destination) {
        const from = favoriteIds.indexOf(source);
        const to = favoriteIds.indexOf(destination);
        if (from >= 0 && to >= 0 && from !== to)
            save("smartShapeFavorites", Catalog.placeFavorite(favoriteIds, source, destination));
    }
    function dropGroup(source, destination) {
        const from = visibleGroups.indexOf(source);
        const to = visibleGroups.indexOf(destination);
        if (from < 0 || to < 0 || from === to) return;
        const next = visibleGroups.slice();
        next.splice(from, 1);
        next.splice(to, 0, source);
        save("smartShapeVisibleGroups", next);
    }
    function clearGroupDrag() {
        draggedGroup = "";
        dropGroupId = "";
    }
    function groupAt(origin, x, y) {
        if (!flick.contains(origin.mapToItem(flick, x, y))) return "";
        for (let i = 0; i < groupSections.count; ++i) {
            const section = groupSections.itemAt(i);
            if (section && section.contains(origin.mapToItem(section, x, y))) return section.groupKey;
        }
        return "";
    }
    function groupToggle(key, propertyMap) {
        const next = Object.assign({}, propertyMap);
        next[key] = !next[key];
        return next;
    }
    function labelFor(id) {
        if (!italian) return id.replace(/-/g, " ");
        return ({slur:"Legatura di frase",crescendo:"Forcella di crescendo",diminuendo:"Forcella di diminuendo",
                 "crescendo-line":"Linea di crescendo","diminuendo-line":"Linea di diminuendo",
                 "octave-above":"8va","octave-below":"8vb","fifteenth-above":"15ma","fifteenth-below":"15mb",
                 "twenty-second-above":"22ma","twenty-second-below":"22mb",trill:"Trillo",pedal:"Pedale",
                 "pedal-star":"Pedale con asterisco",glissando:"Glissando","wavy-glissando":"Glissando ondulato",
                 "staff-line":"Linea di pentagramma","system-line":"Linea di accollatura","plain-line":"Linea",
                 "right-arrow":"Freccia a destra","left-arrow":"Freccia a sinistra"})[id] || id.replace(/-/g, " ");
    }
    Component.onCompleted: refresh()
    onVisibleChanged: if (!visible) morePopup.close()

    function shapeOrderId(id) { return id; }
    function orderedShapes(group, items, extra) {
        const key = extra ? "smartShapeExtraOrder" : "smartShapeGroupOrder";
        return PaletteOrder.mergeOrder(items, snapshot.value?.[key]?.[group], shapeOrderId);
    }
    function groupPlacement(group) {
        const promotions = snapshot.value?.smartShapeMainGrid?.[group.key];
        return PaletteOrder.splitPlacement(group.primary.concat(group.extra), group.primary.length, promotions, shapeOrderId);
    }
    function refreshMore(groupKey) {
        if (!morePopup.isOpened || moreGroup !== groupKey) return;
        const group = groups.find(candidate => candidate.key === groupKey);
        const extras = groupKey === "favorites" ? Catalog.other(favoriteIds)
                     : group ? groupPlacement(group).extra : [];
        moreIds = orderedShapes(groupKey, extras, true);
        moreSelection = moreSelection.filter(id => moreIds.includes(id));
    }
    function transferShapes(groupKey, requested, toPrimary, before) {
        if (!groupKey || !Array.isArray(requested) || !requested.length) return;
        if (groupKey === "favorites") {
            const ids = (toPrimary ? Catalog.other(favoriteIds) : favoriteIds).filter(id => requested.includes(id));
            if (!ids.length) return;
            const next = toPrimary ? PaletteOrder.insertBefore(favoriteIds, ids, before) : favoriteIds.filter(id => !ids.includes(id));
            if (save("smartShapeFavorites", next)) refreshMore(groupKey);
            return;
        }
        const group = groups.find(candidate => candidate.key === groupKey);
        if (!group) return;
        const placement = groupPlacement(group);
        const source = toPrimary ? placement.extra : placement.primary;
        const ids = source.filter(id => requested.includes(id));
        if (!ids.length) return;
        const old = snapshot.value?.smartShapeMainGrid || ({});
        const overrides = Object.assign({}, old[groupKey] || ({}));
        for (const id of ids) {
            if (group.primary.includes(id) === toPrimary) delete overrides[id];
            else overrides[id] = toPrimary;
        }
        const changes = {smartShapeMainGrid: Object.assign({}, old, {[groupKey]: overrides})};
        if (toPrimary) {
            const order = PaletteOrder.insertBefore(orderedShapes(groupKey, placement.primary, false), ids, before);
            changes.smartShapeGroupOrder = Object.assign({}, snapshot.value?.smartShapeGroupOrder || ({}), {[groupKey]: order});
        }
        if (saveChanges(changes)) refreshMore(groupKey);
    }
    function promoteShapes(requested) {
        if (morePopup.isOpened) transferShapes(moreGroup, moreIds.filter(id => requested.includes(id)), true);
    }
    function crossGridTarget(cell, position) {
        const point = cell.mapToGlobal(cell.mapFromItem(null, position.x, position.y));
        const inside = item => item && item.visible && item.contains(item.mapFromGlobal(point));
        if (cell.selectedFromPopup) {
            if (!morePopup.isOpened || moreGroup !== cell.dragGroup || inside(moreContent)) return "";
            const section = cell.dragGroup === "favorites" ? favoritesSection
                          : visibleGroups.map((_, index) => groupSections.itemAt(index))
                                         .find(item => item && item.groupKey === cell.dragGroup);
            if (inside(flick) && section && inside(section.primaryTray))
                return root.transferTarget + ":" + PaletteOrder.slotAt(section.tileGrid, section.tileRepeater, point);
        } else {
            if (morePopup.isOpened && moreGroup === cell.dragGroup && inside(extraViewport))
                return root.transferTarget;
            if (inside(flick) && (!morePopup.isOpened || !inside(moreContent)) && inside(cell.moreControl))
                return root.transferTarget;
        }
        return "";
    }
    function reorderShapes(groupKey, extra, items, origin, destination) {
        if (extra && (!morePopup.isOpened || moreGroup !== groupKey)) return;
        const key = extra ? "smartShapeExtraOrder" : "smartShapeGroupOrder";
        const next = PaletteOrder.moveOrder(items, origin, destination, shapeOrderId);
        if (!next) return;
        const groups = Object.assign({}, snapshot.value?.[key] || ({}), {[groupKey]: next});
        if (save(key, groups) && extra)
            moreIds = orderedShapes(groupKey, items, true);
    }
    function showMore(groupKey, extras, button) {
        if (morePopup.isOpened && moreGroup === groupKey) {
            morePopup.close();
            return;
        }
        const pos = button.mapToItem(flick, 0, 0);
        moreSelection = [];
        moreGroup = groupKey;
        moreIds = orderedShapes(groupKey, extras, true);
        moreAnchor.x = pos.x;
        moreAnchor.y = pos.y;
        moreAnchor.width = button.width;
        moreAnchor.height = button.height;
        if (morePopup.isOpened) morePopup.repositionWindowIfNeed();
        else morePopup.open();
    }

    // Do not let a recreated group delegate own the popup.
    Item { id: moreAnchor; parent: flick }
    MuseControls.StyledPopupView {
        id: morePopup
        objectName: "smartShapeMorePopup"
        parent: moreAnchor
        anchorItem: flick
        readonly property real roomBelow: Math.max(0, flick.height - moreAnchor.y - moreAnchor.height)
        readonly property real roomAbove: Math.max(0, moreAnchor.y)
        placementPolicies: roomBelow >= roomAbove ? MuseControls.PopupView.PreferBelow : MuseControls.PopupView.PreferAbove
        readonly property real bodyLimit: Math.max(96, Math.max(roomAbove, roomBelow) - 74)
        x: Math.max(0, Math.min(flick.width - width, moreAnchor.x + (moreAnchor.width - width) / 2)) - moreAnchor.x
        contentWidth: Math.max(150, Math.min(420, flick.width - 2 * padding - 12))
        contentHeight: moreContent.implicitHeight
        onClosed: {
            root.moreGroup = "";
            root.moreIds = [];
            root.moreSelection = [];
        }

        ColumnLayout {
            id: moreContent
            width: morePopup.contentWidth
            spacing: 9
            RepriseUi.ActionButton {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(36, ui.theme.defaultButtonSize)
                enabled: root.moreSelection.length > 0
                text: {
                    const group = root.groups.find(candidate => candidate.key === root.moreGroup);
                    const label = group ? root.word(group.en, group.it) : root.word("Favorites", "Preferiti");
                    return group ? root.word("Add to %1", "Aggiungi alla sezione %1").arg(label)
                                 : root.word("Add to Favorites", "Aggiungi ai preferiti");
                }
                onClicked: root.promoteShapes(root.moreSelection)
            }
            MuseControls.StyledTextLabel {
                Layout.fillWidth: true
                visible: !root.moreIds.length
                text: root.word("No additional tools", "Nessuno strumento aggiuntivo")
            }
        Flickable {
            id: extraViewport
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(280, morePopup.bodyLimit, extraGrid.implicitHeight)
            visible: root.moreIds.length > 0
            contentHeight: extraGrid.implicitHeight
            clip: true
            ScrollBar.vertical: MuseControls.StyledScrollBar {}

            Rectangle {
                parent: extraViewport
                anchors.fill: parent
                z: 2
                visible: root.shapeDropId === root.transferTarget && root.shapeDropGroup === root.moreGroup && !root.shapeDropExtra
                color: "transparent"
                border.color: ui.theme.accentColor
                border.width: 2
            }
            Rectangle {
                z: -1
                width: extraGrid.width
                height: extraGrid.height
                color: ui.theme.textFieldColor
            }
            GridLayout {
                id: extraGrid
                width: morePopup.contentWidth
                columns: Math.max(2, Math.floor(width / root.minimumTileWidth))
                readonly property int tileWidth: Math.floor(width / columns)
                columnSpacing: 0
                rowSpacing: 0
                Repeater {
                    id: moreShapeTiles
                    model: root.moreIds
                    delegate: Tile {
                        required property string modelData
                        required property int index
                        shapeId: modelData
                        tileIndex: index
                        tileColumns: extraGrid.columns
                        tileWidth: extraGrid.tileWidth
                        objectName: "more_" + modelData
                        selectedFromPopup: true
                        dragGrid: extraGrid
                        dragViewport: extraViewport
                        dragRepeater: moreShapeTiles
                        dragGroup: root.moreGroup
                        dragItems: root.moreIds
                    }
                }
            }
        }
    }

    }

    RepriseUi.ActionButton {
        id: chooseGroups
        objectName: "smartShapeShowGroups"
        Layout.fillWidth: true
        Layout.leftMargin: 6
        Layout.rightMargin: 6
        Layout.bottomMargin: 6
        Layout.preferredHeight: Math.max(36, ui.theme.defaultButtonSize)
        text: root.word("Show groups", "Mostra gruppi")
        accentButton: groupMenu.isOpened
        onClicked: {
            morePopup.close();
            if (groupMenu.isOpened) groupMenu.close();
            else groupMenu.open();
        }
        MuseControls.StyledPopupView {
            id: groupMenu
            objectName: "smartShapeGroupsMenu"
            parent: chooseGroups
            contentWidth: Math.max(175, root.width - 36)
            contentHeight: groupChecks.implicitHeight
            ColumnLayout {
                id: groupChecks
                width: groupMenu.contentWidth
                spacing: 3
                MuseControls.StyledTextLabel {
                    Layout.fillWidth: true
                    Layout.bottomMargin: 5
                    horizontalAlignment: Text.AlignLeft
                    font: ui.theme.bodyBoldFont
                    text: root.word("Visible groups", "Gruppi visibili")
                }
                RepriseUi.CheckToggle {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 34
                    text: root.word("Favorites", "Preferiti")
                    checked: root.favoritesVisible
                    onClicked: root.save("smartShapeFavoritesVisible", !root.favoritesVisible)
                }
                Repeater {
                    model: root.groups
                    RepriseUi.CheckToggle {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.minimumHeight: 34
                        text: root.word(modelData.en, modelData.it)
                        checked: root.visibleGroups.includes(modelData.key)
                        onClicked: root.switchGroup(modelData.key)
                    }
                }
            }
        }
    }

    component Tile: Button {
        RepriseUi.MetaToolBadge { text: Catalog.shortcutFor(cell.shapeId) }
        id: cell
        palette: root.palette
        required property string shapeId
        property bool favoriteRow: false
        property bool selectedFromPopup: false
        readonly property string orderKey: shapeId
        property Item dragGrid: null
        property Item dragViewport: null
        property Item moreControl: null
        property var dragRepeater: null
        property string dragGroup: ""
        property var dragItems: []
        readonly property alias contextPopup: tileMenu
        required property int tileIndex
        required property int tileColumns
        required property int tileWidth
        Layout.column: tileIndex % tileColumns
        Layout.row: Math.floor(tileIndex / tileColumns)
        Layout.minimumWidth: tileWidth
        Layout.preferredWidth: tileWidth
        Layout.maximumWidth: tileWidth
        Layout.preferredHeight: 38
        leftPadding: 1
        rightPadding: 1
        text: root.labelFor(shapeId)
        highlighted: selectedFromPopup ? root.moreSelection.includes(shapeId) : root.chosen === shapeId
        readonly property bool inserting: root.shapeDropGroup === dragGroup && !selectedFromPopup
            && root.shapeDropExtra && root.shapeDropId.startsWith(root.transferTarget + ":")
        readonly property bool reorderPreview: root.shapeDropGroup === dragGroup
                                               && root.shapeDropExtra === selectedFromPopup
                                               && dragItems.includes(root.shapeDropId)
        readonly property bool reorderSource: root.shapeDragId === shapeId && (reorderPreview
            || (selectedFromPopup && root.shapeDropExtra && root.shapeDropGroup === dragGroup
                && root.shapeDropId.startsWith(root.transferTarget + ":")))
        readonly property int previewIndex: {
            if (inserting) {
                const before = dragItems.indexOf(root.shapeDropId.slice(root.transferTarget.length + 1));
                return PaletteOrder.previewIndex(tileIndex, -1, before < 0 ? dragItems.length : before, true);
            }
            return reorderPreview ? PaletteOrder.previewIndex(tileIndex, dragItems.indexOf(root.shapeDragId),
                                                               dragItems.indexOf(root.shapeDropId), false) : tileIndex;
        }
        property real previewX: (previewIndex % tileColumns - tileIndex % tileColumns) * tileWidth
        property real previewY: (Math.floor(previewIndex / tileColumns) - Math.floor(tileIndex / tileColumns)) * height
        Behavior on previewX { NumberAnimation { duration: 150 } }
        Behavior on previewY { NumberAnimation { duration: 150 } }
        ToolTip {
            text: cell.text
            visible: cell.hovered && !tileMenu.isOpened
            delay: 500
            palette: cell.palette
            contentItem: Label {
                text: cell.text
                color: cell.palette.windowText
            }
            background: Rectangle {
                color: cell.palette.alternateBase
                border.color: cell.palette.mid
            }
        }
        background: Rectangle {
            // Keep the Qt Controls background fixed. Only the visible accent
            // and notation move; a neutral tile shares the palette backing.
            color: "transparent"
            border.width: 0
            Rectangle {
                anchors.fill: parent
                transform: Translate { x: cell.previewX; y: cell.previewY }
                visible: !(cell.reorderSource && smartShapeDrag.ghostVisible) && (cell.highlighted || cell.down || cell.hovered)
                color: cell.highlighted ? ui.theme.accentColor : ui.theme.buttonColor
                opacity: cell.highlighted
                         ? (cell.down ? ui.theme.accentOpacityHit
                                      : cell.hovered ? ui.theme.accentOpacityHover : ui.theme.accentOpacityNormal)
                         : (cell.down ? ui.theme.buttonOpacityHit : ui.theme.buttonOpacityHover)
            }
            Rectangle {
                anchors.fill: parent
                visible: cell.reorderPreview && root.shapeDropId === cell.shapeId
                color: "transparent"
                border.color: ui.theme.accentColor
                border.width: 1
            }
        }
        contentItem: Item {
            transform: Translate { x: cell.previewX; y: cell.previewY }
            opacity: cell.reorderSource && smartShapeDrag.ghostVisible ? 0 : 1
            readonly property var stockRequest: Catalog.stockRequest(cell.shapeId)
            readonly property var stockIcon: stockRequest.length && root.stockPalettes
                                             ? root.stockPalettes.icon(stockRequest[0], stockRequest[1],
                                                 cell.shapeId === "precipitando"
                                                 ? { _paintRevision: root.stockPaintRevision, scale: Math.max(0.5, Math.min(1.3, cell.width / 110)) }
                                                 : { _paintRevision: root.stockPaintRevision }).icon
                                             : undefined
            MuseControls.IconView {
                anchors.fill: parent
                anchors.margins: 3
                visible: parent.stockIcon !== undefined
                icon: parent.stockIcon
            }
            ShapePreview {
                visible: parent.stockIcon === undefined
                anchors.centerIn: parent
                shapeId: cell.shapeId
                ink: cell.highlighted ? cell.palette.highlightedText : cell.palette.buttonText
            }
        }
        RepriseUi.PaletteReorderDrag {
            id: smartShapeDrag
            grid: cell.dragGrid
            viewport: cell.dragViewport
            repeater: cell.dragRepeater
            originId: cell.orderKey
            externalTarget: position => root.crossGridTarget(cell, position)
            onActiveChanged: {
                if (active) root.shapeDragId = cell.shapeId;
                else if (root.shapeDragId === cell.shapeId) root.shapeDragId = "";
            }
            enabled: !!cell.dragGrid && typeof root.snapshot.revision === "string"
            onDropPreview: destination => {
                root.shapeDropGroup = destination ? cell.dragGroup : "";
                root.shapeDropExtra = cell.selectedFromPopup;
                root.shapeDropId = destination;
            }
            onMoveRequested: (origin, destination) => {
                if (destination === root.transferTarget || destination.startsWith(root.transferTarget + ":"))
                    Qt.callLater(root.transferShapes, cell.dragGroup, [origin], cell.selectedFromPopup,
                                 destination.slice(root.transferTarget.length + 1))
                else if (cell.favoriteRow) Qt.callLater(root.dropFavorite, origin, destination)
                else Qt.callLater(root.reorderShapes, cell.dragGroup, cell.selectedFromPopup,
                                  cell.dragItems, origin, destination)
            }
        }
        onClicked: {
            if (selectedFromPopup) {
                // Arm independently of the optional promotion/favorite action.
                root.choose(shapeId);
                const seen = root.moreSelection;
                root.moreSelection = seen.includes(shapeId) ? seen.filter(id => id !== shapeId) : seen.concat(shapeId);
            } else {
                root.choose(shapeId);
            }
        }
        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: point => tileMenu.show(point.position)
        }
        MuseControls.ContextMenuLoader {
            id: tileMenu
            objectName: "smartShapeTileMenu_" + cell.shapeId
            property bool isOpened: false
            onOpened: isOpened = true
            onClosed: isOpened = false
            items: {
                const favorite = root.favoriteIds.includes(cell.shapeId);
                const commands = [{
                    id: "favorite",
                    icon: favorite ? IconCode.MINUS : IconCode.PLUS,
                    title: favorite ? root.word("Remove from Favorites", "Rimuovi dai preferiti")
                                    : root.word("Add to Favorites", "Aggiungi ai preferiti")
                }];
                if (cell.dragGroup && cell.dragGroup !== "favorites") {
                    commands.push({
                        id: "transfer",
                        icon: cell.selectedFromPopup ? IconCode.PLUS : IconCode.MINUS,
                        title: cell.selectedFromPopup ? root.word("Move to main grid", "Sposta nella griglia principale")
                                                      : root.word("Move to More", "Sposta in Altro")
                    });
                }
                return commands;
            }
            onHandleMenuItem: id => {
                if (id === "favorite") Qt.callLater(root.toggleFavorite, cell.shapeId);
                else if (id === "transfer") Qt.callLater(root.transferShapes, cell.dragGroup, [cell.shapeId], cell.selectedFromPopup);
            }
        }
    }

    component PaletteSection: ColumnLayout {
        id: section
        required property string groupKey
        required property string title
        required property var ids
        required property var extras
        property bool favoriteRow: false
        property bool animateFold: false
        readonly property alias primaryTray: tray
        readonly property alias tileGrid: tiles
        readonly property alias tileRepeater: sectionTiles
        Layout.fillWidth: true
        spacing: 0
        RepriseUi.ActionButton {
            id: sectionHeader
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(34, ui.theme.defaultButtonSize)
            transparent: true
            text: section.title
            contentItem: Item {
                width: sectionHeader.width
                height: sectionHeader.height
                MuseControls.StyledIconLabel {
                    width: ui.theme.defaultButtonSize
                    height: parent.height
                    iconCode: root.closedGroups[section.groupKey] ? IconCode.SMALL_ARROW_RIGHT : IconCode.SMALL_ARROW_DOWN
                }
                MuseControls.StyledTextLabel {
                    anchors.fill: parent
                    anchors.leftMargin: ui.theme.defaultButtonSize + 4
                    anchors.rightMargin: !section.favoriteRow && root.visibleGroups.length > 1 ? 32 : 6
                    horizontalAlignment: Text.AlignLeft
                    verticalAlignment: Text.AlignVCenter
                    font: ui.theme.bodyBoldFont
                    text: sectionHeader.text
                    elide: Text.ElideRight
                }
            }
            onClicked: {
                section.animateFold = true;
                if (root.moreGroup === section.groupKey) morePopup.close();
                root.save("smartShapeClosedGroups", root.groupToggle(section.groupKey, root.closedGroups));
            }
            Rectangle {
                anchors.fill: parent
                visible: !section.favoriteRow && root.draggedGroup && root.draggedGroup !== section.groupKey
                         && root.dropGroupId === section.groupKey
                color: "transparent"
                border.color: ui.theme.accentColor
                border.width: 2
            }
            Rectangle {
                anchors.right: parent.right
                width: 30
                height: parent.height
                visible: !section.favoriteRow && root.visibleGroups.length > 1
                color: groupGrip.containsMouse || groupGrip.pressed ? ui.theme.strokeColor : "transparent"
                Label {
                    anchors.centerIn: parent
                    text: "\u2195"
                    color: ui.theme.fontPrimaryColor
                }
                MouseArea {
                    id: groupGrip
                    objectName: "inlineGroupGrip_" + section.groupKey
                    anchors.fill: parent
                    hoverEnabled: true
                    preventStealing: pressed
                    cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    property point start
                    onPressed: mouse => {
                        start = Qt.point(mouse.x, mouse.y);
                        root.clearGroupDrag();
                    }
                    onPositionChanged: mouse => {
                        if (!pressed) return;
                        if (!root.draggedGroup && Math.abs(mouse.x - start.x) + Math.abs(mouse.y - start.y) < 8) return;
                        root.draggedGroup = section.groupKey;
                        root.dropGroupId = root.groupAt(groupGrip, mouse.x, mouse.y);
                    }
                    onReleased: mouse => {
                        const destination = root.draggedGroup ? root.groupAt(groupGrip, mouse.x, mouse.y) : "";
                        const source = section.groupKey;
                        root.clearGroupDrag();
                        if (destination) root.dropGroup(source, destination);
                    }
                    onCanceled: root.clearGroupDrag()
                }
            }
        }
        Item {
            id: tray
            objectName: "smartShapeTray_" + section.groupKey
            readonly property bool expanded: !root.closedGroups[section.groupKey]
            property real openHeight: expanded ? tiles.implicitHeight : 0
            Layout.fillWidth: true
            Layout.minimumHeight: openHeight
            Layout.preferredHeight: openHeight
            Layout.maximumHeight: openHeight
            clip: true
            enabled: expanded
            visible: openHeight > 0
            Behavior on openHeight {
                enabled: section.animateFold
                NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
            }
        Rectangle {
            anchors.fill: parent
            color: ui.theme.textFieldColor
        }
        GridLayout {
            id: tiles
            width: columns * tileWidth
            height: implicitHeight
            columns: Math.max(2, Math.floor(flick.availableWidth / root.minimumTileWidth))
            readonly property int tileWidth: Math.max(1, Math.floor(flick.availableWidth / columns))
            columnSpacing: 0
            rowSpacing: 0
            Repeater {
                id: sectionTiles
                model: section.ids
                delegate: Tile {
                    required property string modelData
                    required property int index
                    shapeId: modelData
                    tileIndex: index
                    tileColumns: tiles.columns
                    tileWidth: tiles.tileWidth
                    objectName: (section.favoriteRow ? "favorite_" : "group_") + modelData
                    favoriteRow: section.favoriteRow
                    dragGrid: tiles
                    dragViewport: flick
                    dragRepeater: sectionTiles
                    dragGroup: section.groupKey
                    dragItems: section.ids
                    moreControl: moreButton
                }
            }
            RepriseUi.ActionButton {
                id: moreButton
                objectName: section.favoriteRow ? "smartShapeMore" : "smartShapeMore_" + section.groupKey
                Layout.column: tiles.columns - 1
                Layout.row: Math.floor(section.ids.length / tiles.columns)
                Layout.minimumWidth: tiles.tileWidth
                Layout.preferredWidth: tiles.tileWidth
                Layout.maximumWidth: tiles.tileWidth
                Layout.preferredHeight: 38
                transparent: true
                accentButton: true
                text: root.word("More", "Altro")
                onClicked: root.showMore(section.groupKey, section.extras, moreButton)
                onVisibleChanged: if (!visible && root.moreGroup === section.groupKey) morePopup.close()
                Rectangle {
                    anchors.fill: parent
                    visible: root.shapeDropId === root.transferTarget && root.shapeDropGroup === section.groupKey
                             && !root.shapeDropExtra && !morePopup.isOpened
                    color: "transparent"
                    border.color: ui.theme.accentColor
                    border.width: 2
                }
            }
        }
        Rectangle {
            anchors.fill: parent
            visible: root.shapeDropId === root.transferTarget && root.shapeDropGroup === section.groupKey && root.shapeDropExtra
            color: "transparent"
            border.color: ui.theme.accentColor
            border.width: 2
        }
        }
    }

    Connections {
        target: flick.contentItem
        ignoreUnknownSignals: true
        function onContentYChanged() { if (morePopup.isOpened) morePopup.close(); }
    }

    ScrollView {
        id: flick
        objectName: "smartShapeScroll"
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.minimumWidth: 0
        contentWidth: availableWidth
        clip: true
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: flick.availableWidth
            spacing: 0
            PaletteSection {
                id: favoritesSection
                groupKey: "favorites"
                title: root.word("Favorites", "Preferiti")
                ids: root.favoriteIds
                extras: Catalog.other(root.favoriteIds)
                favoriteRow: true
                visible: root.favoritesVisible
            }
            Repeater {
                id: groupSections
                model: root.visibleGroups.map(key => root.groups.find(group => group.key === key)).filter(group => !!group)
                delegate: PaletteSection {
                    required property var modelData
                    groupKey: modelData.key
                    title: root.word(modelData.en, modelData.it)
                    readonly property var placement: root.groupPlacement(modelData)
                    ids: root.orderedShapes(modelData.key, placement.primary, false)
                    extras: placement.extra
                }
            }
        }
    }
    Label {
        Layout.fillWidth: true
        font.italic: true
        wrapMode: Text.WordWrap
        text: root.failed
              ? root.word("This palette changed in another window. Try again.", "La palette è cambiata in un’altra finestra. Riprova.")
              : root.word("Choose a shape. Double-click the start and hold the second click while dragging.",
                          "Scegli una forma. Fai doppio clic all’inizio e tieni premuto al secondo clic mentre trascini.")
    }
}
