// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick

// No application or extension identities: render an ordered prefix and expose
// its suffix to a menu. Action widths come from the actual control/theme.
Item {
    id: root
    property var actions: []
    required property real availableWidth
    property real spacing: 2
    property real overflowButtonWidth: 36
    required property Component actionComponent
    required property Component overflowComponent
    property int measurementVersion: 0

    readonly property int visibleCount: {
        const version = measurementVersion;
        const widths = [];
        for (let i = 0; i < delegates.count; i++) {
            const delegate = delegates.itemAt(i);
            widths.push(delegate && delegate.implicitWidth > 0 ? Math.ceil(delegate.implicitWidth) : Infinity);
        }
        let total = Math.max(0, widths.length - 1) * spacing;
        for (const width of widths) total += width;
        if (total <= availableWidth) return widths.length;
        let used = overflowButtonWidth;
        let count = 0;
        for (const width of widths) {
            if (used + spacing + width > availableWidth) break;
            used += spacing + width;
            count++;
        }
        return count;
    }

    readonly property var overflowActions: {
        const result = [];
        for (let i = visibleCount; i < actions.length; i++) result.push(actions[i]);
        return result;
    }

    implicitWidth: {
        const version = measurementVersion;
        let width = overflowActions.length ? overflowButtonWidth : 0;
        for (let i = 0; i < visibleCount; i++) {
            const delegate = delegates.itemAt(i);
            if (delegate) width += Math.ceil(delegate.implicitWidth);
        }
        const controls = visibleCount + (overflowActions.length ? 1 : 0);
        return width + Math.max(0, controls - 1) * spacing;
    }
    implicitHeight: row.implicitHeight
    width: implicitWidth
    height: implicitHeight

    Row {
        id: row
        spacing: root.spacing

        Repeater {
            id: delegates
            model: root.actions
            onItemAdded: root.measurementVersion++
            onItemRemoved: root.measurementVersion++
            delegate: Loader {
                id: actionLoader
                required property var modelData
                required property int index
                property var actionData: modelData
                property int actionIndex: index
                sourceComponent: root.actionComponent
                width: Math.ceil(implicitWidth)
                visible: index < root.visibleCount
                // Keep sizing even when the action is in the menu.
                onImplicitWidthChanged: root.measurementVersion++
            }
        }

        Loader {
            id: overflow
            objectName: "extensionOverflowControl"
            property var overflowActions: root.overflowActions
            active: overflowActions.length > 0
            visible: active
            width: root.overflowButtonWidth
            sourceComponent: root.overflowComponent
        }
    }
}
