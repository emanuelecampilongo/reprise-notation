// SPDX-License-Identifier: GPL-3.0-only

#include "clefedit.h"

#include <algorithm>
#include <vector>

#include "engraving/dom/cleflist.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/editing/editclef.h"
#include "engraving/editing/transaction/transaction.h"
#include "notation/inotationundostack.h"
#include "translation.h"

namespace reprise {
namespace {
using namespace mu::engraving;

Clef* clefAt(Staff& staff, const Fraction& tick)
{
    Measure* measure = staff.score()->tick2measure(tick);
    if (!measure) {
        return nullptr;
    }
    const auto at = [&staff](Segment* segment) {
        EngravingItem* item = segment ? segment->element(staff.idx() * VOICES) : nullptr;
        return item && item->isClef() && !item->generated() ? toClef(item) : nullptr;
    };
    if (Clef* clef = at(measure->findSegment(SegmentType::Clef, tick))) {
        return clef;
    }
    if (tick == measure->tick()) {
        if (Clef* clef = at(measure->findSegmentR(SegmentType::HeaderClef, Fraction(0, 1)))) {
            return clef;
        }
        if (Measure* previous = measure->prevMeasure()) {
            return at(previous->findSegmentR(SegmentType::Clef, previous->ticks()));
        }
    }
    return nullptr;
}

bool compatible(const Staff& staff, const Fraction& tick, ClefType type)
{
    const StaffGroup staffGroup = staff.staffType(tick)->group();
    const StaffGroup clefGroup = ClefInfo::staffGroup(type);
    return staffGroup == clefGroup || (staffGroup == StaffGroup::JIANPU && clefGroup == StaffGroup::STANDARD);
}

bool alignedAt(const Staff& reference, const Staff& linked, const Fraction& tick)
{
    const Measure* original = reference.score()->tick2measure(tick);
    const Measure* target = linked.score()->tick2measure(tick);
    if (!original || !target || linked.score()->readOnly() || original->tick() != target->tick()) {
        return false;
    }
    const Measure* previous = original->prevMeasure();
    const Measure* linkedPrevious = target->prevMeasure();
    return previous ? linkedPrevious && previous->tick() == linkedPrevious->tick() : !linkedPrevious;
}

struct Boundary {
    Staff* staff = nullptr;
    Clef* explicitClef = nullptr;
    ClefTypeList original;
};
}

bool applyClef(mu::notation::INotationUndoStack& undo, Staff& staff, Measure& first, Measure* last, ClefType type)
{
    auto* score = staff.score();
    if (type <= ClefType::INVALID || type >= ClefType::MAX || score->readOnly() || undo.isLocked()
        || first.score() != score || (last && (last->score() != score || last->tick() < first.tick()))) {
        return false;
    }

    const Fraction start = first.tick();
    const Fraction end = last ? last->endTick() : start;
    const auto linked = staff.staffList();
    if (linked.empty() || !std::all_of(linked.begin(), linked.end(), [&](Staff* entry) {
        return compatible(*entry, start, type) && alignedAt(staff, *entry, start);
    })) {
        return false;
    }

    std::vector<Clef*> internal;
    std::vector<Boundary> boundaries;
    Measure* restoreMeasure = last ? last->nextMeasure() : nullptr;

    if (last) {
        auto& clefs = staff.clefList();
        for (auto it = clefs.upper_bound(start.ticks()); it != clefs.end() && it->first < end.ticks(); ++it) {
            const Fraction tick = Fraction::fromTicks(it->first);
            Clef* clef = clefAt(staff, tick);
            if (!clef || clef->forInstrumentChange() || !std::all_of(linked.begin(), linked.end(), [&](Staff* entry) {
                Clef* linkedClef = clefAt(*entry, tick);
                return linkedClef && (linkedClef == clef || clef->isLinked(linkedClef))
                       && compatible(*entry, tick, type) && alignedAt(staff, *entry, tick);
            })) {
                return false;
            }
            internal.push_back(clef);
        }

        // If a linked staff contains a clef that is absent from the source, native
        // EditClef cannot name it from the source without creating another change.
        for (Staff* entry : linked) {
            auto& otherClefs = entry->clefList();
            for (auto it = otherClefs.upper_bound(start.ticks()); it != otherClefs.end() && it->first < end.ticks(); ++it) {
                if (!clefs.contains(it->first)) {
                    return false;
                }
            }
            if (restoreMeasure) {
                if (entry->score()->endTick() <= end || !alignedAt(staff, *entry, end)) {
                    return false;
                }
                boundaries.push_back({ entry, clefAt(*entry, end), entry->clefType(end) });
            }
        }
        if (!boundaries.empty()) {
            const bool hasExplicitBoundary = boundaries.front().explicitClef != nullptr;
            if (!std::all_of(boundaries.begin(), boundaries.end(), [hasExplicitBoundary](const Boundary& boundary) {
                return (boundary.explicitClef != nullptr) == hasExplicitBoundary;
            })) {
                return false;
            }
        }
    }

    undo.prepareChanges(muse::TranslatableString("reprise/clef", "Change Clef"));
    Transaction* tx = score->transactionManager()->currentTransaction();
    if (!tx) {
        undo.rollbackChanges();
        return false;
    }
    Clef* existingStart = clefAt(staff, start);
    auto* initialAnchor = existingStart ? static_cast<EngravingItem*>(existingStart) : &first;
    EditClef::undoChangeClef(*tx, score, &staff, initialAnchor, type);

    for (Clef* clef : internal) {
        EditClef::undoChangeClef(*tx, score, &staff, clef, type);
    }

    if (!boundaries.empty() && !boundaries.front().explicitClef) {
        const auto restore = std::find_if(boundaries.begin(), boundaries.end(), [&](const Boundary& boundary) {
            return boundary.staff->clefType(end) != boundary.original;
        });
        if (restore != boundaries.end()) {
            EditClef::undoChangeClef(*tx, score, &staff, restoreMeasure, restore->original.concertClef);
            for (const Boundary& boundary : boundaries) {
                Clef* clef = clefAt(*boundary.staff, end);
                if (!clef) {
                    undo.rollbackChanges();
                    return false;
                }
                if (boundary.staff->clefType(end) != boundary.original) {
                    tx->push(new ChangeClefType(clef, boundary.original.concertClef, boundary.original.transposingClef));
                }
            }
        }
    }

    const bool intervalMatches = std::all_of(linked.begin(), linked.end(), [&](Staff* entry) {
        return entry->clef(start) == type && std::all_of(internal.begin(), internal.end(), [&](const Clef* clef) {
            return entry->clef(clef->tick()) == type;
        });
    });
    const bool boundariesMatch = std::all_of(boundaries.begin(), boundaries.end(), [&](const Boundary& boundary) {
        return boundary.staff->clefType(end) == boundary.original
               && (!boundary.explicitClef || clefAt(*boundary.staff, end) == boundary.explicitClef);
    });
    if (!intervalMatches || !boundariesMatch) {
        undo.rollbackChanges();
        return false;
    }

    undo.commitChanges();
    return true;
}
}
