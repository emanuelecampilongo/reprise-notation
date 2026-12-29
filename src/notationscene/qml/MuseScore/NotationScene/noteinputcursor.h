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
#ifndef MU_NOTATION_NOTEINPUTCURSOR_H
#define MU_NOTATION_NOTEINPUTCURSOR_H

#include <QColor>
#include <QThread>
#include <optional>
#include "inotationviewinputhook.h"

#include "modularity/ioc.h"
#include "project/iprojectsession.h"
#include "notation/inotationconfiguration.h"

namespace mu::notation {
// Built in GUI polish. No tool, session, selection or score references cross into paint.
struct NoteInputPresentation {
    bool headOnly = false;
    QColor accent;
    std::vector<muse::RectF> marks;

    static NoteInputPresentation capture(INotationViewInputHook* hook, const QColor& accent,
                                         const std::optional<NoteInputOverlayGeometry>& geometry)
    {
        if (!hook || !QThread::isMainThread()) return {};
        NoteInputPresentation result;
        result.headOnly = hook->noteInputPreviewHeadOnly();
        if (geometry && accent.isValid()) {
            result.accent = accent;
            result.marks = hook->noteInputOverlay(*geometry);
        }
        return result;
    }
};

class NoteInputCursor : public muse::Contextable
{
    muse::GlobalInject<INotationConfiguration> configuration;
    muse::ContextInject<project::IProjectSession> projectSession = { this };

public:
    NoteInputCursor(const muse::modularity::ContextPtr& iocCtx, bool isThinLine = false);

    void paint(muse::draw::Painter* painter);
    static std::optional<NoteInputOverlayGeometry> overlayGeometry(const INotationNoteInput& input);
    static bool paintOverlay(muse::draw::Painter* painter, const NoteInputPresentation& presentation);

private:
    INotationNoteInputPtr currentNoteInput() const;

    bool m_isThinLine = false;
};
}

#endif // MU_NOTATION_NOTEINPUTCURSOR_H
