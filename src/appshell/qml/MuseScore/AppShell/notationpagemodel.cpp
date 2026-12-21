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

#include "notationpagemodel.h"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QLocale>
#include <QRegularExpression>

#include "async/async.h"
#include "log.h"

#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/staff.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h" // IWYU pragma: keep
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"
#include "notation/inotationselection.h"

#include "dockwindow/idockwindow.h"
#include "dockwindow_v2/dockcommands.h"
#include "extensions/extensionscommands.h"

using namespace muse;
using namespace mu::appshell;
using namespace mu::notation;
using namespace mu::engraving;

namespace {

const DockName STACKED_EXTENSIONS_TOOLBAR_NAME("stackedExtensionsToolBar");

enum class ExtensionToolbarLayout { Standard, Stacked, CompactStacked };

ExtensionToolbarLayout extensionToolbarLayout(const muse::extensions::Manifest& bundle)
{
    const auto contribution = bundle.contributes.find("toolbarLayout");
    if (contribution == bundle.contributes.end() || contribution->second.size() != 1) return ExtensionToolbarLayout::Standard;
    const auto& row = contribution->second.front();
    const auto style = row.find("style");
    if (style == row.end() || style->second.toString() != "stacked") return ExtensionToolbarLayout::Standard;
    if (row.size() == 1) return ExtensionToolbarLayout::Stacked;
    const auto density = row.find("density");
    return row.size() == 2 && density != row.end() && density->second.toString() == "compact"
           ? ExtensionToolbarLayout::CompactStacked : ExtensionToolbarLayout::Standard;
}

bool usesStackedToolbar(const muse::extensions::Manifest& bundle)
{
    return extensionToolbarLayout(bundle) != ExtensionToolbarLayout::Standard;
}
}

NotationPageModel::NotationPageModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

bool NotationPageModel::isNavigatorVisible() const
{
    return appShellState()->isNotationNavigatorVisible();
}

bool NotationPageModel::isBraillePanelVisible() const
{
    return brailleConfiguration()->braillePanelEnabled();
}

void NotationPageModel::init()
{
    TRACEFUNC;

    if (m_inited) {
        return;
    }

    commandsController()->dockToggleRequested().onReceive(this, [this](const DockName& dockName) {
        toggleDock(dockName);
    });

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        onNotationChanged();
        scheduleUpdatePercussionPanelVisibility();
    });

    if (const auto panel = extensionInlinePanel()) {
        panel->inlinePanelChanged().onNotify(this, [this]() { emit extensionPanelChanged(); });
    }

    if (const auto input = extensionInputActivity()) {
        input->activeToolChanged().onNotify(this, [this]() { emit extensionSelectionStateChanged(); });
    }

    if (const auto filter = extensionToolbarVisibility()) {
        filter->changed().onNotify(this, [this]() {
            emit extensionToolbarFilterChanged();
            scheduleUpdateExtensionsToolBarVisibility();
        });
    }

    extensionsProvider()->manifestListChanged().onNotify(this, [this]() {
        emit extensionToolbarFilterChanged();
        scheduleUpdateExtensionsToolBarVisibility();
    });

    extensionsProvider()->enabledChanged().onReceive(this, [this](const muse::Uri&) {
        emit extensionToolbarFilterChanged();
        scheduleUpdateExtensionsToolBarVisibility();
    });

    if (const auto languages = languagesConfiguration()) {
        languages->currentLanguageCode().ch.onReceive(this, [this](const QString&) { emit extensionToolbarFilterChanged(); });
    }

    brailleConfiguration()->braillePanelEnabledChanged().onNotify(this, [this]() {
        emit isBraillePanelVisibleChanged();
    });

    onNotationChanged();

    scheduleUpdatePercussionPanelVisibility();
    scheduleUpdateExtensionsToolBarVisibility();

    notationSceneConfiguration()->percussionPanelAutoShowModeChanged().onNotify(this, [this]() {
        scheduleUpdatePercussionPanelVisibility();
    });

    m_inited = true;
}

