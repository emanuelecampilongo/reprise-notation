// SPDX-License-Identifier: GPL-3.0-only
#include "passagecopyeditor.h"
#include <utility>
#include "engraving/dom/mscore.h"
#include "engraving/dom/score.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "playback/iplaybackcontroller.h"
#include "modularity/ioc.h"

namespace reprise {
using namespace mu::engraving;
using namespace mu::notation;

PassageCopyEditor::PassageCopyEditor(const std::shared_ptr<mu::project::IProjectSession>& project,
                                     const INotationPtr& notation, CopyArea source, CopyArea target,
                                     bool markingsOnly, std::function<bool()> live)
    : m_project(project), m_notation(notation), m_source(source), m_target(target), m_markings(markingsOnly),
      m_live(std::move(live))
{
    auto* score = notation && notation->elements() ? notation->elements()->msScore() : nullptr;
    if (score && score->undoStack()) m_revision = score->undoStack()->editRevision();
}

INotationPtr PassageCopyEditor::resolve() const
{
    const auto project = m_project.lock();
    const auto notation = m_notation.lock();
    if (m_consumed || !m_live || !m_live() || !project || !notation || notation != project->currentNotation()
        || copyableMeasureRange(notation) != std::optional(m_source)) return {};
    auto* score = notation->elements()->msScore();
    const auto ctx = notation->iocContext();
    const auto playback = ctx ? muse::modularity::ioc(ctx)->resolve<mu::playback::IPlaybackController>("reprise_bridge") : nullptr;
    return score && score->undoStack() && score->undoStack()->editRevision() == m_revision
           && (!playback || !playback->isPlaying()) && measureBoundariesMatch(*score, m_source, m_target)
           ? notation : nullptr;
}

bool PassageCopyEditor::available() const
{
    return bool(resolve());
}

QVariantMap PassageCopyEditor::copyLimits() const
{
    const auto notation = resolve();
    if (!notation || m_markings) return {};
    const auto* score = notation->elements()->msScore();
    const auto count = [&](CopyDirection direction) {
        for (int i = 1; i <= 32; ++i) {
            const auto planned = planCopies(m_source, m_target, score->endTick(), score->nstaves(), direction, i);
            if (!planned || !measureBoundariesMatch(*score, m_source, planned->back())) return i - 1;
        }
        return 32;
    };
    return {{ "following", count(CopyDirection::AcrossMeasures) }, { "below", count(CopyDirection::DownStaves) }};
}

QString PassageCopyEditor::copyFiltered(bool articulations, bool dynamics)
{
    const auto notation = resolve();
    if (!notation || !m_markings) return QStringLiteral("stale");
    if (!articulations && !dynamics) return QStringLiteral("empty");
    auto* score = notation->elements()->msScore();
    if (!copyAreaMarkings(*score, *notation->undoStack(), m_source, m_target, articulations, dynamics))
        return QStringLiteral("empty");
    m_consumed = true;
    return QStringLiteral("applied");
}

QString PassageCopyEditor::copyMultiple(bool down, int count)
{
    const auto notation = resolve();
    if (!notation || m_markings) return QStringLiteral("stale");
    const auto limits = copyLimits();
    if (count < 1 || count > limits.value(down ? QStringLiteral("below") : QStringLiteral("following")).toInt())
        return QStringLiteral("unsafe");
    auto* score = notation->elements()->msScore();
    const auto data = notation->interaction()->selection()->mimeData();
    if (!pasteCopies(*score, *notation->undoStack(), m_source, m_target, data,
                     down ? CopyDirection::DownStaves : CopyDirection::AcrossMeasures, count)) {
        MScore::setError(MsError::MS_NO_ERROR);
        return QStringLiteral("unsafe");
    }
    m_consumed = true;
    return QStringLiteral("applied");
}
}
