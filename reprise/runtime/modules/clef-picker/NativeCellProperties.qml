// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import MuseScore.Palette as NativePalette

NativePalette.PaletteCellPropertiesDialog {
    objectName: "clefProperties"
    detached: true
    resizable: false

    onWindowChanged: {
        if (Qt.platform.os !== "windows" || !window) {
            return
        }

        // This detached Reprise dialog is fixed-size; leave the other native controls available.
        const fixedFlags = (window.flags | Qt.CustomizeWindowHint | Qt.WindowTitleHint
                            | Qt.WindowSystemMenuHint | Qt.WindowCloseButtonHint
                            | Qt.WindowMinimizeButtonHint | Qt.MSWindowsFixedSizeDialogHint)
                           & ~Qt.WindowMaximizeButtonHint
        if (window.flags !== fixedFlags) {
            window.flags = fixedFlags
        }
    }
}