void NotationPageModel::setPageActive(bool active)
{
    if (m_pageActive == active) {
        return;
    }
    m_pageActive = active;
    if (!active) closeExtensionPanel();
    if (m_inited && active) {
        // The current page now has its restored layout. Extension state may
        // have changed while this page was not active.
        scheduleUpdateExtensionsToolBarVisibility();
    }
}

QString NotationPageModel::extensionPanelTicket() const
{
    const auto panel = extensionInlinePanel();
    return panel ? panel->inlinePanelTicket() : QString();
}

QString NotationPageModel::extensionPanelTitle() const
{
    const auto panel = extensionInlinePanel();
    return panel ? panel->inlinePanelTitle() : QString();
}

void NotationPageModel::openExtensionPanel(const QString& dockName)
{
    if (m_pageActive && dockName == QStringLiteral("ExtensionSidePanel") && !extensionPanelTicket().isEmpty()) {
        commandDispatcher()->dispatch(dock::DOCK_SET_OPEN_COMMAND,
                                      { { "dock_name", muse::Val(dockName) }, { "open", muse::Val(true) } });
    }
}

void NotationPageModel::closeExtensionPanel()
{
    if (const auto panel = extensionInlinePanel()) panel->closeInlinePanel();
}

QString NotationPageModel::notationToolBarName() const
{
    return NOTATION_TOOLBAR_NAME;
}

QString NotationPageModel::playbackToolBarName() const
{
    return PLAYBACK_TOOLBAR_NAME;
}

QString NotationPageModel::undoRedoToolBarName() const
{
    return UNDO_REDO_TOOLBAR_NAME;
}

QString NotationPageModel::noteInputBarName() const
{
    return NOTE_INPUT_BAR_NAME;
}

QStringList NotationPageModel::hiddenExtensionToolbarIds() const
{
    QStringList hidden;
    const auto filter = extensionToolbarVisibility();
    if (filter) {
        for (const auto& manifest : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
            for (const auto& action : manifest.actions) {
                if (action.showOnToolbar && filter->isHidden(manifest.uri, action.code)) {
                    hidden.append(QString::fromStdString(muse::extensions::makeCommand(manifest.uri, action.code).toString()));
                }
            }
        }
    }
    return hidden;
}

bool NotationPageModel::compactStackedExtensionsToolbar() const
{
    const auto hidden = hiddenExtensionToolbarIds();
    bool hasCompact = false;
    for (const auto& bundle : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
        const auto layout = extensionToolbarLayout(bundle);
        if (layout == ExtensionToolbarLayout::Standard) continue;
        for (const auto& action : bundle.actions) {
            const auto code = QString::fromStdString(muse::extensions::makeCommand(bundle.uri, action.code).toString());
            if (!action.showOnToolbar || hidden.contains(code)) continue;
            // Do not change the height of any other contributed toolbar.
            if (layout != ExtensionToolbarLayout::CompactStacked) return false;
            hasCompact = true;
        }
    }
    return hasCompact;
}

QString NotationPageModel::extensionToolbarLanguage() const
{
    const auto languages = languagesConfiguration();
    const auto code = languages ? languages->currentLanguageCode().val : QString();
    const auto locale = code.isEmpty() || code.compare(QStringLiteral("system"), Qt::CaseInsensitive) == 0
                        ? QLocale() : QLocale(code);
    return locale.bcp47Name().toLower();
}

