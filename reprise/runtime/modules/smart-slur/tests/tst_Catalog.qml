// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtCore
import QtTest
import ".." as Bundle

Item {
    id: visualRoot
    width: 500
    height: 500
    TestCase {
        id: test
        name: "SmartShapeCatalog"
        when: windowShown
        QtObject {
            id: store
            property var saved: ({other: "preserved"})
            property bool allowSave: true
            property int writes: 0
            function read() { return {revision:"snapshot", value:saved} }
            function compareAndSet(revision, value) {
                if (!allowSave || revision !== "snapshot") return false
                saved = value;
                writes++;
                return true;
            }
        }
        Settings {
            id: nativeStorage
            // A read-only native QVariantMap / QVariantList snapshot, in
            // the same QSettings INI format as ScopedBundleSettings.
            location: Qt.resolvedUrl("scoped-settings-variant.ini")
        }
        QtObject {
            id: durableStore
            function read() {
                return { revision: nativeStorage.value("revision", ""), value: nativeStorage.value("value", {}) };
            }
        }
        Component { id: durablePicker; Bundle.Catalog { width: 475; height: 470; storage: durableStore } }
        function test_native_QVariant_list_is_restored_on_reopen() {
            const saved = durableStore.read().value.smartShapeFavorites;
            compare(saved.length, 10);
            compare(saved[9], "fifteenth-below");
            verify(!Array.isArray(saved));
            const dialog = createTemporaryObject(durablePicker, visualRoot);
            compare(dialog.chosen, "fifteenth-below");
            verify(dialog.favorites.indexOf("fifteenth-below") >= 0);
        }

        Component { id: picker; Bundle.Catalog { width: 475; height: 470; storage: store } }
        Component { id: inlinePicker; Bundle.InlineCatalog { width: 475; height: 470; storage: store } }
        function test_inlineUsesTheHostAccentForSelectionAndMenu() {
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const selected = findChild(panel, "favorite_slur");
            const idle = findChild(panel, "favorite_crescendo");
            const menu = findChild(panel, "smartShapeGroupsMenu");
            verify(selected && idle && menu && selected.highlighted && !idle.highlighted);
            verify(Qt.colorEqual(selected.background.color, "transparent"));
            verify(Qt.colorEqual(idle.background.color, "transparent"));
            compare(selected.background.children[0].color, ui.theme.accentColor);
            compare(selected.background.children[0].opacity, ui.theme.accentOpacityNormal);
            compare(idle.background.children[0].opacity, 0);
            compare(idle.background.border.width, 0);
            findChild(panel, "smartShapeShowGroups").clicked(null);
            tryCompare(menu, "isOpened", true);
            verify(menu.width >= 180 && menu.height >= 120);
            menu.close();
            tryCompare(menu, "isOpened", false);
            const tileMenu = selected.contextPopup;
            verify(tileMenu);
            tileMenu.show(Qt.point(selected.width / 2, selected.height / 2));
            tryCompare(tileMenu, "isOpened", true);
            compare(tileMenu.items[0].id, "favorite");
            tileMenu.close();
        }

        function test_inlineMoreArmsWithoutAddingFavorites() {
            store.saved = ({ smartShapeChoice: "trill", smartShapeFavorites: ["trill"], smartShapeVisibleGroups: ["dynamics"] });
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            findChild(panel, "smartShapeMore_dynamics").clicked(null);
            const popup = findChild(panel, "smartShapeMorePopup");
            tryCompare(popup, "isOpened", true);
            const id = panel.moreIds[0];
            verify(id && id !== "trill");
            findChild(panel, "more_" + id).clicked(null);
            compare(panel.chosen, id);
            compare(store.saved.smartShapeFavorites, ["trill"]);
            popup.close();
        }

        function test_inlineTransfersInBothDirectionsWithoutChangingTheScoreTool() {
            store.saved = ({ smartShapeChoice: "trill", smartShapeVisibleGroups: ["dynamics"] });
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const more = findChild(panel, "smartShapeMore_dynamics");
            tryVerify(() => more && more.visible);
            more.clicked(null);
            const popup = findChild(panel, "smartShapeMorePopup");
            tryCompare(popup, "isOpened", true);
            const group = panel.groups.find(candidate => candidate.key === "dynamics");
            verify(group && group.primary.length > 0 && group.extra.length > 0);
            const origin = group.primary[0];
            verify(!panel.moreIds.includes(origin));
            panel.transferShapes(group.key, [origin], false);
            verify(panel.moreIds.includes(origin));
            verify(!panel.groupPlacement(group).primary.includes(origin));
            panel.promoteShapes([origin]);
            verify(!panel.moreIds.includes(origin));
            verify(panel.groupPlacement(group).primary.includes(origin));
            verify(popup.isOpened);
            compare(panel.chosen, "trill");
            compare(store.writes, 2);
            popup.close();
        }
        // Use the MuseScore-hosted QuickTest setup: the popup depends on the
        // real public controls and navigation from the MuseScore engine.
        function test_inlineMoreIsAnAnchoredPopupWithoutExpandingTheGroup() {
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const more = findChild(panel, "smartShapeMore");
            const tray = findChild(panel, "smartShapeTray_favorites");
            const popup = findChild(panel, "smartShapeMorePopup");
            verify(more && tray && popup);
            tryVerify(() => tray.height > 0 && more.enabled);
            const collapsedHeight = tray.height;
            more.clicked(null);
            tryCompare(popup, "isOpened", true);
            compare(panel.moreGroup, "favorites");
            compare(tray.height, collapsedHeight);
            more.clicked(null);
            tryCompare(popup, "isOpened", false);
            compare(tray.height, collapsedHeight);
        }
        function test_inlineClickArmsWithoutConfirmingOrClosing() {
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const result = createTemporaryObject(spy, test, {target: panel});
            const shape = findChild(panel, "favorite_trill");
            verify(shape);
            shape.clicked();
            compare(store.saved.smartShapeChoice, "trill");
            compare(panel.chosen, "trill");
            verify(findChild(panel, "smartShapeShowGroups"));
            const first = findChild(panel, "favorite_slur");
            const second = findChild(panel, "favorite_crescendo");
            const third = findChild(panel, "favorite_diminuendo");
            verify(first && second && third);
            tryVerify(() => first.width >= 42 && second.width === first.width && third.width === first.width);
            compare(second.x - first.x, first.width);
            compare(third.x - second.x, second.width);
            compare(third.y, first.y);
            compare(store.writes, 1);
            compare(result.count, 0);
            compare(findChild(panel, "smartShapeUse"), null);
        }
        Component { id: spy; SignalSpy { signalName: "finished" } }
        function init() {
            store.saved = ({other: "preserved"});
            store.allowSave = true;
            store.writes = 0;
        }
        function test_inlineDragReordersFavoritesWithoutChangingActiveShape() {
            store.saved = ({ smartShapeChoice: "trill", smartShapeFavorites: ["slur", "trill", "crescendo"], other: "preserved" });
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const source = findChild(panel, "favorite_slur");
            const target = findChild(panel, "favorite_crescendo");
            verify(source && target);
            tryVerify(() => target.width >= 42);
            const tray = findChild(panel, "smartShapeTray_favorites");
            tryVerify(() => tray && tray.height >= 38 && tray.visible);
            verify(waitForRendering(source));
            const from = source.mapToItem(panel, source.width / 2, source.height / 2);
            const to = target.mapToItem(panel, target.width / 2, target.height / 2);
            mousePress(panel, from.x, from.y, Qt.LeftButton);
            mouseMove(panel, from.x + 12, from.y, 0, Qt.LeftButton);
            mouseMove(panel, to.x, to.y, 0, Qt.LeftButton);
            tryCompare(panel, "shapeDropId", "crescendo");
            tryCompare(target, "previewIndex", 1);
            tryVerify(() => target.previewX === -target.tileWidth);
            compare(store.writes, 0);
            compare(panel.chosen, "trill");
            mouseRelease(panel, to.x, to.y, Qt.LeftButton);
            tryCompare(store, "writes", 1);
            compare(store.saved.smartShapeFavorites, ["trill", "crescendo", "slur"]);
            compare(store.saved.smartShapeChoice, "trill");
            compare(store.saved.other, "preserved");

            const movedTile = findChild(panel, "favorite_slur");
            verify(movedTile);
            const moved = movedTile.mapToItem(panel, movedTile.width / 2, movedTile.height / 2);
            mousePress(panel, moved.x, moved.y, Qt.LeftButton);
            mouseMove(panel, moved.x - 12, moved.y, 0, Qt.LeftButton);
            mouseMove(panel, 5, 5, 0, Qt.LeftButton);
            mouseRelease(panel, 5, 5, Qt.LeftButton);
            compare(panel.shapeDropId, "");
            compare(store.writes, 1);
            const reopened = createTemporaryObject(inlinePicker, visualRoot);
            compare(reopened.favoriteIds, ["trill", "crescendo", "slur"]);
            compare(reopened.chosen, "trill");

            mouseClick(movedTile, movedTile.width / 2, movedTile.height / 2, Qt.RightButton);
            tryVerify(() => movedTile.contextPopup.isOpened);
            compare(store.writes, 1);
            movedTile.contextPopup.close();
            tryVerify(() => !movedTile.contextPopup.isOpened);

            mouseClick(movedTile, movedTile.width / 2, movedTile.height / 2, Qt.LeftButton);
            tryCompare(panel, "chosen", "slur");
            compare(store.writes, 2);
        }

        function test_inlineDragToMoreMovesOnlyTheFavorite() {
            store.saved = ({ smartShapeChoice: "trill", smartShapeFavorites: ["slur", "trill", "crescendo"] });
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const source = findChild(panel, "favorite_slur");
            const more = findChild(panel, "smartShapeMore");
            verify(source && more);
            tryVerify(() => source.width >= 42 && more.width >= 42);
            verify(waitForRendering(source));
            const from = source.mapToItem(panel, source.width / 2, source.height / 2);
            const to = more.mapToItem(panel, more.width / 2, more.height / 2);
            mousePress(panel, from.x, from.y, Qt.LeftButton);
            mouseMove(panel, from.x + 12, from.y, 0, Qt.LeftButton);
            mouseMove(panel, to.x, to.y, 0, Qt.LeftButton);
            tryCompare(panel, "shapeDropId", panel.transferTarget);
            compare(store.writes, 0);
            mouseRelease(panel, to.x, to.y, Qt.LeftButton);
            tryCompare(store, "writes", 1);
            compare(panel.favoriteIds, ["trill", "crescendo"]);
            compare(panel.chosen, "trill");
            more.clicked(null);
            const popup = findChild(panel, "smartShapeMorePopup");
            tryCompare(popup, "isOpened", true);
            verify(panel.moreIds.includes("slur"));
            popup.close();
        }

        function test_inlineDragMovesVisibleGroupsButNotFavorites() {
            store.saved = ({ smartShapeVisibleGroups: ["dynamics", "octave", "ornaments"] });
            const panel = createTemporaryObject(inlinePicker, visualRoot);
            verify(panel);
            const first = findChild(panel, "inlineGroupGrip_dynamics");
            const later = findChild(panel, "inlineGroupGrip_octave");
            const pinned = findChild(panel, "inlineGroupGrip_favorites");
            tryVerify(() => first && later && pinned && first.y >= 0);
            verify(!pinned.visible);
            verify(waitForRendering(first));
            const start = first.mapToItem(panel, first.width / 2, first.height / 2);
            const dest = later.mapToItem(panel, later.width / 2, later.height / 2);
            mousePress(panel, start.x, start.y, Qt.LeftButton);
            mouseMove(panel, dest.x, dest.y);
            tryCompare(panel, "draggedGroup", "dynamics");
            tryCompare(panel, "dropGroupId", "octave");
            mouseRelease(panel, dest.x, dest.y, Qt.LeftButton);
            compare(store.writes, 1);
            compare(store.saved.smartShapeVisibleGroups, ["octave", "dynamics", "ornaments"]);
            const reopened = createTemporaryObject(inlinePicker, visualRoot);
            compare(reopened.visibleGroups, ["octave", "dynamics", "ornaments"]);
        }

        function test_favorites_choice_and_compare_and_set() {
            const dialog = createTemporaryObject(picker, visualRoot);
            verify(dialog);
            const result = createTemporaryObject(spy, test, {target:dialog});
            compare(dialog.chosen, "slur");
            verify(dialog.favorites.indexOf("octave-below") >= 0);
            verify(dialog.favorites.indexOf("fifteenth-below") < 0);
            dialog.chosen = "fifteenth-below";
            dialog.flipFavorite(dialog.chosen);
            dialog.acceptSelection();
            compare(result.count, 1);
            compare(result.signalArguments[0][0], true);
            compare(store.saved.smartShapeChoice, "fifteenth-below");
            compare(store.saved.other, "preserved");
            verify(store.saved.smartShapeFavorites.indexOf("fifteenth-below") >= 0);
        }
        function test_more_visible_without_scroll_and_expands_on_keyboard() {
            const dialog = createTemporaryObject(picker, visualRoot);
            verify(dialog);
            const more = findChild(dialog, "smartShapeMore");
            const scroll = findChild(dialog, "smartShapeScroll");
            verify(more && scroll);
            tryVerify(() => more.visible && more.height > 0 && scroll.height > 0);
            const top = more.mapToItem(dialog, 0, 0).y;
            verify(top >= 0 && top + more.height <= scroll.mapToItem(dialog, 0, 0).y);
            compare(findChild(dialog, "more_fifteenth-below"), null);
            more.forceActiveFocus();
            tryVerify(() => more.activeFocus);
            keyClick(Qt.Key_Space);
            tryCompare(dialog, "showMore", true);
            verify(more.activeFocus);
            tryVerify(() => {
                const shape = findChild(dialog, "more_fifteenth-below");
                if (!shape || !shape.visible || shape.height <= 0) return false;
                const y = shape.mapToItem(scroll, 0, 0).y;
                return y >= 0 && y + shape.height <= scroll.height;
            });
            keyClick(Qt.Key_Space);
            tryCompare(dialog, "showMore", false);
            verify(more.activeFocus);
        }
        function test_italian_and_english_catalog_and_reorder() {
            const dialog = createTemporaryObject(picker, visualRoot);
            const cancel = findChild(dialog, "smartShapeCancel");
            const apply = findChild(dialog, "smartShapeUse");
            const more = findChild(dialog, "smartShapeMore");
            const earlier = findChild(dialog, "favoriteEarlier");
            const later = findChild(dialog, "favoriteLater");
            const position = findChild(dialog, "favoritePosition");
            const slur = findChild(dialog, "favorite_slur");
            compare(dialog.languageTag, Qt.locale().name);
            dialog.languageTag = "it_IT";
            compare(dialog.bundleDialogTitle, "Smart Shape: scegli una forma");
            compare(cancel.text, "Annulla");
            compare(apply.text, "Usa forma");
            compare(more.text, "Altro");
            compare(earlier.text, "Sposta prima");
            compare(later.text, "Sposta dopo");
            compare(slur.text, "Legatura di frase");
            verify(later.Accessible.description.includes("Usa forma"));
            more.clicked();
            compare(more.text, "Nascondi altre forme");
            later.forceActiveFocus();
            keyClick(Qt.Key_Space);
            tryCompare(position, "text", "2 di 13");
            verify(apply.mapToItem(dialog, 0, apply.height).y <= dialog.height);
            dialog.languageTag = "en_US";
            compare(dialog.bundleDialogTitle, "Smart Shape");
            compare(apply.text, "Use shape");
            compare(later.text, "Move later");
            compare(position.text, "2 of 13");
            dialog.languageTag = "fr_FR";
            compare(cancel.text, "Cancel");
            compare(dialog.chosen, "slur");
            compare(store.writes, 0);
        }


        function test_drag_favorite_stages_order_and_ignores_outside_drop() {
            store.saved = ({ smartShapeChoice: "slur", smartShapeFavorites: ["slur", "trill", "crescendo"] });
            const dialog = createTemporaryObject(picker, visualRoot);
            const grip = findChild(dialog, "favoriteGrip_slur");
            const target = findChild(dialog, "favorite_crescendo");
            tryVerify(() => grip && target && grip.width > 0 && grip.height >= 20 && target.width > 0
                      && target.mapToItem(dialog, 0, target.height / 2).y
                      > grip.mapToItem(dialog, 0, grip.height / 2).y + 10);
            const from = grip.mapToItem(dialog, grip.width / 2, grip.height / 2);
            const to = target.mapToItem(dialog, target.width / 2, target.height / 2);
            mousePress(dialog, from.x, from.y, Qt.LeftButton);
            mouseMove(dialog, to.x, to.y, 0, Qt.LeftButton);
            mouseRelease(dialog, to.x, to.y, Qt.LeftButton);
            tryCompare(dialog, "favorites", ["trill", "crescendo", "slur"]);
            compare(store.writes, 0);
            compare(dialog.chosen, "slur");

            const second = findChild(dialog, "favoriteGrip_slur");
            const moved = second.mapToItem(dialog, second.width / 2, second.height / 2);
            mousePress(dialog, moved.x, moved.y, Qt.LeftButton);
            mouseMove(dialog, 2, 2, 0, Qt.LeftButton);
            mouseRelease(dialog, 2, 2, Qt.LeftButton);
            compare(dialog.favorites, ["trill", "crescendo", "slur"]);
            compare(store.writes, 0);
            dialog.acceptSelection();
            compare(store.writes, 1);
            compare(store.saved.smartShapeFavorites, ["trill", "crescendo", "slur"]);
        }

        function test_order_keyboard_save_and_reopen() {
            store.saved = ({ other: "preserved", smartShapeChoice: "slur", smartShapeFavorites: ["slur", "trill", "crescendo"] });
            const dialog = createTemporaryObject(picker, visualRoot);
            dialog.languageTag = "en_US";
            const first = findChild(dialog, "favoriteEarlier");
            const later = findChild(dialog, "favoriteLater");
            const place = findChild(dialog, "favoritePosition");
            const accept = findChild(dialog, "smartShapeUse");
            verify(!first.enabled && later.enabled);
            compare(place.text, "1 of 3");
            later.forceActiveFocus();
            keyClick(Qt.Key_Space);
            tryCompare(place, "text", "2 of 3");
            compare(dialog.favorites, ["trill", "slur", "crescendo"]);
            compare(store.saved.smartShapeFavorites, ["slur", "trill", "crescendo"]);
            compare(store.writes, 0);
            keyClick(Qt.Key_Space);
            tryCompare(place, "text", "3 of 3");
            verify(first.activeFocus && !later.enabled);
            keyClick(Qt.Key_Space);
            tryCompare(place, "text", "2 of 3");

            accept.forceActiveFocus();
            keyClick(Qt.Key_Space);
            compare(store.writes, 1);
            compare(store.saved.smartShapeChoice, "slur");
            compare(store.saved.other, "preserved");
            dialog.visible = false;
            const reopened = createTemporaryObject(picker, visualRoot);
            compare(reopened.favorites, ["trill", "slur", "crescendo"]);
            compare(reopened.chosen, "slur");
        }

        function test_order_cancel_never_writes_and_more_cannot_move() {
            store.saved = ({ smartShapeChoice: "trill", smartShapeFavorites: ["slur", "trill", "crescendo"] });
            const dialog = createTemporaryObject(picker, visualRoot);
            const result = createTemporaryObject(spy, test, {target:dialog});
            dialog.languageTag = "en_US";
            const first = findChild(dialog, "favoriteEarlier");
            const later = findChild(dialog, "favoriteLater");
            const cancel = findChild(dialog, "smartShapeCancel");
            dialog.chosen = "fifteenth-below";
            verify(!first.enabled && !later.enabled);
            dialog.moveChosenFavorite(1);
            compare(dialog.favorites, ["slur", "trill", "crescendo"]);
            dialog.chosen = "trill";
            first.forceActiveFocus();
            keyClick(Qt.Key_Space);
            compare(dialog.favorites, ["trill", "slur", "crescendo"]);
            cancel.forceActiveFocus();
            keyClick(Qt.Key_Space);
            compare(result.signalArguments[0][0], false);
            compare(store.writes, 0);
            dialog.visible = false;
            const reopened = createTemporaryObject(picker, visualRoot);
            compare(reopened.favorites, ["slur", "trill", "crescendo"]);
        }

        function test_conflict_requires_another_choice() {
            const dialog = createTemporaryObject(picker, visualRoot);
            const result = createTemporaryObject(spy, test, {target:dialog});
            const newer = ["trill", "slur", "crescendo"];
            store.saved = ({ smartShapeFavorites: newer });
            store.allowSave = false;
            dialog.chosen = "trill";
            dialog.moveChosenFavorite(-1);
            dialog.acceptSelection();
            compare(result.count, 0);
            compare(dialog.chosen, "slur");
            verify(dialog.failed);
            compare(dialog.favorites, newer);
            compare(store.saved.smartShapeFavorites, newer);
            compare(store.writes, 0);
        }
    }
}
