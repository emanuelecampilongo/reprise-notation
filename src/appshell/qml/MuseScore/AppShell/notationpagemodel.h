/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#pragma once

#include <QUrl>
#include <qqmlintegration.h>

#include "async/asyncable.h"

#include "modularity/ioc.h"
#include "rcommand/icommanddispatcher.h"
#include "dockwindow/idockwindowprovider.h"
#include "extensions/iextensionsprovider.h"
#include "project/iprojectsession.h"
#include "notationscene/inotationsceneconfiguration.h"
#include "braille/ibrailleconfiguration.h"
#include "iappshellstate.h"
#include "languages/ilanguagesconfiguration.h"
#include "iextensiontoolbarvisibility.h"
#include "iextensioninlinepanel.h"
#include "iextensioninputactivity.h"
#include "internal/iappshellcommandscontroller.h"

namespace mu::appshell {
class NotationPageModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(bool isNavigatorVisible READ isNavigatorVisible NOTIFY isNavigatorVisibleChanged)
    Q_PROPERTY(bool isBraillePanelVisible READ isBraillePanelVisible NOTIFY isBraillePanelVisibleChanged)

    Q_PROPERTY(QString extensionPanelTicket READ extensionPanelTicket NOTIFY extensionPanelChanged)
    Q_PROPERTY(QString extensionPanelTitle READ extensionPanelTitle NOTIFY extensionPanelChanged)
    Q_PROPERTY(bool extensionSelectionReady READ extensionSelectionReady NOTIFY extensionSelectionStateChanged)
    Q_PROPERTY(bool extensionSelectionMode READ extensionSelectionMode NOTIFY extensionSelectionStateChanged)
    Q_PROPERTY(QStringList extensionToolToolbarIds READ extensionToolToolbarIds NOTIFY extensionToolbarFilterChanged)
    Q_PROPERTY(QStringList activeExtensionToolToolbarIds READ activeExtensionToolToolbarIds NOTIFY extensionSelectionStateChanged)
    Q_PROPERTY(QStringList selectionReadyToolbarIds READ selectionReadyToolbarIds NOTIFY extensionToolbarFilterChanged)
    Q_PROPERTY(QStringList selectionModeToolbarIds READ selectionModeToolbarIds NOTIFY extensionToolbarFilterChanged)
    Q_PROPERTY(QStringList hiddenExtensionToolbarIds READ hiddenExtensionToolbarIds NOTIFY extensionToolbarFilterChanged)
    Q_PROPERTY(QStringList stackedExtensionToolbarIds READ stackedExtensionToolbarIds NOTIFY extensionToolbarFilterChanged)
    Q_PROPERTY(bool compactStackedExtensionsToolbar READ compactStackedExtensionsToolbar NOTIFY extensionToolbarFilterChanged)
    Q_PROPERTY(QString extensionToolbarLanguage READ extensionToolbarLanguage NOTIFY extensionToolbarFilterChanged)

    QML_ELEMENT

    muse::GlobalInject<notation::INotationSceneConfiguration> notationSceneConfiguration;
    muse::GlobalInject<braille::IBrailleConfiguration> brailleConfiguration;
    muse::GlobalInject<muse::languages::ILanguagesConfiguration> languagesConfiguration;
    muse::ContextInject<muse::extensions::IExtensionsProvider> extensionsProvider = { this };
    muse::ContextInject<IExtensionToolbarVisibility> extensionToolbarVisibility = { this };
    muse::ContextInject<IExtensionInlinePanel> extensionInlinePanel = { this };
    muse::ContextInject<IExtensionInputActivity> extensionInputActivity = { this };
    muse::ContextInject<IAppShellState> appShellState = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::dock::IDockWindowProvider> dockWindowProvider = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<IAppshellCommandsController> commandsController = { this };
public:
    explicit NotationPageModel(QObject* parent = nullptr);

    bool isNavigatorVisible() const;
    bool isBraillePanelVisible() const;

    Q_INVOKABLE void init();
    Q_INVOKABLE void setPageActive(bool active);

    QString extensionPanelTicket() const;
    QString extensionPanelTitle() const;
    Q_INVOKABLE void openExtensionPanel(const QString& dockName);
    Q_INVOKABLE void closeExtensionPanel();
    Q_INVOKABLE QString notationToolBarName() const;
    Q_INVOKABLE QString playbackToolBarName() const;
    Q_INVOKABLE QString undoRedoToolBarName() const;
    Q_INVOKABLE QString noteInputBarName() const;
    Q_INVOKABLE QString extensionsToolBarName() const;
    Q_INVOKABLE QString stackedExtensionsToolBarName() const;
    QStringList stackedExtensionToolbarIds() const;
    QStringList selectionReadyToolbarIds() const { return selectionToolbarIds("selection-ready"); }
    QStringList selectionModeToolbarIds() const { return selectionToolbarIds("selection-mode"); }
    QStringList extensionToolToolbarIds() const { return extensionToolToolbarIds(false); }
    QStringList activeExtensionToolToolbarIds() const { return extensionToolToolbarIds(true); }
    QStringList extensionToolToolbarIds(bool activeOnly) const;
    bool extensionSelectionReady() const;
    bool extensionSelectionMode() const;
    QStringList hiddenExtensionToolbarIds() const;
    bool compactStackedExtensionsToolbar() const;
    QString extensionToolbarLanguage() const;
    Q_INVOKABLE QString extensionToolbarLabel(const QString& commandId, const QString& language, const QString& fallback) const;
    Q_INVOKABLE bool extensionToolbarDividerBefore(const QString& commandId) const;
    Q_INVOKABLE int extensionToolbarIcon(const QString& commandId) const;
    Q_INVOKABLE QUrl extensionToolbarIconAsset(const QString& commandId) const;

    Q_INVOKABLE QString palettesPanelName() const;
    Q_INVOKABLE QString layoutPanelName() const;
    Q_INVOKABLE QString propertiesPanelName() const;
    Q_INVOKABLE QString selectionFiltersPanelName() const;
    Q_INVOKABLE QString undoHistoryPanelName() const;

    Q_INVOKABLE QString mixerPanelName() const;
    Q_INVOKABLE QString pianoKeyboardPanelName() const;
    Q_INVOKABLE QString timelinePanelName() const;
    Q_INVOKABLE QString percussionPanelName() const;

    Q_INVOKABLE QString statusBarName() const;

signals:
    void extensionToolbarFilterChanged();
    void extensionPanelChanged();
    void extensionSelectionStateChanged();
    void isNavigatorVisibleChanged();
    void isBraillePanelVisibleChanged();

private:
    void onNotationChanged();

    void toggleDock(const QString& name);

    void scheduleUpdatePercussionPanelVisibility();
    void doUpdatePercussionPanelVisibility();

    QStringList selectionToolbarIds(const char* state) const;
    void scheduleUpdateExtensionsToolBarVisibility();
    void doUpdateExtensionsToolBarVisibility();

    bool m_pageActive = false;
    bool m_inited = false;
    bool m_updatePercussionPanelVisibilityScheduled = false;
    bool m_updateExtensionsToolBarVisibilityScheduled = false;
};
}