QString NotationPageModel::extensionToolbarLabel(const QString& commandId, const QString& language, const QString& fallback) const
{
    static const QRegularExpression localePattern(QStringLiteral(R"(\A[a-z]{2,3}(?:-[a-z0-9]{2,8}){0,3}\z)"));
    static const QRegularExpression forbidden(QStringLiteral(R"([<>\p{Cc}\p{Cf}])"));
    if (!localePattern.match(language).hasMatch()) return fallback;
    const auto lang = language.section(QLatin1Char('-'), 0, 0);
    for (const auto& bundle : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
        const auto labels = bundle.contributes.find("toolbarLabels");
        if (labels == bundle.contributes.end() || labels->second.size() > 96) continue;
        QString exact;
        QString general;
        for (const auto& row : labels->second) {
            if (row.size() != 3 || !row.contains("code") || !row.contains("locale") || !row.contains("text")) continue;
            const auto action = bundle.action(row.at("code").toString());
            if (!action.isValid() || !action.showOnToolbar
                || QString::fromStdString(muse::extensions::makeCommand(bundle.uri, action.code).toString()) != commandId) continue;
            const auto key = row.at("locale").toQString().toLower();
            const auto value = row.at("text").toQString();
            if ((key != language && key != lang) || value.isEmpty() || value.size() > 48 || value != value.trimmed()
                || forbidden.match(value).hasMatch()) continue;
            auto& target = key == language ? exact : general;
            if (!target.isEmpty()) return fallback;
            target = value;
        }
        if (!exact.isEmpty()) return exact;
        if (!general.isEmpty()) return general;
    }
    return fallback;
}

bool NotationPageModel::extensionToolbarDividerBefore(const QString& commandId) const
{
    const auto bundles = extensionsProvider()->manifestList(muse::extensions::Filter::Enabled);
    for (const auto& bundle : bundles) {
        if (extensionToolbarLayout(bundle) == ExtensionToolbarLayout::Standard) continue;
        const auto part = bundle.contributes.find("toolbarDividers");
        if (part == bundle.contributes.end() || part->second.size() > 16) continue;
        for (const auto& divider : part->second) {
            if (divider.size() != 1 || !divider.contains("before")) continue;
            const auto action = bundle.action(divider.at("before").toString());
            if (action.isValid() && action.showOnToolbar
                && QString::fromStdString(muse::extensions::makeCommand(bundle.uri, action.code).toString()) == commandId) {
                return true;
            }
        }
    }
    return false;
}

int NotationPageModel::extensionToolbarIcon(const QString& commandId) const
{
    const auto enabled = extensionsProvider()->manifestList(muse::extensions::Filter::Enabled);
    for (const auto& manifest : enabled) {
        for (const auto& action : manifest.actions) {
            if (action.showOnToolbar
                && QString::fromStdString(muse::extensions::makeCommand(manifest.uri, action.code).toString()) == commandId) {
                return static_cast<int>(action.icon);
            }
        }
    }
    return static_cast<int>(muse::ui::IconCode::Code::NONE);
}

QUrl NotationPageModel::extensionToolbarIconAsset(const QString& commandId) const
{
    static const QRegularExpression localPng(QStringLiteral(
        R"(\A(?:[a-zA-Z0-9][a-zA-Z0-9_-]{0,47}/)?[a-zA-Z0-9][a-zA-Z0-9_.-]{0,79}\.png\z)"));
    const std::string requested = commandId.toStdString();
    for (const auto& bundle : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
        const auto entries = bundle.contributes.find("toolbarIcons");
        if (entries == bundle.contributes.end() || entries->second.size() > 32) {
            continue;
        }
        QString asset;
        for (const auto& row : entries->second) {
            if (row.size() != 2 || row.find("code") == row.end() || row.find("asset") == row.end()) continue;
            const auto code = row.at("code").toString();
            if (muse::extensions::makeCommand(bundle.uri, code).toString() != requested) continue;
            if (!asset.isEmpty()) return {};
            asset = QString::fromStdString(row.at("asset").toString());
            if (!localPng.match(asset).hasMatch()) return {};
        }
        if (asset.isEmpty()) continue;
        bool declared = false;
        for (const auto& action : bundle.actions) {
            if (action.showOnToolbar && muse::extensions::makeCommand(bundle.uri, action.code).toString() == requested) {
                declared = true;
                break;
            }
        }
        if (!declared) return {};
        const auto root = QFileInfo(bundle.path.toQString()).dir().canonicalPath();
        if (root.isEmpty()) return {};
        const auto expected = QDir(root).filePath(asset);
        const QFileInfo icon(expected);
        if (!icon.isFile() || icon.size() > 64 * 1024 || icon.canonicalFilePath() != expected) return {};
        QImageReader reader(expected, "png");
        reader.setAutoDetectImageFormat(false);
        const auto size = reader.size();
        if (!size.isValid() || size.width() > 96 || size.height() > 96) return {};
        return QUrl::fromLocalFile(expected);
    }
    return {};
}

