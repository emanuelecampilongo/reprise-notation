// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Clef

Item {
    width: 450
    height: 255
    QtObject {
        id: port
        property int count: 2
        property string requested: ""
        function clefContext() { return {staffGroup: "standard", currentClef: "C3"} }
        property string status: "internal-change"
        function clefMeasureCount() { return count }
        function changeSelectedClef(id) { requested = id; return status }
    }
    QtObject {
        id: store
        property var saved: ({useSelectedMeasures: false})
        function read() { return {revision: "test", value: saved}; }
        function compareAndSet(revision, value) {
            if (revision !== "test") return false;
            saved = value;
            return true;
        }
    }
    Clef.Picker { id: picker; anchors.fill: parent; scoreEdits: port; storage: store; languageTag: "it_IT" }
    SignalSpy { id: done; target: picker; signalName: "finished" }

    TestCase {
        name: "OneStaffClefRange"
        when: windowShown
        function test_preview_displaces_without_changing_saved_order() {
            const ids = picker.orderedPrimary.map(clef => clef.id)
            verify(ids.length >= 4)
            const saved = store.saved
            const first = findChild(picker, "clef_" + ids[0])
            const next = findChild(picker, "clef_" + ids[1])
            const before = next.mapToItem(picker, 0, 0)
            picker.previewClef(false, ids[0], ids[3])
            verify(first.previewSource)
            compare(first.opacity, 1) // Hidden only once a real drag has its snapshot.
            compare(picker.clefMenu(ids[0], false).map(action => action.id), ["transfer", "properties"])
            compare(picker.primaryGap, 3)
            compare(picker.visualIndex(false, 1), 0)
            tryVerify(() => next.mapToItem(picker, 0, 0).x < before.x)
            compare(store.saved, saved)
            compare(picker.orderedPrimary.map(clef => clef.id), ids)
            picker.previewClef(false, ids[0], "")
            tryVerify(() => next.mapToItem(picker, 0, 0).x === before.x)

            picker.previewClef(true, picker.orderedExtras[0].id, picker.transferToGrid + ids[1])
            compare(picker.primaryGap, 1)
            compare(picker.visualIndex(false, 0), 0)
            compare(picker.visualIndex(false, 1), 2)
            tryVerify(() => next.mapToItem(picker, 0, 0).x > before.x)
            compare(store.saved, saved)
            picker.previewClef(true, picker.orderedExtras[0].id, "")
            tryVerify(() => next.mapToItem(picker, 0, 0).x === before.x)
        }
        function test_range_choice_and_error_keep_footer_usable() {
            const bass = findChild(picker, "clef_F")
            const descanto = findChild(picker, "clef_C3")
            const ok = findChild(picker, "clefApply")
            const cancel = findChild(picker, "clefCancel")
            compare(picker.bundleDialogTitle, "Cambia chiave")
            compare(picker.measureCount, 2)
            compare(bass.text, "Chiave di basso")
            verify(descanto.selectedTile)
            compare(picker.choices.length, 37)
            verify(!findChild(picker, "clef_TAB"))
            const more = findChild(picker, "clefMore")
            const popup = findChild(picker, "clefMorePopup")
            verify(!popup.isOpened)
            const pos = bass.mapToItem(picker, 0, 0)
            more.clicked(null)
            tryCompare(popup, "isOpened", true)
            const variant = findChild(picker, "extraClef_G15mb")
            verify(variant.visible && variant.enabled)
            verify(!findChild(picker, "extraClef_TAB"))
            compare(bass.mapToItem(picker, 0, 0), pos)
            more.clicked(null)
            tryCompare(popup, "isOpened", false)
            mouseClick(bass)
            mouseClick(cancel, cancel.width / 2, cancel.height - 2)
            compare(port.requested, "")
            compare(done.signalArguments[0][0], false)
            done.clear()
            mouseClick(ok, ok.width / 2, ok.height - 2)
            compare(port.requested, "F")
            compare(done.count, 0)
            tryVerify(() => findChild(picker, "clefStatus").text.includes("contengono"))
            verify(ok.mapToItem(picker, 0, ok.height).y <= picker.height)
            port.status = "applied"
            mouseClick(ok, ok.width / 2, ok.height - 2)
            compare(done.signalArguments[0][0], true)
            port.count = 1
            verify(bass.enabled)
            more.clicked(null)
            tryCompare(popup, "isOpened", true)
            findChild(picker, "extraClef_G15mb").clicked(null)
            const use = findChild(picker, "clefExtraUse")
            port.status = "unsupported"
            use.clicked(null)
            compare(port.requested, "G15mb")
            compare(done.count, 1)
            verify(popup.isOpened)
            compare(store.saved.pinnedClefs, undefined)
            port.status = "applied"
            use.clicked(null)
            tryCompare(popup, "isOpened", false)
            compare(done.count, 2)
            compare(done.signalArguments[1][0], true)
            compare(store.saved.pinnedClefs, undefined)
            more.clicked(null)
            tryCompare(popup, "isOpened", true)
            findChild(picker, "extraClef_G15mb").clicked(null)
            findChild(picker, "clefExtraAdd").clicked(null)
            verify(popup.isOpened)
            compare(store.saved.pinnedClefs, ["G15mb"])
            compare(store.saved.useSelectedMeasures, false)
            verify(findChild(picker, "clef_G15mb").visible)
            picker.openProperties("G15mb")
            tryCompare(findChild(picker, "clefProperties"), "isOpened", true)
            const cancelled = picker.propertiesDialog
            cancelled.close()
            tryCompare(picker, "propertiesDialog", null)
            compare(store.saved.clefCellProperties, undefined)
            picker.openProperties("G15mb")
            const editor = picker.propertiesDialog
            tryCompare(editor, "isOpened", true)
            editor.draftAccepted({name: "Ottava (anteprima)", scale: 1.25, xOffset: 3, yOffset: -4, drawStaff: false})
            editor.hide()
            tryCompare(picker, "propertiesDialog", null)
            compare(store.saved.clefCellProperties.G15mb.xOffset, 3)
            compare(store.saved.clefCellProperties.G15mb.yOffset, -4)
            compare(findChild(picker, "clef_G15mb").text, "Ottava (anteprima)")
            compare(store.saved.clefCellProperties.G15mb.scale, 1.25)
            compare(port.requested, "G15mb") // display properties never edit the score
            picker.removeFromGrid("G15mb")
            verify(!findChild(picker, "clef_G15mb"))
            compare(store.saved.hiddenClefs, ["G15mb"])
            const primaryBefore = picker.orderedPrimary.map(clef => clef.id)
            picker.moveClef(true, "G15mb", picker.transferToGrid + "G")
            compare(picker.orderedPrimary[0].id, "G15mb")
            picker.moveClef(false, "G15mb", picker.transferToMore)
            compare(picker.orderedPrimary.map(clef => clef.id), primaryBefore)
            compare(port.requested, "G15mb") // transfers never edit the score
            compare(store.saved.useSelectedMeasures, false)
            picker.clefContext = {staffGroup: "tablature", currentClef: "TAB4"}
            compare(picker.primaryClefs.map(clef => clef.id), ["TAB", "TAB4"])
            compare(picker.extras.map(clef => clef.id), ["TAB2", "TAB4_SERIF"])
            port.count = 0
            verify(!ok.enabled)
        }
    }
}
