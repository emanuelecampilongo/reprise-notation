// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import Muse.Ui
import Notation.PluginHost as PluginHost

Rectangle {
    id: root
    property string ticket: ""
    property bool showInternalHeader: true
    property alias panelTitle: heading.text
    signal closeRequested()
    color: ui.theme.backgroundPrimaryColor
    border.color: ui.theme.strokeColor

    readonly property color accentText: {
        function linear(v) {
            return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        }
        const c = ui.theme.accentColor
        const l = 0.2126 * linear(c.r) + 0.7152 * linear(c.g) + 0.0722 * linear(c.b)
        return l > 0.179 ? "black" : "white"
    }

    function load(next) {
        if (next === ticket) return
        ticket = next
        editor.source = ""
        if (!next) return
        const offer = offers.take(next)
        if (!offer.source || !offer.ports || !offer.ports.panelStorage) {
            Qt.callLater(root.closeRequested)
            return
        }
        heading.text = offer.title
        const initial = {storage: offer.ports.panelStorage}
        if (offer.ports.stockPalettes) initial.stockPalettes = offer.ports.stockPalettes
        editor.setSource(offer.source, initial)
    }

    PluginHost.ScopedEditorOffer { id: offers }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        RowLayout {
            visible: root.showInternalHeader
            Layout.fillWidth: true
            Label {
                id: heading
                Layout.fillWidth: true
                color: ui.theme.fontPrimaryColor
                elide: Text.ElideRight
                font.bold: true
            }
            ToolButton {
                text: "×"
                Accessible.name: qsTr("Close extension panel")
                palette.button: ui.theme.buttonColor
                palette.buttonText: ui.theme.fontPrimaryColor
                palette.highlight: ui.theme.accentColor
                palette.highlightedText: root.accentText
                onClicked: root.closeRequested()
            }
        }
        Loader {
            id: editor
            Layout.fillWidth: true
            Layout.fillHeight: true
            palette.window: ui.theme.backgroundPrimaryColor
            palette.base: ui.theme.backgroundPrimaryColor
            palette.button: ui.theme.buttonColor
            palette.windowText: ui.theme.fontPrimaryColor
            palette.text: ui.theme.fontPrimaryColor
            palette.buttonText: ui.theme.fontPrimaryColor
            palette.alternateBase: ui.theme.backgroundSecondaryColor
            palette.highlight: ui.theme.accentColor
            palette.highlightedText: root.accentText
            palette.mid: ui.theme.strokeColor
            palette.light: ui.theme.backgroundSecondaryColor
            palette.dark: ui.theme.backgroundSecondaryColor
            onStatusChanged: {
                if (status === Loader.Error)
                    Qt.callLater(root.closeRequested)
            }
        }
    }

    Connections {
        target: editor.item
        ignoreUnknownSignals: true
        function onFinished(applied) {
            if (!applied) root.closeRequested()
        }
    }
}
