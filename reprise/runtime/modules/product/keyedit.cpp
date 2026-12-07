// SPDX-License-Identifier: GPL-3.0-only

#include "keyedit.h"

#include <algorithm>
#include <unordered_set>

#include "engraving/dom/barline.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/keylist.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/tie.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transpose.h"
#include "notation/inotationundostack.h"
#include "translation.h"

namespace reprise {
namespace {
using namespace mu::engraving;

struct StaffEdit {
    Staff* staff = nullptr;
    std::vector<Staff*> linked;
    std::vector<Fraction> internal;
    std::vector<KeySigEvent> boundary;
    KeySigEvent restore;
    bool needsRestore = false;
};

KeySigEvent concertEvent(KeySigEvent event)
{
    event.setKey(event.concertKey());
    event.setForInstrumentChange(false);
    return event;
}

bool editableAt(const Staff& staff, const Fraction& tick)
{
    return !staff.score()->readOnly() && tick < staff.score()->endTick() && staff.score()->tick2measure(tick);
}

void addDoubleBarline(StaffEdit& edit, const Fraction& tick)
{
    for (Staff* staff : edit.linked) {
        Measure* current = staff->score()->tick2measure(tick);
        Measure* previous = current && current->tick() == tick ? current->prevMeasure() : nullptr;
        const BarLine* barline = previous ? previous->endBarLine(staff->idx()) : nullptr;
        if (!barline || barline->barLineType() != BarLineType::NORMAL || previous->repeatEnd() || current->repeatStart()) {
            return;
        }
    }

    auto* barline = const_cast<BarLine*>(edit.staff->score()->tick2measure(tick)->prevMeasure()->endBarLine(edit.staff->idx()));
    edit.staff->score()->undoChangeBarLineType(barline, BarLineType::DOUBLE, false);
}

bool transposeContent(Transaction& tx, Score& score, const Measure& first, const Fraction& end, const KeySigEvent& target)
{
    const auto& staves = score.staves();
    const auto pitched = std::find_if(staves.begin(), staves.end(), [&first](const Staff* staff) {
        return staff->isPitchedStaff(first.tick());
    });
    if (target.isAtonal() || std::none_of(staves.begin(), staves.end(), [&first](const Staff* staff) {
        return !staff->isDrumStaff(first.tick());
    })) {
        return false;
    }

    Segment* stop = end < score.endTick() ? score.tick2segment(end, true, SegmentType::All, false) : nullptr;
    if (!first.firstEnabled() || (end < score.endTick() && !stop)) {
        return false;
    }

    const Key source = pitched == staves.end() ? Key::C : (*pitched)->concertKey(first.tick());
    if (source != target.concertKey()) {
        // A tie straddling a boundary would connect notes at different pitches.
        for (Segment* segment = first.firstEnabled(); segment && segment != stop; segment = segment->next1()) {
            if (!segment->isChordRestType()) {
                continue;
            }
            for (const EngravingItem* item : segment->elist()) {
                if (!item || !item->isChord() || !item->staff() || item->staff()->isDrumStaff(segment->tick())) {
                    continue;
                }
                for (const Note* note : toChord(item)->notes()) {
                    const auto* before = note->tieBack() ? note->tieBack()->startNote() : nullptr;
                    const auto* after = note->tieFor() ? note->tieFor()->endNote() : nullptr;
                    if ((before && before->tick() < first.tick()) || (after && after->tick() >= end)) {
                        return false;
                    }
                }
            }
        }
    }

    // Keep the user's selection and selection filters intact.
    const bool selectionChanged = score.selectionChanged();
    Selection range(&score);
    range.setRange(first.firstEnabled(), stop, 0, score.nstaves());
    score.setSelectionChanged(selectionChanged);
    return Transpose::transpose(tx, &score, range, SelectionFilter(), TransposeMode::TO_KEY, TransposeDirection::CLOSEST,
                                target.concertKey(), 0, false, true, false);
}
}

bool applyKeySignature(mu::notation::INotationUndoStack& undo, Measure& first, Measure* last,
                       const KeySigEvent& key, const KeyEditOptions& options)
{
    Score* score = first.score();
    const Fraction start = first.tick();
    if (!key.isValid() || score->readOnly() || undo.isLocked() || (last && (last->score() != score || last->tick() < start))) {
        return false;
    }

    std::vector<StaffEdit> edits;
    std::unordered_set<Staff*> visited;
    Fraction end = options.finale && last ? last->endTick() : score->endTick();
    for (Staff* staff : score->staves()) {
        if (staff->isDrumStaff(start) || visited.contains(staff)) {
            continue;
        }
        StaffEdit edit;
        edit.staff = staff;
        for (Staff* linked : staff->staffList()) {
            if (linked->isDrumStaff(start)) {
                continue;
            }
            if (!editableAt(*linked, start)
                || (linked->currentKeyTick(start) == start && linked->keySigEvent(start).forInstrumentChange())) {
                return false;
            }
            visited.insert(linked);
            edit.linked.push_back(linked);
            if (!options.finale || !last) {
                const auto* keys = linked->keyList();
                for (auto next = keys->upper_bound(start.ticks()); next != keys->end(); ++next) {
                    if (!next->second.forInstrumentChange()) {
                        end = std::min(end, Fraction::fromTicks(next->first));
                        break;
                    }
                }
            }
        }
        edits.push_back(std::move(edit));
    }
    if (edits.empty() || end <= start) {
        return false;
    }

    const bool bounded = (options.finale || options.transpose) && end < score->endTick();
    for (auto& edit : edits) {
        for (Staff* linked : edit.linked) {
            if (options.finale && last) {
                for (auto entry = linked->keyList()->upper_bound(start.ticks());
                     entry != linked->keyList()->end() && entry->first < end.ticks(); ++entry) {
                    if (!entry->second.forInstrumentChange()) {
                        const auto tick = Fraction::fromTicks(entry->first);
                        if (std::find(edit.internal.begin(), edit.internal.end(), tick) == edit.internal.end()) {
                            edit.internal.push_back(tick);
                        }
                    }
                }
            }
        }
        std::sort(edit.internal.begin(), edit.internal.end());
        for (const Fraction& tick : edit.internal) {
            for (Staff* linked : edit.linked) {
                if (!editableAt(*linked, tick) || linked->currentKeyTick(tick) != tick
                    || linked->keySigEvent(tick).forInstrumentChange()) {
                    return false;
                }
            }
        }
        if (bounded) {
            edit.restore = concertEvent(edit.staff->keySigEvent(end));
            const bool explicitEnd = edit.staff->currentKeyTick(end) == end;
            for (Staff* linked : edit.linked) {
                if (!editableAt(*linked, end) || (linked->currentKeyTick(end) == end) != explicitEnd
                    || (!explicitEnd && concertEvent(linked->keySigEvent(end)) != edit.restore)) {
                    return false;
                }
                edit.boundary.push_back(concertEvent(linked->keySigEvent(end)));
            }
            edit.needsRestore = !explicitEnd && edit.restore != concertEvent(key);
        }
    }

    undo.prepareChanges(muse::TranslatableString("reprise/key", "Change Key Signature"));
    Transaction* tx = score->transactionManager()->currentTransaction();
    if (!tx || (options.transpose && !transposeContent(*tx, *score, first, end, key))) {
        undo.rollbackChanges();
        return false;
    }

    for (auto& edit : edits) {
        const KeySigEvent previous = concertEvent(edit.staff->keySigEvent(start - Fraction::fromTicks(1)));
        EditKeySig::undoChangeKeySig(*tx, score, edit.staff, start, key);
        for (const Fraction& tick : edit.internal) {
            EditKeySig::undoChangeKeySig(*tx, score, edit.staff, tick, key);
        }
        if (edit.needsRestore) {
            EditKeySig::undoChangeKeySig(*tx, score, edit.staff, end, edit.restore);
        }
        for (size_t i = 0; i < edit.linked.size(); ++i) {
            Staff* linked = edit.linked[i];
            if (concertEvent(linked->keySigEvent(start)) != concertEvent(key)
                || (bounded && concertEvent(linked->keySigEvent(end)) != edit.boundary[i])) {
                undo.rollbackChanges();
                return false;
            }
        }
        if (options.doubleBarline && previous != concertEvent(key)) {
            addDoubleBarline(edit, start);
        }
        if (options.doubleBarline && edit.needsRestore) {
            addDoubleBarline(edit, end);
        }
    }
    if (options.naturals && score->style().styleI(Sid::keySigNaturals) == int(KeySigNatural::NONE)) {
        score->undoChangeStyleVal(Sid::keySigNaturals, PropertyValue(int(KeySigNatural::BEFORE)));
    }
    undo.commitChanges();
    return true;
}
}
