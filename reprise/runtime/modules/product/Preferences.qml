// SPDX-License-Identifier: GPL-3.0-only

import QtQuick

import Muse.Ui
import Muse.UiComponents
import MuseScore.Preferences
import Reprise.Product as Reprise

PreferencesPage {
    id: root

    property var persisted: ({})
    property bool applyReprisePreset: false
    property bool panelEnabled: true
    property bool clefEnabled: true
    property bool hideClefs: true
    property bool finaleClef: true
    property bool keyEnabled: true
    property bool hideKeys: true
    property bool finaleKey: true
    property bool keyNaturals: true
    property bool keyDoubleBarline: true
    property bool timeEnabled: true
    property bool hideTimes: true
    property bool finaleTime: true
    property bool smartEnabled: true
    property bool hideShapes: true
    property bool articulationEnabled: true
    property bool hideArticulations: true
    property bool expressionEnabled: true
    property bool hideExpressions: true
    property bool repeatEnabled: true
    property bool hideRepeats: true
    property bool repeatContextMenu: true
    readonly property bool effectiveClef: panelEnabled && clefEnabled
    readonly property bool effectiveKey: panelEnabled && keyEnabled
    readonly property bool effectiveTime: panelEnabled && timeEnabled
    readonly property bool effectiveSmart: panelEnabled && smartEnabled
    readonly property bool effectiveArticulation: panelEnabled && articulationEnabled
    readonly property bool effectiveExpression: panelEnabled && expressionEnabled
    readonly property bool effectiveRepeat: panelEnabled && repeatEnabled
    property string errorMessage: ""

    Reprise.PreferencesModel {
        id: model
    }

    Component.onCompleted: {
        persisted = model.load()
        panelEnabled = persisted.panel
        clefEnabled = persisted.button
        hideClefs = persisted.hidePalette
        finaleClef = persisted.finale
        keyEnabled = persisted.keyButton
        hideKeys = persisted.hideKeys
        finaleKey = persisted.finaleKey
        keyNaturals = persisted.keyNaturals
        keyDoubleBarline = persisted.keyDoubleBarline
        timeEnabled = persisted.timeButton
        hideTimes = persisted.hideTimes
        finaleTime = persisted.finaleTime
        smartEnabled = persisted.smartButton
        hideShapes = persisted.hideShapes
        articulationEnabled = persisted.articulationButton
        hideArticulations = persisted.hideArticulations
        expressionEnabled = persisted.expressionButton
        hideExpressions = persisted.hideExpressions
        repeatEnabled = persisted.repeatButton
        hideRepeats = persisted.hideRepeats
        repeatContextMenu = persisted.repeatContextMenu
    }

    function reset() {
        applyReprisePreset = false
        errorMessage = ""
    }

    function apply() {
        if (applyReprisePreset && !model.reapplyPreset()) {
            errorMessage = qsTrc("reprise/preferences", "Could not apply Reprise defaults.")
            return false
        }
        applyReprisePreset = false

        const values = {
            panel: panelEnabled, button: clefEnabled, hidePalette: hideClefs, finale: finaleClef,
            keyButton: keyEnabled, hideKeys: hideKeys, finaleKey: finaleKey,
            keyNaturals: keyNaturals, keyDoubleBarline: keyDoubleBarline,
            timeButton: timeEnabled, hideTimes: hideTimes, finaleTime: finaleTime,
            smartButton: smartEnabled, hideShapes: hideShapes,
            articulationButton: articulationEnabled, hideArticulations: hideArticulations,
            expressionButton: expressionEnabled, hideExpressions: hideExpressions,
            repeatButton: repeatEnabled, hideRepeats: hideRepeats, repeatContextMenu: repeatContextMenu
        }
        const changes = {}
        for (const key in values) {
            if (values[key] !== persisted[key]) {
                changes[key] = values[key]
            }
        }
        if (Object.keys(changes).length > 0 && !model.save(changes)) {
            errorMessage = qsTrc("reprise/preferences", "Could not save plug-in settings.")
            return false
        }
        return true
    }

    Column {
        width: parent.width
        spacing: 16

        NavigationPanel {
            id: navigation
            name: "ReprisePreferences"
            section: root.navigationSection
            order: root.navigationOrderStart
            direction: NavigationPanel.Vertical
        }

        FlatButton {
            text: qsTrc("reprise/preferences", "Restore Reprise defaults")
            navigation.panel: navigation
            navigation.row: 0
            onClicked: {
                root.applyReprisePreset = true
                root.errorMessage = ""
            }
        }

        StyledTextLabel {
            width: parent.width
            visible: root.applyReprisePreset
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: qsTrc("reprise/preferences", "Click OK to apply the dark theme, orange accent color, note entry on the previous note, and Reprise shortcuts.")
        }

        SeparatorLine {}

        CheckBox {
            text: qsTrc("reprise/preferences", "Show the Reprise toolbar")
            checked: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 1
            onClicked: root.panelEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Enable \"Change Clef\"")
            x: 20
            checked: root.effectiveClef
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 2
            onClicked: root.clefEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Hide the \"Clefs\" palette")
            x: 40
            checked: root.effectiveClef && root.hideClefs
            enabled: root.effectiveClef
            navigation.panel: navigation
            navigation.row: 3
            onClicked: root.hideClefs = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Apply clef changes as in Finale")
            x: 40
            checked: root.effectiveClef && root.finaleClef
            enabled: root.effectiveClef
            navigation.panel: navigation
            navigation.row: 4
            onClicked: root.finaleClef = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Enable \"Change Key Signature\"")
            x: 20
            checked: root.effectiveKey
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 5
            onClicked: root.keyEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Hide the \"Key Signatures\" palette")
            x: 40
            checked: root.effectiveKey && root.hideKeys
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 6
            onClicked: root.hideKeys = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Apply key signature changes as in Finale")
            x: 40
            checked: root.effectiveKey && root.finaleKey
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 7
            onClicked: root.finaleKey = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Show cancellation naturals in the score")
            x: 40
            checked: root.effectiveKey && root.keyNaturals
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 8
            onClicked: root.keyNaturals = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Insert a double barline at key signature changes")
            x: 40
            checked: root.effectiveKey && root.keyDoubleBarline
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 9
            onClicked: root.keyDoubleBarline = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Enable \"Change Time Signature\"")
            x: 20
            checked: root.effectiveTime
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 10
            onClicked: root.timeEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Hide the \"Time Signatures\" palette")
            x: 40
            checked: root.effectiveTime && root.hideTimes
            enabled: root.effectiveTime
            navigation.panel: navigation
            navigation.row: 11
            onClicked: root.hideTimes = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Apply time signature changes as in Finale")
            x: 40
            checked: root.effectiveTime && root.finaleTime
            enabled: root.effectiveTime
            navigation.panel: navigation
            navigation.row: 12
            onClicked: root.finaleTime = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Enable \"Smart Shape\"")
            x: 20
            checked: root.effectiveSmart
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 13
            onClicked: root.smartEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Hide \"Smart Shape\" tools from the palettes")
            x: 40
            checked: root.effectiveSmart && root.hideShapes
            enabled: root.effectiveSmart
            navigation.panel: navigation
            navigation.row: 14
            onClicked: root.hideShapes = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Enable \"Articulations\"")
            x: 20
            checked: root.effectiveArticulation
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 15
            onClicked: root.articulationEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/preferences", "Hide symbols available in \"Articulations\" from the palettes")
            x: 40
            checked: root.effectiveArticulation && root.hideArticulations
            enabled: root.effectiveArticulation
            navigation.panel: navigation
            navigation.row: 16
            onClicked: root.hideArticulations = !checked
        }

        CheckBox {
            text: qsTrc("reprise/expression", "Enable \"Expressions\"")
            x: 20
            checked: root.effectiveExpression
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 17
            onClicked: root.expressionEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/expression", "Hide symbols available in \"Expressions\" from the palettes")
            x: 40
            checked: root.effectiveExpression && root.hideExpressions
            enabled: root.effectiveExpression
            navigation.panel: navigation
            navigation.row: 18
            onClicked: root.hideExpressions = !checked
        }

        CheckBox {
            text: qsTrc("reprise/repeats", "Enable \"Repeats\"")
            x: 20
            checked: root.effectiveRepeat
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 19
            onClicked: root.repeatEnabled = !checked
        }

        CheckBox {
            text: qsTrc("reprise/repeats", "Hide symbols available in \"Repeats\" from the palettes")
            x: 40
            checked: root.effectiveRepeat && root.hideRepeats
            enabled: root.effectiveRepeat
            navigation.panel: navigation
            navigation.row: 20
            onClicked: root.hideRepeats = !checked
        }

        CheckBox {
            text: qsTrc("reprise/repeats", "Use the \"Repeats\" context menu")
            x: 40
            checked: root.effectiveRepeat && root.repeatContextMenu
            enabled: root.effectiveRepeat
            navigation.panel: navigation
            navigation.row: 21
            onClicked: root.repeatContextMenu = !checked
        }

        StyledTextLabel {
            width: parent.width
            visible: root.errorMessage.length > 0
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: root.errorMessage
        }
    }
}
