// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import "PaletteOrder.js" as PaletteOrder

// Move only the visuals; the layout continues to expose stable drag slots.
Translate {
    required property int index
    required property int columns
    required property real cellWidth
    required property real cellHeight
    property int origin: -1
    property int destination: -1
    property bool insert: false
    readonly property int preview: PaletteOrder.previewIndex(index, origin, destination, insert)
    readonly property bool shifted: preview !== index
    readonly property bool sourceHidden: !insert && origin === index && destination >= 0 && origin !== destination
    x: (preview % columns - index % columns) * cellWidth
    y: (Math.floor(preview / columns) - Math.floor(index / columns)) * cellHeight
    Behavior on x { NumberAnimation { duration: 150 } }
    Behavior on y { NumberAnimation { duration: 150 } }
}
