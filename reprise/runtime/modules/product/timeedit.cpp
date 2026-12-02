// SPDX-License-Identifier: GPL-3.0-only

#include "timeedit.h"

#include <algorithm>

#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/transaction/transaction.h"
#include "notation/inotationundostack.h"
#include "translation.h"

namespace reprise {
using namespace mu::engraving;

bool applyTimeSignature(mu::notation::INotationUndoStack& undo, Measure& first, const Measure* last, const TimeSig& signature)
{
    MasterScore* score = first.score()->masterScore();
    const Fraction start = first.tick();
    const Fraction originalEnd = score->endTick();
    const Fraction meter = signature.sig();
    const auto scores = score->scoreList();
    if (undo.isLocked() || !meter.isValid() || meter.numerator() <= 0 || !score->nstaves()
        || (last && (last->score() != first.score() || last->tick() < start))
        || std::any_of(scores.begin(), scores.end(), [](const Score* linked) { return linked->readOnly(); })) {
        return false;
    }

    Measure* anchor = score->tick2measure(start);
    if (!anchor || anchor->tick() != start) {
        return false;
    }

    const Fraction end = last ? last->endTick() : originalEnd;
    Measure* boundary = last && end < originalEnd ? score->tick2measure(end) : nullptr;
    const TimeSig* restore = nullptr;
    if (last) {
        // A bounded rewrite must leave the following music at the original tick.
        if (end > originalEnd || (end < originalEnd && !boundary) || ((end - start) / meter).reduced().denominator() != 1
            || (boundary && boundary->tick() != end)) {
            return false;
        }
        for (const Measure* measure = anchor; measure && measure->tick() < end; measure = measure->nextMeasure()) {
            if ((measure != anchor && measure->first(SegmentType::TimeSig)) || measure->ticks() != measure->timesig()
                || (measure->endTick() < end && (measure->sectionBreak() || measure->next() != measure->nextMeasure()))) {
                return false;
            }
            for (const Staff* staff : score->staves()) {
                if (staff->timeStretch(measure->tick()) != Fraction(1, 1)) {
                    return false;
                }
            }
        }
        if (boundary) {
            restore = score->staff(0)->timeSig(end);
            if (!restore || restore->isLocal()) {
                return false;
            }
        }
    }

    const Fraction restoreMeter = boundary ? boundary->timesig() : Fraction(0, 1);
    undo.prepareChanges(muse::TranslatableString("reprise", "Cambia indicazione metrica"));
    Transaction* tx = score->transactionManager()->currentTransaction();
    if (!tx) {
        undo.rollbackChanges();
        return false;
    }
    if (boundary && !boundary->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))) {
        EditTimeSig::addTimeSig(*tx, score, boundary, 0, Factory::copyTimeSig(*restore), false);
        if (score->tick2measure(end) != boundary || !boundary->findSegmentR(SegmentType::TimeSig, Fraction(0, 1))) {
            undo.rollbackChanges();
            return false;
        }
    }

    EditTimeSig::addTimeSig(*tx, score, anchor, 0, Factory::copyTimeSig(signature), false);
    const auto* applied = score->staff(0)->timeSig(start);
    if (!applied || !(*applied == signature)
        || (last && (score->endTick() != originalEnd
                     || (boundary && (score->tick2measure(end) != boundary || !boundary->timesig().identical(restoreMeter)))))) {
        undo.rollbackChanges();
        return false;
    }
    undo.commitChanges();
    return true;
}
}