bool NotationPageModel::extensionSelectionReady() const
{
    const auto notation = projectSession()->currentNotation();
    const auto interaction = notation ? notation->interaction() : nullptr;
    if (!interaction || !interaction->selection() || !interaction->noteInput()) return false;
    const auto input = extensionInputActivity();
    return !(input && input->hasActiveTool()) && !interaction->noteInput()->isNoteInputMode()
           && !interaction->isTextEditingStarted() && !interaction->isEditingElement()
           && !interaction->isGripEditStarted() && interaction->selection()->isNone();
}

bool NotationPageModel::extensionSelectionMode() const
{
    const auto notation = projectSession()->currentNotation();
    const auto interaction = notation ? notation->interaction() : nullptr;
    if (!interaction || !interaction->noteInput()) return false;
    const auto input = extensionInputActivity();
    // Selection is the default interaction mode, not the absence of a selection.
    return !(input && input->hasActiveTool()) && !interaction->noteInput()->isNoteInputMode()
           && !interaction->isTextEditingStarted();
}

QStringList NotationPageModel::selectionToolbarIds(const char* state) const
{
    QStringList ids;
    for (const auto& bundle : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
        const auto entries = bundle.contributes.find("toolbarState");
        if (entries == bundle.contributes.end() || entries->second.size() > 32) continue;
        for (const auto& row : entries->second) {
            if (row.size() != 2 || !row.contains("code") || !row.contains("when")
                || row.at("when").toString() != state) continue;
            const auto code = row.at("code").toString();
            const auto action = bundle.action(code);
            if (action.isValid() && action.showOnToolbar) {
                ids << QString::fromStdString(muse::extensions::makeCommand(bundle.uri, action.code).toString());
            }
        }
    }
    return ids;
}

QStringList NotationPageModel::extensionToolToolbarIds(bool activeOnly) const
{
    const auto input = extensionInputActivity();
    if (activeOnly && (!input || !input->hasActiveTool())) {
        return {};
    }
    QStringList ids;
    for (const auto& bundle : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
        const auto entries = bundle.contributes.find("toolbarState");
        if (entries == bundle.contributes.end() || entries->second.size() > 32) {
            continue;
        }
        for (const auto& row : entries->second) {
            if (row.size() != 3 || !row.contains("code") || !row.contains("when") || !row.contains("script")
                || row.at("when").toString() != "tool-active") {
                continue;
            }
            const auto script = row.at("script").toQString();
            const auto action = bundle.action(row.at("code").toString());
            if (action.isValid() && action.showOnToolbar && !script.isEmpty() && script.size() <= 160
                && (!activeOnly || input->isActiveTool(bundle.uri, script))) {
                ids << QString::fromStdString(muse::extensions::makeCommand(bundle.uri, action.code).toString());
            }
        }
    }
    return ids;
}

QStringList NotationPageModel::stackedExtensionToolbarIds() const
{
    QStringList result;
    for (const auto& bundle : extensionsProvider()->manifestList(muse::extensions::Filter::Enabled)) {
        if (!usesStackedToolbar(bundle)) continue;
        for (const auto& action : bundle.actions) {
            if (action.showOnToolbar) {
                result << QString::fromStdString(muse::extensions::makeCommand(bundle.uri, action.code).toString());
            }
        }
    }
    return result;
}

QString NotationPageModel::extensionsToolBarName() const
{
    return EXTENSIONS_TOOLBAR_NAME;
}

QString NotationPageModel::stackedExtensionsToolBarName() const
{
    return STACKED_EXTENSIONS_TOOLBAR_NAME;
}

QString NotationPageModel::palettesPanelName() const
{
    return PALETTES_PANEL_NAME;
}

