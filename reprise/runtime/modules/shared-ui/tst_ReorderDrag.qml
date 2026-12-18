// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtTest

Item {
    id: demo
    width: 186
    height: 100
    property string source: ""
    property string destination: ""
    property int moves: 0

    Item { id: clipWindow; x: 8; y: 8; width: 94; height: 42 }

    Item {
        id: cellsGrid
        x: 8; y: 8; width: 144; height: 42
        Repeater {
            id: cells
            model: ["G", "F", "C3"]
            delegate: Rectangle {
                required property string modelData
                required property int index
                readonly property string orderKey: modelData
                x: index * 48
                width: 46
                height: 42
                color: "orange"
                PaletteReorderDrag {
                    grid: cellsGrid
                    viewport: clipWindow
                    repeater: cells
                    originId: parent.orderKey
                    onMoveRequested: function(origin, target) {
                        demo.source = origin
                        demo.destination = target
                        demo.moves += 1
                    }
                }
            }
        }
    }

    TestCase {
        id: testCase
        name: "PaletteReorderDrag"
        when: windowShown
        function init() {
            parent.moves = 0
            parent.source = ""
            parent.destination = ""
        }
        function test_click_is_not_a_reorder() {
            mouseClick(cellsGrid, 20, 20)
            compare(parent.moves, 0)
        }
        function test_drop_on_next_cell() {
            mouseDrag(cellsGrid, 20, 20, 48, 0, Qt.LeftButton)
            compare(parent.moves, 1)
            compare(parent.source, "G")
            compare(parent.destination, "F")
        }
        function test_drop_on_cell_beyond_visible_clip() {
            mouseDrag(cellsGrid, 20, 20, 96, 0, Qt.LeftButton)
            compare(parent.moves, 0)
        }
        function test_drop_outside_grid() {
            mouseDrag(cellsGrid, 20, 20, 48, 48, Qt.LeftButton)
            compare(parent.moves, 0)
        }
    }
}
