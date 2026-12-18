// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest
Item {
    width: 690; height: 514
    QtObject {
        id: port
        property int writes: 0
        property var state: ({})
        property int count: 1
        property string jumpStatus: "invalid-references"
        function navigationMarkAvailability(kind, preset) { return kind === "marker" ? "available" : jumpStatus }
        function insertSelectedNavigationMark(kind, preset) { writes++; requested = kind+":"+preset; return "available" }
        property string place: "available"
        property bool acceptNewEnding: true
        function meterMeasureCount() { return count }
        function selectedVoltaPlacement() { return place }
        function insertSelectedVolta(passes, open, label) { writes++; requested = passes.join(",")+":"+open+":"+label; return acceptNewEnding }
        property bool supportsBoundaries: false
        property bool acceptBoundaries: true
        function canSetSelectedRepeatBoundaries(before, end, after) { return supportsBoundaries && end && !after }
        function selectedRepeatPlayCount() { return 3 }
        function setSelectedRepeatBoundariesWithCount(before, end, after, plays) {
            writes++; requested = before+":"+end+":"+after+":"+plays; return acceptBoundaries
        }
        property string requested: ""
        property bool supportsPair: false
        function canCreatePairedEndings() { return supportsPair }
        function createPairedEndings() { writes++; requested = "pair"; return true }
        function repeatEndingState() { return state }
        function setRepeatEnding(n, open, label) { writes++; requested = n+":"+open+":"+label; return true }
    }
    Loader {
        id: picker
        anchors.fill: parent
        function open() {
            setSource("", {})
            setSource(Qt.resolvedUrl("../Picker.qml"),
                      { storage: ({}), scoreEdits: port, languageTag: "en" })
        }
    }
    SignalSpy { id: done; target: picker.item; signalName: "finished" }
    TestCase {
        name: "VoltaInitialPreset"
        when: windowShown
        function button(root, text) {
            if (root.text === text) return root
            for (const child of root.children) {
                const found = button(child, text)
                if (found) return found
            }
            return null
        }
        function test_boundarySelectionAndCancel() {
            port.state = {}
            port.writes = 0
            port.supportsBoundaries = true
            picker.open()
            tryVerify(() => button(picker.item, "Create a simple repeat") !== null)
            compare(button(picker.item, "Create a simple repeat").graphic, "both")
            verify(!button(picker.item, "Start repeat").enabled)
            verify(!button(picker.item, "End and start repeat").enabled)
            verify(!button(picker.item, "OK").enabled)
            button(picker.item, "Create a simple repeat").clicked()
            button(picker.item, "Cancel").clicked()
            compare(port.writes, 0)
            picker.open()
            button(picker.item, "Create a simple repeat").clicked()
            port.acceptBoundaries = false
            button(picker.item, "OK").clicked()
            verify(picker.item.failed)
            compare(port.requested, "true:true:false:3")
            port.acceptBoundaries = true
            button(picker.item, "End repeat").clicked()
            const plays = findChild(picker.item, "repeatPlayCount")
            verify(plays.visible)
            compare(plays.currentValue, 3)
            compare(plays.minValue, 2)
            compare(plays.maxValue, 99)
            plays.valueEdited(100)
            compare(plays.currentValue, 3)
            plays.increment()
            compare(plays.currentValue, 4)
            button(picker.item, "OK").clicked()
            compare(port.requested, "false:true:false:4")
            compare(port.writes, 2)
            picker.item.languageTag = "it_IT"
            compare(picker.item.bundleDialogTitle, "Ripetizioni")
            verify(button(picker.item, "Fine ritornello"))
            port.supportsBoundaries = false
        }

        function test_pairPresetCommitsOnlyOnOK() {
            port.state = {}
            port.count = 1
            port.supportsBoundaries = true
            port.supportsPair = true
            port.writes = 0
            picker.open()
            let pair = findChild(picker.item, "repeatPairPreset")
            verify(pair.enabled)
            pair.clicked()
            verify(picker.item.pairingEndings)
            button(picker.item, "Cancel").clicked()
            compare(port.writes, 0)
            picker.open()
            pair = findChild(picker.item, "repeatPairPreset")
            pair.clicked()
            verify(button(picker.item, "OK").enabled)
            button(picker.item, "OK").clicked()
            compare(port.writes, 1)
            compare(port.requested, "pair")
            port.supportsPair = false
            port.supportsBoundaries = false
        }

        function test_createNumberedEnding() {
            port.state = {}
            port.count = 2
            port.place = "available"
            port.writes = 0
            picker.open()
            verify(picker.item.creatingEnding)
            const field = findChild(picker.item, "voltaPasses")
            const checked = findChild(picker.item, "voltaOpen")
            const ok = button(picker.item, "OK")
            verify(ok.enabled)
            button(picker.item, "Cancel").clicked()
            compare(port.writes, 0)
            field.currentText = "2, 2"
            verify(!ok.enabled)
            field.currentText = "100"
            verify(!ok.enabled)
            field.currentText = "3, 1"
            verify(ok.enabled)
            waitForRendering(picker.item)
            mouseClick(checked)
            verify(checked.checked)
            port.acceptNewEnding = false
            ok.clicked()
            verify(findChild(picker.item, "voltaError").visible)
            waitForRendering(picker.item)
            verify(ok.mapToItem(picker.item, 0, ok.height).y <= picker.item.height)
            compare(port.requested, "1,3:true:1., 3.")
            port.acceptNewEnding = true
            ok.clicked()
            compare(port.writes, 2)
            port.place = "overlap"
            picker.open()
            verify(picker.item.creatingEnding)
            verify(!button(picker.item, "OK").enabled)
            port.count = 1
            port.place = "available"
        }

        function test_thirdEndingPresetUsesSameTransactionAsCustomEnding() {
            port.state = {}
            port.count = 1
            port.place = "available"
            port.supportsBoundaries = true
            port.acceptNewEnding = true
            port.writes = 0
            picker.open()
            const item = picker.item
            const preset = findChild(item, "repeatNewEnding-3-open")
            verify(preset && preset.enabled)
            waitForRendering(picker.item)
            mouseClick(preset)
            const ok = button(item, "OK")
            verify(ok.enabled)
            compare(port.writes, 0)
            ok.clicked()
            compare(port.requested, "3:true:3.")
            compare(port.writes, 1)
            port.supportsBoundaries = false
        }

        function test_italianNumberedEndingCaptionStaysInsideItsTile() {
            port.state = {}
            port.count = 1
            port.place = "available"
            port.supportsBoundaries = true
            picker.open()
            const item = picker.item
            item.languageTag = "it_IT"
            const tile = findChild(item, "repeatNewEnding-2-closed")
            verify(tile && tile.visible)
            const label = findChild(tile, "repeatTileCaption")
            verify(label && label.text === "Seconda volta, chiusa")
            compare(tile.text, "Seconda volta, chiusa")
            verify(!label.visible)
            tryVerify(() => tile.height >= 48)
            port.supportsBoundaries = false
        }

        function test_catalogSectionsAreStaticAndComplete() {
            port.state = {}
            port.count = 1
            port.supportsBoundaries = true
            picker.open()
            const item = picker.item
            const header = findChild(item, "repeatNavigationSection")
            const grid = findChild(item, "repeatNavigationGrid")
            verify(header && grid)
            tryVerify(() => header.visible && grid.visible)
            compare(typeof header.clicked, "undefined")
            compare(item.navigationOptions.length, 21)
            compare(new Set(item.navigationOptions.map(option => option.id)).size, 21)
            compare(item.repeatTiles.length, 12)
            port.supportsBoundaries = false
        }

        function test_customDialogPreservesSelectionOnDismissAndCommitsOnlyOnSuccess() {
            port.state = {}
            port.count = 1
            port.place = "available"
            port.supportsBoundaries = true
            port.writes = 0
            picker.open()
            const item = picker.item
            const preset = findChild(item, "repeatNewEnding-3-open")
            const custom = findChild(item, "repeatCustomEnding")
            const modal = item.customEndingDialog
            verify(preset && custom && modal)
            waitForRendering(picker.item)
            mouseClick(preset)
            verify(preset.checked)
            done.clear()

            custom.clicked()
            tryVerify(() => modal.visible)
            verify(preset.checked)
            const cancel = findChild(modal.contentItem, "repeatCustomEndingCancel")
            const ok = findChild(modal.contentItem, "repeatCustomEndingOK")
            const field = findChild(modal.contentItem, "customVoltaPasses")
            verify(cancel && ok && field)
            cancel.clicked()
            tryVerify(() => !modal.visible)
            verify(preset.checked)
            compare(port.writes, 0)
            compare(done.count, 0)

            custom.clicked()
            tryVerify(() => modal.visible)
            modal.close()
            tryVerify(() => !modal.visible)
            verify(preset.checked)
            compare(port.writes, 0)
            compare(done.count, 0)

            custom.clicked()
            tryVerify(() => modal.visible)
            field.currentText = "2,2"
            verify(!ok.enabled)
            field.currentText = "3,1"
            verify(ok.enabled)
            port.acceptNewEnding = false
            ok.clicked()
            compare(port.writes, 1)
            verify(modal.visible)
            verify(findChild(modal.contentItem, "customVoltaError").visible)
            compare(done.count, 0)
            port.acceptNewEnding = true
            ok.clicked()
            tryVerify(() => !modal.visible)
            compare(port.requested, "1,3:false:1., 3.")
            compare(port.writes, 2)
            compare(done.count, 1)
            compare(done.signalArguments[0][0], true)
            port.supportsBoundaries = false
        }

        function test_navigationRequiresResolvedReferences() {
            port.state = {}
            port.supportsBoundaries = true
            port.writes = 0
            port.jumpStatus = "invalid-references"
            picker.open()
            const item = picker.item
            const preset = findChild(item, "repeatNavigationTile-ds-coda")
            const ok = button(item, "OK")
            verify(!item.placingNavigation)
            tryVerify(() => preset.visible)
            const grid = findChild(item, "repeatNavigationGrid")
            const segno = findChild(item, "repeatNavigationTile-segno")
            verify(grid && segno)
            compare(preset.parent, grid)
            compare(segno.parent, grid)
            compare(segno.height, preset.height)
            compare(preset.option.artId, "dsalcoda")
            compare(preset.text, "D.S. al Coda")
            waitForRendering(picker.item)
            mouseClick(preset)
            verify(item.placingNavigation)
            verify(preset.checked)
            compare(item.navigationChoice.id, "ds-coda")
            verify(ok.mapToItem(item, 0, ok.height).y <= item.height)
            verify(!ok.enabled)
            verify(findChild(item, "repeatNavigationStatus").text.includes("unique"))
            ok.clicked()
            compare(port.writes, 0)
            port.jumpStatus = "available"
            verify(ok.enabled)
            ok.clicked()
            compare(port.requested, "jump:ds-coda")
            port.supportsBoundaries = false
        }

        function test_reopen() {
            port.writes = 0
            port.state = { passes: [2], hook: "open", label: "2." }
            picker.open()
            tryCompare(picker, "status", Loader.Ready)
            const item = picker.item
            compare(item.selected, 3)
            const open = button(item,"Second ending, open")
            verify(open.checked)
            compare(open.graphic, "volta")
            compare(port.writes,0)
            done.clear()
            button(item,"OK").clicked()
            compare(done.count,1)
            compare(port.writes,0)
        }
        function test_custom_data() {
            return [
                { state: { passes:[1,2], hook:"open", label:"1,2." } },
                { state: { passes:[4], hook:"closed", label:"4." } },
                { state: { passes:[1], hook:"other", label:"1." } },
                { state: { passes:[1], hook:"closed", label:"Custom" } }
            ]
        }
        function test_custom(row) {
            port.writes=0
            port.state=row.state
            picker.open()
            tryCompare(picker, "status", Loader.Ready)
            const item=picker.item
            const ok=button(item,"OK")
            compare(item.selected,-1)
            verify(!ok.enabled)
            ok.clicked()
            compare(port.writes,0)
            button(item,"Cancel").clicked()
            compare(port.writes,0)
            button(item,"First ending, closed").clicked()
            verify(ok.enabled)
            ok.clicked()
            compare(port.writes,1)
            compare(port.requested,"1:false:1.")
        }
    }
}
