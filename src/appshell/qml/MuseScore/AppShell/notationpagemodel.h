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
#include "appshell/inotationtoolpanelprovider.h"
#include "internal/iappshellcommandscontroller.h"

namespace mu::appshell {
class NotationPageModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(bool isNavigatorVisible READ isNavigatorVisible NOTIFY isNavigatorVisibleChanged)
    Q_PROPERTY(bool isBraillePanelVisible READ isBraillePanelVisible NOTIFY isBraillePanelVisibleChanged)

    Q_PROPERTY(QUrl contributedToolPanelSource READ contributedToolPanelSource CONSTANT)
    Q_PROPERTY(QString contributedToolPanelTitle READ contributedToolPanelTitle CONSTANT)
    Q_PROPERTY(bool contributedToolPanelVisible READ contributedToolPanelVisible NOTIFY contributedToolPanelVisibleChanged)
    Q_PROPERTY(QUrl contributedSidePanelSource READ contributedSidePanelSource CONSTANT)
    Q_PROPERTY(QString contributedSidePanelTitle READ contributedSidePanelTitle CONSTANT)
    Q_PROPERTY(bool contributedSidePanelVisible READ contributedSidePanelVisible NOTIFY contributedToolPanelVisibleChanged)

    QML_ELEMENT

    muse::GlobalInject<notation::INotationSceneConfiguration> notationSceneConfiguration;
    muse::GlobalInject<braille::IBrailleConfiguration> brailleConfiguration;
    muse::ContextInject<muse::extensions::IExtensionsProvider> extensionsProvider = { this };
    muse::ContextInject<IAppShellState> appShellState = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<muse::dock::IDockWindowProvider> dockWindowProvider = { this };
    muse::ContextInject<project::IProjectSession> projectSession = { this };
    muse::ContextInject<IAppshellCommandsController> commandsController = { this };
public:
    explicit NotationPageModel(QObject* parent = nullptr);

    QUrl contributedToolPanelSource() const
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        return provider ? provider->source() : QUrl();
    }

    QString contributedToolPanelTitle() const
    {
        auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        return provider ? provider->title() : QString();
    }

    bool contributedToolPanelVisible() const
    {
        const auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        return provider && provider->isVisible() && !provider->source().isEmpty();
    }

    bool isNavigatorVisible() const;
    QUrl contributedSidePanelSource() const
    {
        const auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        return provider ? provider->sidePanelSource() : QUrl();
    }

    QString contributedSidePanelTitle() const
    {
        const auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        return provider ? provider->sidePanelTitle() : QString();
    }

    bool contributedSidePanelVisible() const
    {
        const auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        return provider && provider->sidePanelVisible();
    }

    Q_INVOKABLE void contributedSidePanelClosed()
    {
        const auto provider = muse::modularity::ioc(iocContext())->resolve<INotationToolPanelProvider>("appshell");
        if (provider) {
            provider->sidePanelClosed();
        }
    }

    Q_INVOKABLE void openContributedSidePanel(const QString& name);
    bool isBraillePanelVisible() const;

    Q_INVOKABLE void init();

    Q_INVOKABLE QString notationToolBarName() const;
    Q_INVOKABLE QString playbackToolBarName() const;
    Q_INVOKABLE QString undoRedoToolBarName() const;
    Q_INVOKABLE QString noteInputBarName() const;
    Q_INVOKABLE QString extensionsToolBarName() const;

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
    void isNavigatorVisibleChanged();
    void contributedToolPanelVisibleChanged();
    void isBraillePanelVisibleChanged();

private:
    void onNotationChanged();

    void toggleDock(const QString& name);

    void scheduleUpdatePercussionPanelVisibility();
    void doUpdatePercussionPanelVisibility();

    void scheduleUpdateExtensionsToolBarVisibility();
    void doUpdateExtensionsToolBarVisibility();

    bool m_inited = false;
    bool m_updatePercussionPanelVisibilityScheduled = false;
    bool m_updateExtensionsToolBarVisibilityScheduled = false;
};
}
