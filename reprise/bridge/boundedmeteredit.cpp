// SPDX-License-Identifier: GPL-3.0-only
#include "boundedmeteredit.h"

#include <algorithm>

#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationundostack.h"
#include "translation.h"

namespace reprise {
using namespace mu::engraving;

MeterEditResult applyBoundedMeter(mu::notation::INotationUndoStack& undo, Measure& first, const Measure& last,
                                  const TimeSig& signature)
{
    auto* score = first.score() ? first.score()->masterScore() : nullptr;
    if (!score || first.score() != score || last.score() != score || last.tick() < first.tick()
        || !score->nstaves() || undo.isLocked() || score->undoStack()->hasActiveTransaction()) {
        return MeterEditResult::InvalidTarget;
    }
    const auto scores = score->scoreList();
    if (std::any_of(scores.cbegin(), scores.cend(), [](const Score* linked) { return !linked || linked->readOnly(); })) {
        return MeterEditResult::InvalidTarget;
    }

    const Fraction meter = signature.sig();
    if (!meter.isValid() || meter.numerator() <= 0 || meter.numerator() > 128
        || meter.denominator() <= 0 || meter.denominator() > 64 || signature.isLocal()) {
        return MeterEditResult::InvalidSignature;
    }
    const Fraction start = first.tick();
    const Fraction end = last.endTick();
    const Fraction originalEnd = score->endTick();
    auto* boundary = end < originalEnd ? score->tick2measure(end) : nullptr;
    if (end <= start || end > originalEnd || score->tick2measure(start) != &first
        || score->tick2measure(last.tick()) != &last) {
        return MeterEditResult::InvalidTarget;
    }

    // Reject unsupported structure before touching the score. Check pickups
    // before divisibility, so the caller can report the actual obstacle.
    for (const Measure* measure = &first; measure && measure->tick() < end; measure = measure->nextMeasure()) {
        if (measure->ticks() != measure->timesig()) {
            return MeterEditResult::PickupOrIrregularMeasure;
        }
        if (measure != &first && measure->first(SegmentType::TimeSig)) {
            return MeterEditResult::ExistingInternalChange;
        }
        if (measure->endTick() < end && (measure->sectionBreak() || measure->next() != measure->nextMeasure())) {
            return MeterEditResult::InterruptedRange;
        }
        for (const Staff* staff : score->staves()) {
            if (staff->timeStretch(measure->tick()) != Fraction(1, 1)) {
                return MeterEditResult::LocalMeter;
            }
        }
    }
    if (end < originalEnd && (!boundary || boundary->tick() != end)) {
        return MeterEditResult::InvalidTarget;
    }
    const Fraction rewrittenMeasures = ((end - start) / meter).reduced();
    if (rewrittenMeasures.denominator() != 1 || rewrittenMeasures.numerator() > 4096) {
        return MeterEditResult::IncompleteNewMeasure;
    }

    const auto* restore = boundary ? score->staff(0)->timeSig(end) : nullptr;
    if (boundary && (!restore || restore->isLocal())) {
        return MeterEditResult::LocalMeter;
    }
    const Fraction restoreMeter = boundary ? boundary->timesig() : Fraction(0, 1);
    const auto* original = score->staff(0)->timeSig(start);
    if (original && meter.identical(first.timesig()) && *original == signature) {
        return MeterEditResult::Applied; // No explicit copy or Undo for the identical effective meter.
    }

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Change time signature"));
    auto* transaction = score->transactionManager()->currentTransaction();
    if (!transaction) {
        undo.rollbackChanges();
        return MeterEditResult::NativeRewriteFailed;
    }

    // Native rebar stops at an explicit time signature. If there is none
    // at the far boundary, install the old effective signature there first.
    if (boundary && !boundary->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))) {
        EditTimeSig::addTimeSig(*transaction, score, boundary, 0, Factory::copyTimeSig(*restore), false);
        if (score->tick2measure(end) != boundary || !boundary->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))) {
            undo.rollbackChanges();
            return MeterEditResult::NativeRewriteFailed;
        }
    }
    EditTimeSig::addTimeSig(*transaction, score, &first, 0, Factory::copyTimeSig(signature), false);
    const auto* installed = score->staff(0)->timeSig(start);
    if (!installed || !(*installed == signature) || score->endTick() != originalEnd
        || (boundary && (score->tick2measure(end) != boundary || !boundary->timesig().identical(restoreMeter)))) {
        undo.rollbackChanges();
        return MeterEditResult::NativeRewriteFailed;
    }
    undo.commitChanges();
    return MeterEditResult::Applied;
}
}
