// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Window

// The selection control remains the parent tile. The handler only commits when an
// exclusive drag ends over another live tile from the same Repeater.
DragHandler {
    id: handler
    required property Item grid
    property Item viewport: null
    required property var repeater
    required property string originId
    property string hoveredId: ""
    property var externalTarget: null
    property var localTarget: null
    property var dragGhost: null
    property int dragGeneration: 0
    readonly property bool ghostVisible: dragGhost !== null && dragGhost.visible
    signal moveRequested(string origin, string destination)
    signal dropPreview(string destination)
    target: null
    acceptedButtons: Qt.LeftButton
    dragThreshold: 7

    // A noninteractive window lets the tile follow the pointer across More
    // and the main picker, which can be distinct windows.
    property Component ghostComponent: Component {
        Window {
            id: ghost
            required property var capture
            color: "transparent"
            flags: Qt.ToolTip | Qt.FramelessWindowHint | Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
            Image {
                anchors.fill: parent
                source: ghost.capture.url
            }
        }
    }

    function positionGhost() {
        if (!dragGhost || !parent) return
        const point = centroid.scenePosition
        const global = parent.mapToGlobal(parent.mapFromItem(null, point.x, point.y))
        dragGhost.x = Math.round(global.x - dragGhost.width / 2)
        dragGhost.y = Math.round(global.y - dragGhost.height / 2)
    }

    onActiveChanged: {
        const generation = ++dragGeneration
        if (!active) {
            if (dragGhost) {
                dragGhost.visible = false
                dragGhost.destroy()
                dragGhost = null
            }
            return
        }

        const tile = parent
        if (!tile || !tile.Window.window || tile.width <= 0 || tile.height <= 0) return
        // Keep the original visible until its snapshot exists.
        tile.grabToImage(result => {
            if (!active || generation !== dragGeneration || !result.url) return
            dragGhost = ghostComponent.createObject(handler, {
                transientParent: tile.Window.window,
                width: Math.max(1, Math.round(tile.width)),
                height: Math.max(1, Math.round(tile.height)),
                capture: result
            })
            if (!dragGhost) return
            positionGhost()
            dragGhost.visible = true
        })
    }

    function pointerTarget(position) {
        if (!grid) return ""
        const external = externalTarget ? externalTarget(position) : ""
        if (external) return external
        if (viewport && !viewport.contains(viewport.mapFromItem(null, position.x, position.y))) return ""
        const point = grid.mapFromItem(null, position.x, position.y)
        if (!grid.contains(point)) return ""
        if (localTarget) return localTarget(point)
        for (let i = 0; i < repeater.count; ++i) {
            const cell = repeater.itemAt(i)
            if (!cell || !cell.visible || !cell.orderKey || cell.orderKey === originId) continue
            // A visual Translate must not move the hit target during a drag.
            const local = cell.parent === grid ? Qt.point(point.x - cell.x, point.y - cell.y)
                                               : cell.mapFromItem(grid, point.x, point.y)
            if (cell.contains(local)) return cell.orderKey
        }
        return ""
    }

    onActiveTranslationChanged: {
        if (!active) return
        positionGhost()
        hoveredId = pointerTarget(centroid.scenePosition)
        dropPreview(hoveredId)
    }
    onGrabChanged: function(transition, point) {
        if (transition === PointerDevice.UngrabExclusive) {
            // End position is platform-defined after release. Resolve it from
            // the actual released point, not from stale motion.
            const to = pointerTarget(point.scenePosition)
            hoveredId = ""
            dropPreview("")
            if (to) moveRequested(originId, to)
        } else if (transition === PointerDevice.CancelGrabExclusive) {
            hoveredId = ""
            dropPreview("")
        }
    }
}
