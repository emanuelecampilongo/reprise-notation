// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
import ".." as Metatools

Item {
    id: harness
    width: 575
    height: 480

    QtObject {
        id: port
        property int writes: 0
        function hasMarkRange() { return false }
        function canApplySelectedMark() { return true }
        function selectedTempoInfo() { return ({}) }
        function tempoBpmLimits() { return ({minimum: 10, maximum: 999}) }
        function applySelectedMark() { ++writes; return true }
    }
    QtObject {
        id: storage
        property int revision: 0
        property var settings: ({})
        property bool scored: false
        function read() { return {value: settings, revision: String(revision)} }
        function compareAndSet(expected, next) {
            if (String(revision) !== expected) return false
            settings = next
            ++revision
            return true
        }
    }

    Loader { id: picker; anchors.fill: parent }
    Component {
        id: articulation
        Metatools.ArticulationsPicker { scoreEdits: port; storage: harness.settingsStore }
    }
    Component {
        id: expression
        Metatools.ExpressionsPicker { scoreEdits: port; storage: harness.settingsStore }
    }
    readonly property alias settingsStore: storage

    TestCase {
        name: "MarksPaletteInteraction"
        when: windowShown

        function init() {
            storage.settings = ({})
            storage.revision = 0
            port.writes = 0
        }
        function cleanup() { picker.sourceComponent = null }

        function test_dragAndGroupCheckbox_data() {
            return [
                {tag: "Articulations", isArticulation: true,
                 from: "articulationTile_articulation:articStaccatoAbove",
                 to: "articulationTile_articulation:articAccentAbove",
                 origin: "articulation:articStaccatoAbove", destination: "articulation:articAccentAbove",
                 section: "articulation:-1:primary", bar: "articulationScrollbar",
                 showGroups: "articulationShowGroups", popup: "articulationGroupsPopup",
                 checkbox: "articulationGroupVisible_0", group: "0", field: "articulationHiddenGroups"},
                {tag: "Expressions", isArticulation: false,
                 from: "dynamic_pp", to: "dynamic_p", origin: "pp", destination: "p",
                 section: "expression:dynamic:primary", bar: "expressionScrollbar",
                 showGroups: "expressionShowGroups", popup: "expressionGroupsPopup",
                 checkbox: "expressionGroupVisible_dynamic", group: "dynamic", field: "expressionHiddenGroups"}
            ]
        }
        function test_dragAndGroupCheckbox(row) {
            picker.sourceComponent = row.isArticulation ? articulation : expression
            tryVerify(() => picker.item)
            const item = picker.item
            const from = findChild(item, row.from)
            const to = findChild(item, row.to)
            verify(from && to)
            tryVerify(() => from.width > 0 && to.width > 0)
            const destination = to.mapToItem(from, to.width / 2, to.height / 2)
            mouseDrag(from, from.width / 2, from.height / 2,
                      destination.x - from.width / 2, destination.y - from.height / 2, Qt.LeftButton)
            tryCompare(storage, "revision", 1)
            compare(storage.settings.pickerTileOrder[row.section].slice(0, 2), [row.destination, row.origin])
            compare(port.writes, 0)
            const bar = findChild(item, row.bar)
            verify(bar && bar.height > 100)
            const trigger = findChild(item, row.showGroups)
            const popup = findChild(item, row.popup)
            verify(trigger && popup)
            mouseClick(trigger)
            tryCompare(popup, "isOpened", true)
            const check = findChild(item, row.checkbox)
            verify(check)
            mouseClick(check)
            tryCompare(storage, "revision", 2)
            compare(storage.settings[row.field][row.group], true)
            compare(port.writes, 0)
            popup.close()
        }
    }
}
