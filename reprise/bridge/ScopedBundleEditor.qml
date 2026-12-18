// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import Muse.Ui
import Muse.UiComponents
import Notation.PluginHost as PluginHost

StyledDialogView {
    id: root

    required property string ticket
    title: ""
    contentWidth: loader.item ? loader.item.implicitWidth : 560
    contentHeight: loader.item ? loader.item.implicitHeight : 470
    margins: 16
    resizable: loader.item?.bundleDialogResizable !== false

    // Keep the platform title bar; only remove its misleading maximize action
    // for dialogs whose minimum and maximum size are intentionally identical.
    function setFixedWindowControls() {
        if (resizable || !window) return
        const fixedFlags = (window.flags | Qt.CustomizeWindowHint | Qt.WindowTitleHint
                            | Qt.WindowSystemMenuHint | Qt.WindowCloseButtonHint | Qt.MSWindowsFixedSizeDialogHint)
                         & ~Qt.WindowMaximizeButtonHint
        if (window.flags !== fixedFlags) window.flags = fixedFlags
    }
    onWindowChanged: setFixedWindowControls()
    onResizableChanged: setFixedWindowControls()
    property bool shortcutNavigationGranted: false

    PluginHost.ScopedEditorOffer { id: offers }

    Loader {
        id: loader
        anchors.fill: parent
        // Basic controls in bundle editors inherit only this dialog's colors.
        palette.window: ui.theme.backgroundPrimaryColor
        palette.base: ui.theme.backgroundPrimaryColor
        palette.alternateBase: ui.theme.backgroundSecondaryColor
        palette.button: ui.theme.buttonColor
        palette.windowText: ui.theme.fontPrimaryColor
        palette.text: ui.theme.fontPrimaryColor
        palette.buttonText: ui.theme.fontPrimaryColor
        palette.placeholderText: ui.theme.fontPrimaryColor
        palette.brightText: ui.theme.fontPrimaryColor
        palette.highlight: ui.theme.accentColor
        palette.highlightedText: loader.accentText
        palette.light: ui.theme.backgroundSecondaryColor
        palette.midlight: ui.theme.backgroundSecondaryColor
        palette.mid: ui.theme.strokeColor
        palette.dark: ui.theme.backgroundSecondaryColor
        palette.shadow: ui.theme.strokeColor

        readonly property color accentText: {
            function luminanceChannel(v) {
                return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
            }
            const c = ui.theme.accentColor
            const l = 0.2126 * luminanceChannel(c.r) + 0.7152 * luminanceChannel(c.g) + 0.0722 * luminanceChannel(c.b)
            return l > 0.179 ? "black" : "white"
        }

        onStatusChanged: {
            if (status === Loader.Error)
                Qt.callLater(root.reject)
        }
    }

    Connections {
        target: loader.item
        ignoreUnknownSignals: true
        function onShortcutsRequested() {
            if (!root.shortcutNavigationGranted)
                return
            root.shortcutNavigationGranted = false
            root.ret = { errcode: 0, value: true }
            root.hide()
        }
        function onFinished(applied) {
            if (applied)
                root.accept()
            else
                root.reject()
        }
    }

    Component.onCompleted: {
        const offer = offers.take(ticket)
        if (!offer.source) {
            Qt.callLater(root.reject)
            return
        }
        // Optional view-owned display text, with the original offer title as fallback.
        title = Qt.binding(() => {
            const localized = loader.item && loader.item.bundleDialogTitle
            return typeof localized === "string" && localized.trim() && localized.length <= 160
                    ? localized : offer.title
        })
        const properties = offer.ports || { storage: offer.storage }
        if (offer.shortcutNavigationAvailable) {
            root.shortcutNavigationGranted = true
            properties.shortcutNavigationAvailable = true
        }
        if (offer.scoreEdits)
            properties.scoreEdits = offer.scoreEdits
        loader.setSource(offer.source, properties)
    }
}
