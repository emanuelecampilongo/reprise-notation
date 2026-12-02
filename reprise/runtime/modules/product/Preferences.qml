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
    property bool hideClefs: false
    property bool finaleClef: false
    property bool keyEnabled: true
    property bool hideKeys: false
    property bool finaleKey: false
    property bool keyNaturals: false
    property bool keyDoubleBarline: false
    property bool timeEnabled: true
    property bool hideTimes: false
    property bool finaleTime: false
    property bool smartEnabled: true
    property bool hideShapes: true
    property bool magneticShapes: true
    readonly property bool effectiveClef: panelEnabled && clefEnabled
    readonly property bool effectiveKey: panelEnabled && keyEnabled
    readonly property bool effectiveTime: panelEnabled && timeEnabled
    readonly property bool effectiveSmart: panelEnabled && smartEnabled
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
        magneticShapes = persisted.magneticShapes
    }

    function reset() {
        applyReprisePreset = false
        errorMessage = ""
    }

    function apply() {
        if (applyReprisePreset && !model.reapplyPreset()) {
            errorMessage = "Impossibile applicare le impostazioni Reprise."
            return false
        }
        applyReprisePreset = false

        const values = {
            panel: panelEnabled, button: clefEnabled, hidePalette: hideClefs, finale: finaleClef,
            keyButton: keyEnabled, hideKeys: hideKeys, finaleKey: finaleKey,
            keyNaturals: keyNaturals, keyDoubleBarline: keyDoubleBarline,
            timeButton: timeEnabled, hideTimes: hideTimes, finaleTime: finaleTime,
            smartButton: smartEnabled, hideShapes: hideShapes, magneticShapes: magneticShapes
        }
        const changes = {}
        for (const key in values) {
            if (values[key] !== persisted[key]) {
                changes[key] = values[key]
            }
        }
        if (Object.keys(changes).length > 0 && !model.save(changes)) {
            errorMessage = "Impossibile salvare le opzioni del plugin."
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
            text: "Riapplica le impostazioni Reprise"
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
            text: "Premi OK per applicare tema scuro, colore in evidenza arancione, immissione sulla nota precedente e scorciatoie Reprise."
        }

        SeparatorLine {}

        CheckBox {
            text: "Mostra pannello Reprise"
            checked: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 1
            onClicked: root.panelEnabled = !checked
        }

        CheckBox {
            text: 'Abilita "Cambio chiave"'
            x: 20
            checked: root.effectiveClef
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 2
            onClicked: root.clefEnabled = !checked
        }

        CheckBox {
            text: "Nascondi tavolozza Chiavi"
            x: 40
            checked: root.effectiveClef && root.hideClefs
            enabled: root.effectiveClef
            navigation.panel: navigation
            navigation.row: 3
            onClicked: root.hideClefs = !checked
        }

        CheckBox {
            text: "Applica il cambio chiave come in Finale"
            x: 40
            checked: root.effectiveClef && root.finaleClef
            enabled: root.effectiveClef
            navigation.panel: navigation
            navigation.row: 4
            onClicked: root.finaleClef = !checked
        }

        CheckBox {
            text: 'Abilita "Cambio tonalità"'
            x: 20
            checked: root.effectiveKey
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 5
            onClicked: root.keyEnabled = !checked
        }

        CheckBox {
            text: "Nascondi tavolozza Armature di chiave"
            x: 40
            checked: root.effectiveKey && root.hideKeys
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 6
            onClicked: root.hideKeys = !checked
        }

        CheckBox {
            text: "Applica il cambio tonalità come in Finale"
            x: 40
            checked: root.effectiveKey && root.finaleKey
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 7
            onClicked: root.finaleKey = !checked
        }

        CheckBox {
            text: "Mostra i bequadri di annullamento nella partitura"
            x: 40
            checked: root.effectiveKey && root.keyNaturals
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 8
            onClicked: root.keyNaturals = !checked
        }

        CheckBox {
            text: "Inserisci una doppia stanghetta al cambio di tonalità"
            x: 40
            checked: root.effectiveKey && root.keyDoubleBarline
            enabled: root.effectiveKey
            navigation.panel: navigation
            navigation.row: 9
            onClicked: root.keyDoubleBarline = !checked
        }

        CheckBox {
            text: 'Abilita "Cambio indicazioni metriche"'
            x: 20
            checked: root.effectiveTime
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 10
            onClicked: root.timeEnabled = !checked
        }

        CheckBox {
            text: "Nascondi tavolozza Indicazioni metriche"
            x: 40
            checked: root.effectiveTime && root.hideTimes
            enabled: root.effectiveTime
            navigation.panel: navigation
            navigation.row: 11
            onClicked: root.hideTimes = !checked
        }

        CheckBox {
            text: "Applica il cambio di indicazione metrica come in Finale"
            x: 40
            checked: root.effectiveTime && root.finaleTime
            enabled: root.effectiveTime
            navigation.panel: navigation
            navigation.row: 12
            onClicked: root.finaleTime = !checked
        }

        CheckBox {
            text: 'Abilita "Smart Shape"'
            x: 20
            checked: root.effectiveSmart
            enabled: root.panelEnabled
            navigation.panel: navigation
            navigation.row: 13
            onClicked: root.smartEnabled = !checked
        }

        CheckBox {
            text: "Nascondi gli strumenti Smart Shape dalle tavolozze"
            x: 40
            checked: root.effectiveSmart && root.hideShapes
            enabled: root.effectiveSmart
            navigation.panel: navigation
            navigation.row: 14
            onClicked: root.hideShapes = !checked
        }

        CheckBox {
            text: "Aggancia automaticamente gli estremi agli elementi musicali"
            x: 40
            checked: root.effectiveSmart && root.magneticShapes
            enabled: root.effectiveSmart
            navigation.panel: navigation
            navigation.row: 15
            onClicked: root.magneticShapes = !checked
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
