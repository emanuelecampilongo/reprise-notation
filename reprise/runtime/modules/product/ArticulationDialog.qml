// SPDX-License-Identifier: GPL-3.0-only
pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import Muse.Ui
import Muse.UiComponents

Item {
    id: root

    required property var tool
    required property var dialog
    readonly property var palette: tool?.articulationPalette ?? null
    readonly property var selectedIndex: palette?.activeIndex ?? null
    readonly property string selectedToolId: selectedIndex?.valid ? palette.toolId(selectedIndex) : ""
    readonly property string selectedGroupId: selectedIndex?.valid ? palette.groupId(selectedIndex) : ""
    readonly property var tempoInfo: tool?.expressionActive && selectedToolId.length
                                     ? tool.expressionTempoInfo(selectedGroupId, selectedToolId) : ({})
    readonly property bool editableTempo: typeof tempoInfo.bpm === "number"
    property string bpmDraft: ""
    readonly property real enteredBpm: Number(bpmDraft.trim().replace(",", "."))
    readonly property bool validBpm: !editableTempo || (/^\d+(?:[.,]\d+)?$/.test(bpmDraft.trim())
                                      && enteredBpm >= tempoInfo.min && enteredBpm <= tempoInfo.max)
    property bool applyFailed: false

    function resetBpm() {
        const bpm = tempoInfo.bpm
        bpmDraft = typeof bpm === "number" ? String(bpm).replace(".", ",") : ""
    }

    onTempoInfoChanged: resetBpm()
    Component.onCompleted: resetBpm()

    onSelectedToolIdChanged: applyFailed = false

    ColumnLayout {
        anchors.fill: parent
        spacing: 10

        SmartShapePanel {
            id: panel
            Layout.fillWidth: true
            Layout.fillHeight: true
            articulationMode: true
            palette: root.palette
            navigationSection: root.dialog.navigationSection
            navigationOrderStart: 0
        }

        NavigationPanel {
            id: dialogControls
            name: "ArticulationDialogControls"
            section: root.dialog.navigationSection
            order: 1
            direction: NavigationPanel.Horizontal
        }

        StyledTextLabel {
            Layout.fillWidth: true
            visible: root.applyFailed
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: root.tool.expressionActive
                  ? qsTrc("reprise/expression", "Could not apply the expression to the selection.")
                  : qsTrc("reprise/articulation", "Could not apply the articulation to the selection.")
        }

        RowLayout {
            visible: root.editableTempo
            Layout.fillWidth: true
            spacing: 8

            StyledTextLabel {
                text: qsTrc("reprise/expression", "Playback tempo (BPM)")
            }

            TextInputField {
                id: bpmInput
                Layout.preferredWidth: 76
                currentText: root.bpmDraft
                onTextEdited: function(value) { root.bpmDraft = value }
                navigation.panel: dialogControls
                navigation.column: 0

            }

            StyledTextLabel {
                visible: !root.validBpm
                text: root.editableTempo ? qsTrc("reprise/expression", "From %1 to %2").arg(root.tempoInfo.min).arg(root.tempoInfo.max) : ""
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            PopupButton {
                text: qsTrc("reprise/articulation", "Show groups")
                navigation.panel: dialogControls
                navigation.column: 1
                popupAnchorItem: root
                popupComponent: panel.groupVisibilityPopup
                onPopupOpened: panel.closeMore()
            }

            Item {
                Layout.fillWidth: true
            }

            FlatButton {
                text: qsTrc("global", "Cancel")
                navigation.panel: dialogControls
                navigation.column: 2
                onClicked: root.dialog.reject()
            }

            FlatButton {
                text: qsTrc("global", "OK")
                accentButton: true
                enabled: root.selectedToolId.length > 0 && root.selectedGroupId.length > 0 && root.validBpm
                navigation.panel: dialogControls
                navigation.column: 3
                onClicked: {
                    if (root.tool.applyArticulation(root.selectedGroupId, root.selectedToolId, root.editableTempo ? root.enteredBpm : 0)) {
                        root.dialog.accept();
                    } else {
                        root.applyFailed = true;
                    }
                }
            }
        }
    }
}
