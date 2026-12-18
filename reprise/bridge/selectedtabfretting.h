// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <QElapsedTimer>

#include "engraving/dom/chord.h"
#include "engraving/dom/input.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stringdata.h"
#include "engraving/editing/editnote.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationundostack.h"

namespace reprise {
// A scoped two-digit numeric edit on the actual selected TAB note, never
// on the caret. The policy supplies the alias, digit and grouping interval.
class SelectedTabFretting final
{
public:
    void reset() { m_pending.reset(); }

    bool editDigit(mu::engraving::Note& note, mu::notation::INotationUndoStack& lookup,
                   int digit, int intervalMs, uint64_t cursorRevision)
    {
        using namespace mu::engraving;
        if (digit < 0 || digit > 9 || intervalMs < 1 || intervalMs > 1500 || !cursorRevision) {
            reset();
            return false;
        }
        auto* score = note.score();
        auto* chord = note.chord();
        auto* staff = note.staff();
        auto* stack = score ? score->undoStack() : nullptr;
        const auto* part = note.originPart();
        const auto tick = note.tick();
        if (!score || !chord || !staff || !part || !stack || score->readOnly() || lookup.isLocked()
            || stack->isLocked() || stack->hasActiveTransaction() || !stack->editRevision()
            || score->inputState().cursorRevision() != cursorRevision || score->selection().isRange()
            || score->selection().isLocked() || score->selection().elements().size() != 1
            || score->selection().elements().front() != &note || !note.selected()
            || !chord->segment() || !chord->measure() || chord->measure()->isMMRest()
            || chord->segment()->cr(chord->track()) != chord || !staff->isTabStaff(tick)
            || chord->isGrace() || chord->links() || staff->links() || note.links() || note.deadNote()
            || note.tieFor() || note.tieBack() || note.incomingPartialTie() || note.outgoingPartialTie()
            || !note.spannerFor().empty() || !note.spannerBack().empty()) {
            reset();
            return false;
        }

        const auto* strings = part->stringData(tick, staff->idx());
        const int string = note.string();
        if (!strings || string < 0 || static_cast<size_t>(string) >= strings->strings()) {
            reset();
            return false;
        }
        const auto beforeIndex = stack->currentIndex();
        const auto pending = m_pending;
        reset();
        const bool combine = pending && pending->score == score && pending->note == &note
            && pending->cursorRevision == cursorRevision && beforeIndex == pending->index
            && stack->editRevision() == pending->editRevision && m_clock.isValid()
            && m_clock.elapsed() < intervalMs && (!pending->changed || !stack->isClean());
        const int fret = combine ? pending->digit * 10 + digit : digit;
        const auto& stringData = strings->stringList().at(strings->strings() - string - 1);
        if (fret > strings->frets() || (fret && stringData.open)) {
            return false;
        }
        const int pitch = strings->getPitch(string, fret, staff, tick);
        if (pitch < 0 || pitch > 127) {
            return false;
        }
        const bool changed = fret != note.fret() || pitch != note.pitch();
        if (changed) {
            lookup.transaction(muse::TranslatableString("undoableAction", "Change fret"), [&](Transaction&) {
                EditNote::undoChangeFretting(score, &note, pitch, string, fret, note.tpc1default(pitch), note.tpc2default(pitch));
            });
            if (stack->currentIndex() != beforeIndex + 1) return false;
            if (combine && pending->changed && beforeIndex > 0 && !stack->canRedo()) {
                // Both adjacent entries are ours, same exact live note. A
                // changed selection/cursor/edit or Save ended the sequence.
                stack->mergeTransactions(beforeIndex - 1);
            }
        }
        if (!combine) {
            m_clock.start();
            m_pending = Digit{score, &note, digit, changed, stack->currentIndex(), stack->editRevision(),
                              score->inputState().cursorRevision()};
        }
        return true;
    }

private:
    struct Digit {
        const mu::engraving::Score* score;
        const mu::engraving::Note* note;
        int digit;
        bool changed;
        size_t index;
        uint64_t editRevision;
        uint64_t cursorRevision;
    };

    std::optional<Digit> m_pending;
    QElapsedTimer m_clock;
};
}