QString NotationPageModel::layoutPanelName() const
{
    return LAYOUT_PANEL_NAME;
}

QString NotationPageModel::propertiesPanelName() const
{
    return PROPERTIES_PANEL_NAME;
}

QString NotationPageModel::selectionFiltersPanelName() const
{
    return SELECTION_FILTERS_PANEL_NAME;
}

QString NotationPageModel::undoHistoryPanelName() const
{
    return UNDO_HISTORY_PANEL_NAME;
}

QString NotationPageModel::mixerPanelName() const
{
    return MIXER_PANEL_NAME;
}

QString NotationPageModel::pianoKeyboardPanelName() const
{
    return PIANO_KEYBOARD_PANEL_NAME;
}

QString NotationPageModel::timelinePanelName() const
{
    return TIMELINE_PANEL_NAME;
}

QString NotationPageModel::percussionPanelName() const
{
    return PERCUSSION_PANEL_NAME;
}

QString NotationPageModel::statusBarName() const
{
    return NOTATION_STATUSBAR_NAME;
}

void NotationPageModel::onNotationChanged()
{
    emit extensionSelectionStateChanged();
    INotationPtr notation = projectSession()->currentNotation();
    if (!notation) {
        return;
    }

    INotationNoteInputPtr noteInput = notation->interaction()->noteInput();
    noteInput->stateChanged().onNotify(this, [this]() {
        emit extensionSelectionStateChanged();
        scheduleUpdatePercussionPanelVisibility();
    }, Asyncable::Mode::SetReplace /* FIXME */);

    INotationInteractionPtr notationInteraction = notation->interaction();
    notationInteraction->selectionChanged().onNotify(this, [this]() {
        emit extensionSelectionStateChanged();
        scheduleUpdatePercussionPanelVisibility();
    }, Asyncable::Mode::SetReplace /* FIXME */);
    notationInteraction->textEditingChanged().onNotify(this, [this]() {
        emit extensionSelectionStateChanged();
    }, Asyncable::Mode::SetReplace);
    notationInteraction->isEditingElementChanged().onNotify(this, [this]() {
        emit extensionSelectionStateChanged();
    }, Asyncable::Mode::SetReplace);
}

void NotationPageModel::toggleDock(const QString& name)
{
    if (name == NOTATION_NAVIGATOR_PANEL_NAME) {
        appShellState()->setIsNotationNavigatorVisible(!isNavigatorVisible());
        emit isNavigatorVisibleChanged();
        return;
    }

    if (name == NOTATION_BRAILLE_PANEL_NAME) {
        brailleConfiguration()->setBraillePanelEnabled(!isBraillePanelVisible());
        emit isBraillePanelVisibleChanged();
        return;
    }

    commandDispatcher()->dispatch(dock::DOCK_TOGGLE_COMMAND, { { "dock_name", muse::Val(name) } });
}

void NotationPageModel::scheduleUpdatePercussionPanelVisibility()
{
    if (m_updatePercussionPanelVisibilityScheduled) {
        return;
    }

    m_updatePercussionPanelVisibilityScheduled = true;

    //! NOTE: ensure we don't update it multiple times in succession
    muse::async::Async::call(this, [this]() {
        doUpdatePercussionPanelVisibility();
        m_updatePercussionPanelVisibilityScheduled = false;
    });
}

