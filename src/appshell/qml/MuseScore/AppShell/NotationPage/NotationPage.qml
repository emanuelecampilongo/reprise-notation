/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2024 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import Muse.GraphicalEffects
import Muse.Dock
import Muse.Extensions
import MuseScore.AppShell

import MuseScore.NotationScene
import MuseScore.Palette
import MuseScore.PropertiesPanel
import MuseScore.InstrumentsScene
import MuseScore.Playback

DockPage {
    id: root

    objectName: "Notation"
    uri: "musescore://notation"

    required property NavigationSection topToolbarKeyNavSec
    property real toolbarViewportWidth: width
    property real leadingToolbarWidth: 0

    function dockedContentWidth(dock) {
        return dock.visible && !dock.floating ? dock.contentWidth : 0
    }

    property bool pageActive: false
    onPageActiveChanged: {
        pageModel.setPageActive(pageActive)
        Qt.callLater(extensionSidePanel.synchronize)
    }

    property NotationPageModel pageModel: NotationPageModel {}

    property NavigationSection noteInputKeyNavSec: NavigationSection {
        name: "NoteInputSection"
        order: 2
    }

    property NavigationSection keynavTopPanelSec: NavigationSection {
        name: "NavigationTopPanel"
        enabled: root.visible
        order: 3
    }

    property NavigationSection keynavLeftPanelSec: NavigationSection {
        name: "NavigationLeftPanel"
        enabled: root.visible
        order: 4
    }

    property NavigationSection keynavRightPanelSec: NavigationSection {
        name: "NavigationRightPanel"
        enabled: root.visible
        order: 6
    }

    property NavigationSection keynavBottomPanelSec: NavigationSection {
        name: "NavigationBottomPanel"
        enabled: root.visible
        order: 7
    }

    function navigationPanelSec(location) {
        switch(location) {
        case Location.Top: return keynavTopPanelSec
        case Location.Left: return keynavLeftPanelSec
        case Location.Right: return keynavRightPanelSec
        case Location.Bottom: return keynavBottomPanelSec
        }

        return null
    }

    onInited: {
        Qt.callLater(pageModel.init)
    }

    readonly property int verticalPanelDefaultWidth: 300

    readonly property int horizontalPanelMinHeight: 100
    readonly property int horizontalPanelMaxHeight: 520

    readonly property int panelMinDimension: 10
    readonly property int panelMaxDimension: 7500 //! NOTE: Value found experimentally - see issue #27770

    readonly property string verticalPanelsGroup: "VERTICAL_PANELS"
    readonly property string horizontalPanelsGroup: "HORIZONTAL_PANELS"

    readonly property var verticalPanelDropDestinations: [
        { "dock": root.centralDock, "dropLocation": Location.Left, "dropDistance": root.verticalPanelDefaultWidth },
        { "dock": root.centralDock, "dropLocation": Location.Right, "dropDistance": root.verticalPanelDefaultWidth }
    ]

    readonly property var horizontalPanelDropDestinations: [
        root.panelTopDropDestination,
        root.panelBottomDropDestination
    ]

    property var notationView: null

    component ExtensionToolbarContent: Item {
        id: extensionContent
        required property var dock
        property bool stacked: false
        readonly property bool compact: stacked && root.pageModel.compactStackedExtensionsToolbar
        readonly property string toolbarLanguage: root.pageModel.extensionToolbarLanguage
        readonly property real edgeInset: compact ? 6 : stacked ? 8 : 0
        readonly property real verticalInset: compact ? 1 : edgeInset
        function label(action) {
            return action ? root.pageModel.extensionToolbarLabel(action.id, toolbarLanguage, action.title) : "";
        }
        implicitWidth: extensionsRow.implicitWidth + 2 * edgeInset
        implicitHeight: extensionsRow.implicitHeight + 2 * verticalInset

        ExtensionsToolBar {
            id: extensionSource
            visible: false
        }

        NavigationPanel {
            id: extensionNavigation
            name: extensionContent.stacked ? "StackedExtensionsToolBar" : "ExtensionsToolBar"
            enabled: extensionContent.dock.visible && extensionContent.visible
            accessible.name: qsTrc("appshell", "Extensions toolbar")
            accessible.visualItem: extensionsRow
            section: extensionContent.dock.navigationSection
            order: extensionContent.stacked ? 0 : 4
        }

        OverflowToolBarRow {
            id: extensionsRow
            x: extensionContent.edgeInset
            anchors.verticalCenter: parent.verticalCenter
            spacing: extensionContent.stacked ? 3 : 2
            actions: {
                const items = extensionSource.model?.items ?? []
                const hidden = root.pageModel.hiddenExtensionToolbarIds
                const stackedIds = root.pageModel.stackedExtensionToolbarIds
                const visibleItems = []
                for (let i = 0; i < items.length; ++i) {
                    let suppressed = false
                    for (let j = 0; j < hidden.length; ++j) {
                        if (hidden[j] === items[i].id) {
                            suppressed = true
                            break
                        }
                    }
                    let inStackedToolbar = false
                    for (let j = 0; j < stackedIds.length; ++j) {
                        if (stackedIds[j] === items[i].id) {
                            inStackedToolbar = true
                            break
                        }
                    }
                    if (!suppressed && inStackedToolbar === extensionContent.stacked)
                        visibleItems.push(items[i])
                }
                return visibleItems
            }
            // DockToolBar uses the content width as its minimum.
            // Give it only the real budget, after reserving the
            // native dock contents, four separators and its grip.
            availableWidth: Math.max(overflowButtonWidth, extensionContent.stacked ? root.toolbarViewportWidth - 40 - 2 * extensionContent.edgeInset : extensionContent.dock.floating ? 400 :
                                     root.toolbarViewportWidth - root.leadingToolbarWidth
                                     - root.dockedContentWidth(notationToolBar)
                                     - root.dockedContentWidth(playbackToolBar)
                                     - root.dockedContentWidth(undoRedoToolBar) - 48)
            actionComponent: Component {
                StyledToolBarItem {
                    id: extensionButton
                    itemData: parent.actionData
                    readonly property bool reportsSelectionMode: !!itemData
                                                                && root.pageModel.selectionModeToolbarIds.includes(itemData.id)
                    readonly property bool reportsSelectionReady: !!itemData
                                                                 && root.pageModel.selectionReadyToolbarIds.includes(itemData.id)
                    readonly property bool reportsToolMode: !!itemData
                                                           && root.pageModel.extensionToolToolbarIds.includes(itemData.id)
                    Binding on accentButton {
                        when: extensionButton.reportsSelectionMode || extensionButton.reportsSelectionReady || extensionButton.reportsToolMode
                        value: extensionButton.reportsSelectionMode ? root.pageModel.extensionSelectionMode
                               : extensionButton.reportsSelectionReady ? root.pageModel.extensionSelectionReady
                               : root.pageModel.activeExtensionToolToolbarIds.includes(extensionButton.itemData?.id ?? "")
                    }
                    accessible.name: reportsSelectionMode || reportsSelectionReady || reportsToolMode
                                     ? text + " " + (accentButton ? qsTrc("global", "On") : qsTrc("global", "Off"))
                                     : text
                    text: extensionContent.label(itemData)
                    toolTipTitle: text
                    Rectangle {
                        visible: extensionContent.stacked && !!extensionButton.itemData
                                 && extensionsRow.actions[0]?.id !== extensionButton.itemData.id
                                 && root.pageModel.extensionToolbarDividerBefore(extensionButton.itemData.id)
                        x: -2
                        y: 6
                        width: 1
                        height: extensionButton.height - 12
                        color: ui.theme.strokeColor
                    }
                    height: extensionContent.compact ? 49 : implicitHeight
                    orientation: extensionContent.stacked ? Qt.Vertical : Qt.Horizontal
                    margins: extensionContent.compact ? 7 : extensionContent.stacked ? 8 : (isNarrow ? 12 : 16)
                    icon: itemData ? root.pageModel.extensionToolbarIcon(itemData.id) : IconCode.NONE
                    readonly property url assetIcon: itemData ? root.pageModel.extensionToolbarIconAsset(itemData.id) : ""
                    contentItem: assetIcon.toString().length > 0 ? assetContent : null
                    Component {
                        id: assetContent
                        GridLayout {
                            columns: extensionContent.stacked ? 1 : 2
                            rowSpacing: extensionContent.compact ? 2 : extensionContent.stacked ? 1 : 4
                            columnSpacing: 5
                            Item {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.preferredWidth: extensionContent.stacked ? 30 : 18
                                Layout.preferredHeight: extensionContent.compact ? 28 : extensionContent.stacked ? 30 : 18
                                Image {
                                    id: mask
                                    anchors.fill: parent
                                    visible: false
                                    source: extensionButton.assetIcon
                                    sourceSize: Qt.size(48, 48)
                                    fillMode: Image.PreserveAspectFit
                                }
                                EffectColorOverlay {
                                    anchors.fill: mask
                                    source: mask
                                    color: extensionButton.iconColor
                                }
                            }
                            StyledTextLabel {
                                Layout.alignment: Qt.AlignHCenter
                                visible: extensionButton.text.length > 0
                                text: extensionButton.text
                                font: {
                                    if (!extensionContent.compact) return extensionButton.textFont;
                                    return Qt.font({family: extensionButton.textFont.family, pixelSize: 11,
                                                    weight: extensionButton.textFont.weight});
                                }
                            }
                        }
                    }
                    navigation.panel: extensionNavigation
                    navigation.column: parent.actionIndex
                    navigation.enabled: extensionButton.enabled && extensionButton.visible
                }
            }

            overflowComponent: Component {
                FlatButton {
                    id: more
                    property var actions: parent.overflowActions
                    property bool returnKeyboardFocus: false
                    width: extensionsRow.overflowButtonWidth
                    text: "\u2026"
                    toolTipTitle: qsTrc("appshell", "More extension actions")
                    accessible.name: toolTipTitle
                    navigation.name: "ExtensionActionsOverflow"
                    navigation.panel: extensionNavigation
                    navigation.column: extensionsRow.visibleCount
                    // Use the same menu and app key navigation as
                    // other toolbar popup actions.
                    onClicked: toggleMenu()

                    function toggleMenu() {
                        if (!overflowMenu.isMenuOpened)
                            returnKeyboardFocus = navigation.active
                        const items = actions.map(action => ({
                            id: action.id, title: extensionContent.label(action), enabled: action.enabled,
                            icon: root.pageModel.extensionToolbarIcon(action.id),
                            checked: root.pageModel.selectionModeToolbarIds.includes(action.id)
                                     ? root.pageModel.extensionSelectionMode
                                     : root.pageModel.selectionReadyToolbarIds.includes(action.id)
                                       ? root.pageModel.extensionSelectionReady
                                     : root.pageModel.extensionToolToolbarIds.includes(action.id)
                                       ? root.pageModel.activeExtensionToolToolbarIds.includes(action.id) : action.checked,
                            checkable: action.checkable || root.pageModel.selectionModeToolbarIds.includes(action.id)
                                       || root.pageModel.selectionReadyToolbarIds.includes(action.id) || root.pageModel.extensionToolToolbarIds.includes(action.id),
                            shortcuts: action.shortcuts
                        }))
                        overflowMenu.toggleOpened(items)
                    }

                    onActionsChanged: overflowMenu.close()
                    StyledMenuLoader {
                        id: overflowMenu
                        // Like the stock toolbar menu, use window/screen bounds.
                        // The loader parent already positions the popup at this button.
                        // An explicit button anchor caps StyledMenu at the button height.
                        accessibleName: more.toolTipTitle
                        onHandleMenuItem: function(id) {
                            // Re-resolve the current live model:
                            // an extension may have been disabled
                            // while the menu was open.
                            const item = more.actions.find(action => action.id === id && action.enabled)
                            if (item) item.activate()
                        }
                        onClosed: {
                            if (more.visible && more.returnKeyboardFocus)
                                more.navigation.requestActive()
                            more.returnKeyboardFocus = false
                        }
                    }
                }
            }
        }
    }

    mainToolBars: [
        DockToolBar {
            id: notationToolBar

            objectName: "notationToolBar"
            title: qsTrc("appshell", "Notation toolbar")

            floatable: false
            closable: false
            resizable: false
            separatorsVisible: false

            alignment: DockToolBarAlignment.Center
            contentBottomPadding: 2

            compactPriorityOrder: 1

            navigationSection: root.topToolbarKeyNavSec

            NotationToolBar {
                isCompactMode: notationToolBar.isCompact

                navigationPanel.section: notationToolBar.navigationSection
                navigationPanel.order: 2
            }
        },

        DockToolBar {
            id: playbackToolBar

            objectName: root.pageModel.playbackToolBarName()
            title: qsTrc("appshell", "Playback controls")

            separatorsVisible: false
            alignment: DockToolBarAlignment.Right
            resizable: !floating

            contentBottomPadding: floating ? 8 : 2
            contentTopPadding: floating ? 8 : 0

            dropDestinations: [
                { "dock": notationToolBar, "dropLocation": Location.Right }
            ]

            navigationSection: root.topToolbarKeyNavSec

            PlaybackToolBar {
                navigationPanelSection: playbackToolBar.navigationSection
                navigationPanelOrder: 3

                floating: playbackToolBar.floating
            }
        },

        DockToolBar {
            id: extDockToolBar

            objectName: root.pageModel.extensionsToolBarName()
            title: qsTrc("appshell", "Extensions toolbar")

            separatorsVisible: false
            orientation: Qt.Horizontal
            alignment: DockToolBarAlignment.Right

            contentBottomPadding: floating ? 8 : 2
            contentTopPadding: floating ? 8 : 0

            //! NOTE: Opened by page model when there are extensions with toolbar actions
            visible: false

            dropDestinations: [
                { "dock": notationToolBar, "dropLocation": Location.Right },
                { "dock": playbackToolBar, "dropLocation": Location.Right }
            ]

            navigationSection: root.topToolbarKeyNavSec

            ExtensionToolbarContent { dock: extDockToolBar }
        },

        DockToolBar {
            id: undoRedoToolBar

            objectName: root.pageModel.undoRedoToolBarName()
            title: qsTrc("appshell", "Undo/redo")

            floatable: false
            closable: false
            resizable: false
            separatorsVisible: false

            alignment: DockToolBarAlignment.Right
            contentBottomPadding: 2

            navigationSection: root.topToolbarKeyNavSec

            UndoRedoToolBar {
                navigationPanel.section: undoRedoToolBar.navigationSection
                navigationPanel.order: 5
            }
        }
    ]

    toolBars: [
        DockToolBar {
            id: noteInputBar

            objectName: root.pageModel.noteInputBarName()
            title: qsTrc("appshell", "Note input")

            dropDestinations: [
                root.toolBarTopDropDestination,
                root.toolBarBottomDropDestination,
                root.toolBarLeftDropDestination,
                root.toolBarRightDropDestination
            ]

            thickness: orientation === Qt.Horizontal ? 40 : 76
            resizable: !floating

            navigationSection: root.noteInputKeyNavSec

            NoteInputBar {
                orientation: noteInputBar.orientation
                floating: noteInputBar.floating
                maximumWidth: noteInputBar.width
                maximumHeight: noteInputBar.height
                navigationPanel.section: noteInputBar.navigationSection
                navigationPanel.order: 1
            }
        },

        DockToolBar {
            id: stackedExtensionsToolBar
            objectName: root.pageModel.stackedExtensionsToolBarName()
            title: qsTrc("appshell", "Contributed tools")
            location: Location.Top
            orientation: Qt.Horizontal
            floatable: false
            closable: false
            resizable: false
            separatorsVisible: false
            thickness: root.pageModel.compactStackedExtensionsToolbar ? 51 : 72
            visible: false
            navigationSection: root.noteInputKeyNavSec

            ExtensionToolbarContent {
                dock: stackedExtensionsToolBar
                stacked: true
            }
        }
    ]

    panels: [
        DockPanel {
            id: palettesPanel

            // Starting layout only; the docking system restores a saved workspace over this default.
            visible: false

            objectName: root.pageModel.palettesPanelName()
            title: qsTrc("appshell", "Palettes")

            navigationSection: root.navigationPanelSec(palettesPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            dropDestinations: root.verticalPanelDropDestinations

            PalettesPanel {
                navigationSection: palettesPanel.navigationSection
                navigationOrderStart: palettesPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    palettesPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: layoutPanel

            // Starting layout only; the docking system restores a saved workspace over this default.
            visible: false

            objectName: root.pageModel.layoutPanelName()
            title: qsTrc("appshell", "Layout")

            navigationSection: root.navigationPanelSec(layoutPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            dropDestinations: root.verticalPanelDropDestinations

            LayoutPanel {
                navigationSection: layoutPanel.navigationSection
                navigationOrderStart: layoutPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    layoutPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: propertiesPanel

            // Starting layout only; the docking system restores a saved workspace over this default.
            visible: false

            objectName: root.pageModel.propertiesPanelName()
            title: qsTrc("appshell", "Properties")

            navigationSection: root.navigationPanelSec(propertiesPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            dropDestinations: root.verticalPanelDropDestinations

            PropertiesPanel {
                navigationSection: propertiesPanel.navigationSection
                navigationOrderStart: propertiesPanel.contentNavigationPanelOrderStart
                notationView: root.notationView
            }
        },

        // A transient trusted extension panel shares the native vertical dock group.
        DockPanel {
            id: extensionSidePanel
            objectName: "ExtensionSidePanel"
            title: root.pageModel.extensionPanelTitle || qsTrc("appshell", "Extension panel")
            location: Location.Left
            visible: false
            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.panelMaxDimension
            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension
            floatable: false
            groupName: root.verticalPanelsGroup
            dropDestinations: root.verticalPanelDropDestinations
            navigationSection: root.navigationPanelSec(location)

            readonly property string ticket: root.pageModel.extensionPanelTicket
            readonly property bool requested: root.pageActive && ticket.length > 0

            function synchronize() {
                if (!inited || requested === isOpen())
                    return
                if (requested)
                    root.pageModel.openExtensionPanel(objectName)
                else
                    close()
            }

            onRequestedChanged: Qt.callLater(synchronize)
            onInitedChanged: Qt.callLater(synchronize)
            onVisibleChanged: {
                if (!visible && inited && requested) {
                    Qt.callLater(() => {
                        if (inited && requested && !isOpen())
                            root.pageModel.closeExtensionPanel()
                    })
                }
            }

            // DockPanel's default property is a single lazily-instantiated
            // Component, not a list. Keep the loader and hooks in that scope.
            contentComponent: Component {
                Loader {
                    id: extensionView
                    anchors.fill: parent
                    active: extensionSidePanel.requested
                    source: active ? "qrc:/qml/NotationPluginHost/ScopedInlinePanel.qml" : ""
                    readonly property string currentTicket: extensionSidePanel.ticket

                    function loadPanel() {
                        if (item && currentTicket.length > 0) {
                            item.showInternalHeader = false
                            item.load(currentTicket)
                        }
                    }

                    onCurrentTicketChanged: loadPanel()
                    onLoaded: loadPanel()
                    onStatusChanged: {
                        if (status === Loader.Error)
                            Qt.callLater(() => root.pageModel.closeExtensionPanel())
                    }

                    Connections {
                        target: extensionView.item
                        ignoreUnknownSignals: true
                        function onCloseRequested() { root.pageModel.closeExtensionPanel() }
                    }
                }
            }
        },

        DockPanel {
            id: selectionFilterPanel

            objectName: root.pageModel.selectionFiltersPanelName()
            title: qsTrc("appshell", "Selection filter")

            navigationSection: root.navigationPanelSec(selectionFilterPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            dropDestinations: root.verticalPanelDropDestinations

            SelectionFilterPanel {
                navigationSection: selectionFilterPanel.navigationSection
                navigationOrderStart: selectionFilterPanel.contentNavigationPanelOrderStart
            }
        },

        DockPanel {
            id: undoHistoryPanel

            objectName: root.pageModel.undoHistoryPanelName()
            title: qsTrc("notation", "History")

            navigationSection: root.navigationPanelSec(undoHistoryPanel.location)

            width: root.verticalPanelDefaultWidth
            minimumWidth: root.verticalPanelDefaultWidth
            maximumWidth: root.verticalPanelDefaultWidth

            minimumHeight: root.panelMinDimension
            maximumHeight: root.panelMaxDimension

            groupName: root.verticalPanelsGroup
            location: Location.Right

            //! NOTE: hidden by default
            visible: false

            dropDestinations: root.verticalPanelDropDestinations

            UndoHistoryPanel {
                navigationSection: undoHistoryPanel.navigationSection
                navigationOrderStart: undoHistoryPanel.contentNavigationPanelOrderStart
            }
        },
        
        // =============================================
        // Horizontal Panels
        // =============================================

        DockPanel {
            id: mixerPanel

            objectName: root.pageModel.mixerPanelName()
            title: qsTrc("appshell", "Mixer")

            height: 368
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(mixerPanel.location)

            MixerPanel {
                id: mixerPanelComponent

                navigationSection: mixerPanel.navigationSection
                contentNavigationPanelOrderStart: mixerPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    mixerPanel.contextMenuModel = contextMenuModel
                    mixerPanel.toolbarComponent = toolbarComponent
                }

                Component.onDestruction: {
                    mixerPanel.contextMenuModel = null
                    mixerPanel.toolbarComponent = null
                }

                onResizeRequested: function(newWidth, newHeight) {
                    mixerPanel.resize(newWidth, newHeight)
                }

                Connections {
                    target: mixerPanel
                    function onPanelShown() {
                        mixerPanelComponent.resizePanelToContentHeight()
                    }
                }
            }
        },

        DockPanel {
            id: pianoKeyboardPanel

            objectName: root.pageModel.pianoKeyboardPanelName()
            title: qsTrc("appshell", "Piano keyboard")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(pianoKeyboardPanel.location)

            PianoKeyboardPanel {
                navigationSection: pianoKeyboardPanel.navigationSection
                contentNavigationPanelOrderStart: pianoKeyboardPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    pianoKeyboardPanel.contextMenuModel = contextMenuModel
                }
            }
        },

        DockPanel {
            id: timelinePanel

            objectName: root.pageModel.timelinePanelName()
            title: qsTrc("appshell", "Timeline")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(timelinePanel.location)

            Timeline {
                navigationSection: timelinePanel.navigationSection
                contentNavigationPanelOrderStart: timelinePanel.contentNavigationPanelOrderStart
            }
        },

        DockPanel {
            id: percussionPanel

            objectName: root.pageModel.percussionPanelName()
            title: qsTrc("appshell", "Percussion")

            height: 200
            minimumHeight: root.horizontalPanelMinHeight
            maximumHeight: root.horizontalPanelMaxHeight

            minimumWidth: root.panelMinDimension
            maximumWidth: root.panelMaxDimension

            groupName: root.horizontalPanelsGroup

            //! NOTE: hidden by default
            visible: false

            location: Location.Bottom

            dropDestinations: root.horizontalPanelDropDestinations

            navigationSection: root.navigationPanelSec(percussionPanel.location)

            PercussionPanel {
                id: percussionComponent

                navigationSection: percussionPanel.navigationSection
                contentNavigationPanelOrderStart: percussionPanel.contentNavigationPanelOrderStart

                Component.onCompleted: {
                    percussionPanel.toolbarComponent = toolbarComponent
                }

                Component.onDestruction: {
                    percussionPanel.toolbarComponent = null
                }

                onResizeRequested: function(newWidth, newHeight) {
                    percussionPanel.resize(newWidth, newHeight)
                }

                Connections {
                    target: percussionPanel
                    function onPanelShown() {
                        percussionComponent.resizePanelToContentHeight()
                    }
                }
            }
        }
    ]

    central: NotationView {
        id: notationView
        name: "MainNotationView"

        isNavigatorVisible: root.pageModel.isNavigatorVisible
        isBraillePanelVisible: root.pageModel.isBraillePanelVisible
        isMainView: true

        Component.onCompleted: {
            root.notationView = notationView.paintView

            root.setDefaultNavigationControl(notationView.defaultNavigationControl)
        }

        Component.onDestruction: {
            root.setDefaultNavigationControl(null)
        }
    }

    statusBar: DockStatusBar {
        objectName: root.pageModel.statusBarName()

        navigationSection: content.navigationSection

        NotationStatusBar {
            id: content
        }
    }

    tours: [
        {
            "eventCode": "online_sounds_added",
            "tour": {
                "id": "online-sounds-first-use",
                "steps": [
                    {
                        "title": qsTrc("playback", "This sound processes online"),
                        "description": qsTrc("playback", "Audio is processed in the background while you work. To trigger processing yourself, turn off automatic processing in Preferences > Audio & MIDI > Online sounds."),
                        "controlUri": "control://NotationStatusBar/NotationStatusBar/OnlineSoundsStatusView",
                        "previewImageOrGifUrl": "qrc:/resources/OnlineSoundsPreview.gif",
                        "videoExplanationUrl": "https://youtu.be/hQ4YqmHM3BE?utm_source=mss-app-yt-4.6-cantai&utm_medium=mss-app-yt-4.6-cantai&utm_campaign=mss-app-yt-4.6-cantai"
                    }
                ]
            }
        },
        {
            "eventCode": "online_sounds_manual_processing_allowed",
            "tour": {
                "id": "online-sounds-manual-process",
                "steps": [
                    {
                        "title": qsTrc("playback", "Online sounds"),
                        "description": qsTrc("playback", "Click to manually process online sounds."),
                        "controlUri": "control://NotationStatusBar/NotationStatusBar/OnlineSoundsStatusView",
                    }
                ]
            }
        },
    ]
}
