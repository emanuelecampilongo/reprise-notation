// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound

import QtQuick
import Muse.UiComponents
import Reprise.Product as Reprise

StyledDialogView {
    id: root

    objectName: "ArticulationDialog"
    title: bridge.expressionActive ? qsTrc("reprise/expression", "Select Expression")
                                   : qsTrc("reprise/articulation", "Select Articulation")
    resizable: true
    margins: 16
    contentWidth: 536
    contentHeight: 420

    Reprise.ClefToolModel {
        id: bridge
    }

    Loader {
        id: contents
        anchors.fill: parent

        Component.onCompleted: {
            bridge.init();
            const source = bridge.articulationSource();
            if (source.toString().length > 0) {
                setSource(source, { tool: bridge, dialog: root });
            } else {
                Qt.callLater(root.reject);
            }
        }

        onStatusChanged: {
            if (status === Loader.Error) {
                Qt.callLater(root.reject);
            }
        }
    }
}