void NotationPageModel::doUpdatePercussionPanelVisibility()
{
    TRACEFUNC;

    //! NOTE: If the user is entering percussion notes with the piano keyboard, we can assume that they
    //! don't want the percussion panel to auto-show...
    const muse::dock::IDockWindow* window = dockWindowProvider()->window();
    if (!window || window->isDockOpen(PIANO_KEYBOARD_PANEL_NAME)) {
        return;
    }

    auto setPercussionPanelOpen = [this, window](bool open) {
        if (open == window->isDockOpen(PERCUSSION_PANEL_NAME)) {
            return;
        }

        commandDispatcher()->dispatch(dock::DOCK_SET_OPEN_COMMAND,
                                      { { "dock_name", muse::Val(PERCUSSION_PANEL_NAME) }, { "open", muse::Val(open) } });
    };

    const PercussionPanelAutoShowMode autoShowMode = notationSceneConfiguration()->percussionPanelAutoShowMode();
    const INotationPtr notation = projectSession()->currentNotation();
    if (!notation || !notation->elements() || autoShowMode == PercussionPanelAutoShowMode::NEVER) {
        return;
    }

    const INotationNoteInputPtr noteInput = notation->interaction()->noteInput();
    const bool autoClose = notationSceneConfiguration()->autoClosePercussionPanel();
    if (noteInput && !noteInput->isNoteInputMode() && autoShowMode == PercussionPanelAutoShowMode::UNPITCHED_STAFF_NOTE_INPUT) {
        if (autoClose) {
            setPercussionPanelOpen(false);
        }
        return;
    }

    const Score* score = notation->elements()->msScore();
    if (score) {
        const InputState& inputState = score->inputState();
        const Staff* staff = inputState.staff();
        if (inputState.noteEntryMode() && staff && staff->isDrumStaff(inputState.tick())) {
            setPercussionPanelOpen(true);
            return;
        }
    }

    const INotationSelectionPtr selection = notation->interaction()->selection();
    if (!score || !selection || selection->isNone()) {
        if (autoClose) {
            setPercussionPanelOpen(false);
        }
        return;
    }

    if (selection->isRange()) {
        const INotationSelectionRangePtr rangeSelection = selection->range();
        if (!rangeSelection) {
            if (autoClose) {
                setPercussionPanelOpen(false);
            }
            return;
        }
        for (const Part* p : rangeSelection->selectedParts()) {
            if (p->hasDrumStaff()) {
                continue;
            }
            if (autoClose) {
                setPercussionPanelOpen(false);
            }
            return;
        }
    } else {
        for (const EngravingItem* e : selection->elements()) {
            const Staff* staff = e->staff();
            if (staff && staff->isDrumStaff(e->tick())) {
                continue;
            }
            if (autoClose) {
                setPercussionPanelOpen(false);
            }
            return;
        }
    }

    setPercussionPanelOpen(true);
}

void NotationPageModel::scheduleUpdateExtensionsToolBarVisibility()
{
    if (m_updateExtensionsToolBarVisibilityScheduled) {
        return;
    }

    m_updateExtensionsToolBarVisibilityScheduled = true;

    //! NOTE: ensure we don't update it multiple times in succession
    muse::async::Async::call(this, [this]() {
        doUpdateExtensionsToolBarVisibility();
        m_updateExtensionsToolBarVisibilityScheduled = false;
    });
}

void NotationPageModel::doUpdateExtensionsToolBarVisibility()
{
    const muse::dock::IDockWindow* window = dockWindowProvider()->window();
    // Dock commands resolve names in the active page, not in this model's owner.
    if (!m_pageActive || !window) {
        return;
    }

    auto setExtensionsToolBarOpen = [this, window](const DockName& name, bool open) {
        if (open == window->isDockOpen(name)) {
            return;
        }

        commandDispatcher()->dispatch(dock::DOCK_SET_OPEN_COMMAND,
                                      { { "dock_name", muse::Val(name) }, { "open", muse::Val(open) } });
    };

    const auto filter = extensionToolbarVisibility();
    bool standard = false;
    bool stacked = false;
    muse::extensions::ManifestList enabledExtensions = extensionsProvider()->manifestList(muse::extensions::Filter::Enabled);
    for (const muse::extensions::Manifest& m : enabledExtensions) {
        for (const muse::extensions::Action& a : m.actions) {
            if (!a.showOnToolbar || (filter && filter->isHidden(m.uri, a.code))) {
                continue;
            }

            if (usesStackedToolbar(m)) {
                stacked = true;
            } else {
                standard = true;
            }
            break;
        }
    }

    setExtensionsToolBarOpen(EXTENSIONS_TOOLBAR_NAME, standard);
    setExtensionsToolBarOpen(STACKED_EXTENSIONS_TOOLBAR_NAME, stacked);
}
