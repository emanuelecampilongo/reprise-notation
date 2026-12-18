import QtQuick
import QtTest
import "." as P
Item {
    id: root
    width: 280; height: 150
    property int moves: 0
    property string moveTarget: ""
    property int from: -1
    property int to: -1
    property bool inserting: false
    Item {
        id: previewGrid
        width: 144; height: 48
        Repeater {
            id: cells
            model: ["A", "B", "C"]
            Rectangle {
                id: tile
                required property string modelData
                required property int index
                readonly property string orderKey: modelData
                x: index * 48; width: 48; height: 48
                readonly property bool ghostActive: drag.ghostVisible
                opacity: shifts.sourceHidden && ghostActive ? 0 : 1
                transform: P.PalettePreviewShift {
                    id: shifts
                    index: tile.index
                    columns: 3
                    cellWidth: 48
                    cellHeight: 48
                    origin: root.from
                    destination: root.to
                    insert: root.inserting
                }
                P.PaletteReorderDrag {
                    id: drag
                    grid: previewGrid
                    repeater: cells
                    originId: tile.orderKey
                    onDropPreview: destination => {
                        root.from = destination ? tile.index : -1
                        root.to = ["A", "B", "C"].indexOf(destination)
                    }
                    onMoveRequested: (origin, destination) => {
                        root.moves++
                        root.moveTarget = destination
                    }
                }
            }
        }
    }
    TestCase {
        name: "LivePalettePreview"
        when: windowShown
        function init() {
            root.from = -1; root.to = -1; root.inserting = false; root.moves = 0
            tryVerify(() => cells.itemAt(1).mapToItem(previewGrid, 0, 0).x === 48)
        }
        function test_actualDragCanRearrangeBeforeReleaseAndStillHitOriginalSlot() {
            mousePress(previewGrid, 24, 24)
            mouseMove(previewGrid, 62, 24, 30)
            mouseMove(previewGrid, 120, 24, 30)
            tryVerify(() => cells.itemAt(1).mapToItem(previewGrid, 0, 0).x === 0)
            compare(root.moves, 0)
            tryCompare(cells.itemAt(0), "ghostActive", true)
            compare(cells.itemAt(0).opacity, 0)
            mouseRelease(previewGrid, 120, 24)
            compare(root.moves, 1)
            compare(root.moveTarget, "C")
            tryCompare(cells.itemAt(0), "ghostActive", false)
        }
        function test_previewReservesInsertionSlotWithoutCommit() {
            root.inserting = true; root.to = 1
            tryVerify(() => cells.itemAt(1).mapToItem(previewGrid, 0, 0).x === 96)
            tryVerify(() => cells.itemAt(2).mapToItem(previewGrid, 0, 0).y === 48)
            compare(root.moves, 0)
            root.to = -1
            tryVerify(() => cells.itemAt(1).mapToItem(previewGrid, 0, 0).x === 48)
        }
    }
}
