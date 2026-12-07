// SPDX-License-Identifier: GPL-3.0-only

import QtQuick
import Muse.UiComponents
import Reprise.Product as Reprise

StyledDialogView {
    id: root

    title: contents.item?.timeSignature ? qsTrc("reprise/time", "Change Time Signature")
                                        : (contents.item?.keySignature ? qsTrc("reprise/key", "Change Key Signature") : qsTrc("reprise/clef", "Change Clef"))
    resizable: false
    margins: 16
    contentWidth: contents.item ? contents.item.implicitWidth : 384
    contentHeight: contents.item ? contents.item.implicitHeight : 48

    Reprise.ClefToolModel { id: bridge }

    Loader {
        id: contents
        width: parent.width
        height: root.contentHeight
        Component.onCompleted: {
            bridge.init()
            const model = bridge.picker()
            const path = bridge.pickerSource()
            if (model && path.toString().length > 0) {
                setSource(path, { pickerModel: model, dialog: root })
            }
        }
        onStatusChanged: {
            if (status === Loader.Error) {
                Qt.callLater(root.reject)
            }
        }
    }
}
