// SPDX-License-Identifier: GPL-3.0-only
#include "notationanchors.h"

#include <cmath>

#include "engraving/dom/chord.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/editslur.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationconfiguration.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationundostack.h"
#include "notationscene/qml/MuseScore/NotationScene/notationviewinputcontroller.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace reprise {
NotationAnchors::NotationAnchors(IControlledView& view, const INotationConfiguration& configuration)
    : m_view(view), m_configuration(configuration)
{
}

void NotationAnchors::begin(const INotationPtr& notation, std::function<void()> onInvalidated)
{
    clear();
    if (notation && notation->interaction() == m_view.notationInteraction()) {
        m_notation = notation;
        m_undoIndex = notation->undoStack()->currentStateIndex();
        m_changes = notation->undoStack()->changesChannel();
        m_changes.onReceive(this, [this, onInvalidated = std::move(onInvalidated)](const ScoreChanges&) {
            m_notation.reset();
            ++m_generation;
            if (onInvalidated) {
                onInvalidated();
            }
        });
    }
}

void NotationAnchors::clear()
{
    m_changes.disconnect(this);
    m_notation.reset();
    ++m_generation;
}

INotationPtr NotationAnchors::activeNotation() const
{
    const auto notation = m_notation.lock();
    if (!notation || notation->interaction() != m_view.notationInteraction()
        || m_undoIndex != notation->undoStack()->currentStateIndex()) {
        return {};
    }
    const Score* score = notation->elements()->msScore();
    return score && !score->undoStack()->hasActiveTransaction() ? notation : nullptr;
}

std::optional<NotationAnchors::ChordAnchor> NotationAnchors::hitChord(const QPointF& viewPosition) const
{
    const auto notation = activeNotation();
    const double scale = m_view.currentScaling();
    if (!notation || scale <= 0.0 || !std::isfinite(scale)
        || !std::isfinite(viewPosition.x()) || !std::isfinite(viewPosition.y())) {
        return {};
    }

    const auto logicalPos = m_view.toLogical(viewPosition);
    const float width = static_cast<float>(m_configuration.selectionProximity() * 0.5 / scale);
    const auto hits = notation->interaction()->hitElements(logicalPos, width);
    for (auto it = hits.rbegin(); it != hits.rend(); ++it) {
        const auto* element = *it;
        const Note* note = element->isNote() ? toNote(element) : nullptr;
        const Chord* chord = note ? note->chord() : (element->isChord() ? toChord(element) : nullptr);
        if (!chord || chord->isGrace() || chord->score() != notation->elements()->msScore()) {
            continue;
        }
        ChordAnchor anchor;
        anchor.m_tick = chord->tick();
        anchor.m_track = chord->track();
        anchor.m_identity = chord;
        const Note* anchorNote = note ? note : chord->upNote();
        anchor.m_position = anchorNote ? anchorNote->canvasPos() : chord->canvasPos();
        anchor.m_generation = m_generation;
        return anchor;
    }
    return {};
}

Chord* NotationAnchors::resolve(const ChordAnchor& anchor) const
{
    const auto notation = activeNotation();
    if (!notation || anchor.m_generation != m_generation) {
        return nullptr;
    }
    Score* score = notation->elements()->msScore();
    const Segment* segment = score->tick2segment(anchor.m_tick, true, SegmentType::ChordRest);
    EngravingItem* item = segment ? segment->element(anchor.m_track) : nullptr;
    return item && item == anchor.m_identity ? toChord(item) : nullptr;
}

bool NotationAnchors::isValid(const ChordAnchor& anchor) const
{
    return resolve(anchor) != nullptr;
}

bool NotationAnchors::addSlur(const ChordAnchor& from, const ChordAnchor& to)
{
    const auto notation = activeNotation();
    auto* start = resolve(from);
    auto* end = resolve(to);
    if (!notation || !start || !end || start->track() != end->track() || start->tick() >= end->tick()) {
        return false;
    }
    const auto* startMeasure = start->findMeasure();
    const auto* endMeasure = end->findMeasure();
    if (!startMeasure || !endMeasure || !startMeasure->system() || startMeasure->system() != endMeasure->system()) {
        return false;
    }
    auto* score = notation->elements()->msScore();
    auto undoStack = notation->undoStack();
    if (score->readOnly() || undoStack->isLocked()) {
        return false;
    }
    const auto oldIndex = undoStack->currentStateIndex();
    undoStack->transaction(muse::TranslatableString("reprise", "Add slur"), [&](Transaction& transaction) {
        EditSlur::addSlur(transaction, score, start, end, nullptr);
    });
    return undoStack->currentStateIndex() != oldIndex;
}
}
