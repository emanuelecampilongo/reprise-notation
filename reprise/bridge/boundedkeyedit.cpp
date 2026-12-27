// SPDX-License-Identifier: GPL-3.0-only
#include "boundedkeyedit.h"

#include <algorithm>
#include <vector>

#include "engraving/dom/chord.h"
#include "engraving/dom/barline.h"
#include "engraving/dom/keylist.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/tie.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/editing/transpose.h"
#include "notation/inotationundostack.h"
#include "translation.h"

namespace reprise {
using namespace mu::engraving;
namespace {
struct StaffKeys {
    Staff* staff = nullptr;
    KeySigEvent before;
    KeySigEvent after;
};

bool standardKey(const KeySigEvent& event)
{
    return event.isValid() && event.concertKey() != Key::INVALID
        && !event.custom() && !event.isAtonal() && !event.forInstrumentChange();
}

bool restorableKey(const KeySigEvent& event)
{
    return standardKey(event) || (event.isValid() && event.isAtonal() && event.custom()
                                  && event.customKeyDefs().empty() && !event.forInstrumentChange());
}

std::vector<StaffKeys> scopedStaves(const Score& score, const Fraction& start, const Fraction& end,
                                    KeyRangeIssue* issue = nullptr, KeyTransposeOptions options = {})
{
    if (issue) *issue = KeyRangeIssue::None;
    const auto reject = [issue](KeyRangeIssue why) {
        if (issue) *issue = why;
        return std::vector<StaffKeys>{};
    };
    const auto* first = score.tick2measure(start);
    const auto* boundary = end < score.endTick() ? score.tick2measure(end) : nullptr;
    if (&score != score.masterScore() || !score.masterScore()->excerpts().empty() || score.readOnly()
        || !score.undoStack() || score.undoStack()->hasActiveTransaction() || !first || first->tick() != start
        || start >= end || end > score.endTick() || (end < score.endTick() && (!boundary || boundary->tick() != end))) {
        return reject(KeyRangeIssue::InvalidSpan);
    }
    std::vector<StaffKeys> targets;
    for (Staff* staff : score.staves()) {
        if (!staff->part() || staff->part()->instruments().empty()) return reject(KeyRangeIssue::MissingInstrument);
        if (staff->staffList().size() != 1) return reject(KeyRangeIssue::LinkedStaff);
        // A distant instrument change need not block a bounded signature
        // change. Preserve the active timbre/transposition across both write
        // points, including a change exactly at the restore boundary.
        const auto& instruments = staff->part()->instruments();
        auto change = instruments.lower_bound(start.ticks());
        if (change == instruments.begin() && change->first <= 0) ++change;
        if (change != instruments.end() && change->first <= end.ticks()) {
            // End is exclusive. A real, independent key event exactly at a
            // measure boundary protects the new instrument from a previous
            // key write; we must never have to synthesize its restore key.
            const bool safeEnd = options.allowExplicitBoundaryInstrumentChange && boundary
                && change->first == end.ticks() && !staff->isDrumStaff(start)
                && staff->currentKeyTick(end) == end && standardKey(staff->keySigEvent(end));
            if (!safeEnd) return reject(change->first == start.ticks() ? KeyRangeIssue::InstrumentAtStart
                          : change->first == end.ticks() ? KeyRangeIssue::InstrumentAtEnd
                          : KeyRangeIssue::InstrumentInside);
        }
        const bool percussion = staff->isDrumStaff(start);
        for (auto* measure = first; measure && measure->tick() < end; measure = measure->nextMeasure()) {
            if (staff->isDrumStaff(measure->tick()) != percussion) return reject(KeyRangeIssue::PercussionChange);
            if (measure->isMMRest() || measure->coveringMMRestOrThis() != measure)
                return reject(KeyRangeIssue::MultiMeasureRest);
        }
        if (percussion) {
            continue;
        }
        const auto before = staff->keySigEvent(start);
        const auto after = staff->keySigEvent(end);
        const auto* list = staff->keyList();
        const auto internal = list->upper_bound(start.ticks());
        if (!restorableKey(before) || (boundary && !restorableKey(after))) {
            return reject(before.forInstrumentChange() || (boundary && after.forInstrumentChange())
                          ? KeyRangeIssue::DerivedRestore : KeyRangeIssue::UnsupportedKey);
        }
        if (internal != list->end() && internal->first < end.ticks()) {
            return reject(KeyRangeIssue::InternalKeyChange);
        }
        if (boundary && staff->currentKeyTick(end) != end) {
            // The restore is written first. The native key setter would also
            // update a tail of instrument-derived signatures before the next
            // explicit key. Reject before modifying anything outside the span.
            const int next = list->nextKeyTick(end.ticks());
            if (next != -1 && list->key(next).forInstrumentChange()) {
                return reject(KeyRangeIssue::DerivedRestore);
            }
        }
        targets.push_back({staff, before, after});
    }
    if (targets.empty()) return reject(KeyRangeIssue::NoPitchedStaves);
    return targets;
}

KeyRangeResult transposePreflight(const Score& score, const Fraction& start, const Fraction& end,
                                  const std::vector<StaffKeys>& staves, const Selection& selection, const SelectionFilter& filter,
                                  KeyRangeIssue* issue = nullptr, KeyTransposeOptions options = {},
                                  int* preservedKeyStaffCount = nullptr)
{
    if (preservedKeyStaffCount) *preservedKeyStaffCount = 0;
    if (staves.empty() || !selection.isRange() || selection.staffStart() != 0 || selection.staffEnd() != score.nstaves()
        || selection.tickStart() != start || selection.tickEnd() != end
        || !filter.isFiltered(VoicesSelectionFilterTypes::ALL)
        || !filter.isFiltered(NotesInChordSelectionFilterTypes::ALL) || !filter.includeSingleNotes()) {
        return KeyRangeResult::TransposeUnavailable;
    }
    // Native TO_KEY uses the first pitched staff as the interval reference.
    // Never use a different key from an independently keyed sounding staff.
    const auto source = staves.front().before.concertKey();
    int independentCount = 0;
    bool hasReferenceNotes = false;
    for (const auto& entry : staves) {
        const auto* primary = entry.staff->primaryStaff();
        const auto origin = Fraction(0, 1);
        // scopedStaves rejects instrument changes inside the span and only
        // permits an explicitly protected exclusive boundary. Native Note::transpose uses the active
        // instrument at each note tick, not the number of instruments in the part.
        if (!standardKey(entry.before) || !entry.staff->isPitchedStaff(start)
            || entry.staff->isDrumStaff(origin)
            || (primary && primary->isDrumStaff(origin))
            || entry.staff->staffType(origin)->group() == StaffGroup::PERCUSSION
            || entry.staff->staffType(start)->group() == StaffGroup::PERCUSSION
            || (primary && primary->staffType(origin)->group() == StaffGroup::PERCUSSION)) {
            return KeyRangeResult::TransposeUnavailable;
        }
        if (entry.before.concertKey() != source) {
            if (!options.preserveIndependentSilentKeys) {
                if (issue) *issue = KeyRangeIssue::IndependentActiveKey;
                return KeyRangeResult::TransposeUnavailable;
            }
            ++independentCount;
        }
    }

    // Native Transpose skips percussion by staff group, whereas the key
    // setter uses drumset state. Do not silently transpose an unpitched
    // instrument whose staff group would not be skipped by the native path.
    for (const auto* staff : score.staves()) {
        if (!staff->isDrumStaff(start)) continue;
        const auto* primary = staff->primaryStaff();
        const auto origin = Fraction(0, 1);
        if (staff->staffType(origin)->group() != StaffGroup::PERCUSSION
            && staff->staffType(start)->group() != StaffGroup::PERCUSSION
            && (!primary || primary->staffType(origin)->group() != StaffGroup::PERCUSSION)) {
            return KeyRangeResult::TransposeUnavailable;
        }
    }

    auto* begin = selection.startSegment();
    const auto* stop = selection.endSegment();
    if (!begin || (end < score.endTick() && !stop)) {
        return KeyRangeResult::TransposeUnavailable;
    }
    // Same start and end traversal as native Transpose. A UI selection
    // ending after an onset on the boundary must not transpose that onset.
    begin = begin->rtick().isZero() ? begin->measure()->first() : begin;
    const auto validNote = [&](const Note* note) {
        const auto* before = note->tieBack() ? note->tieBack()->startNote() : nullptr;
        const auto* after = note->tieFor() ? note->tieFor()->endNote() : nullptr;
        if ((before && before->tick() < start) || (after && after->tick() >= end)) {
            return KeyRangeResult::BoundaryTie;
        }
        return !note->deadNote() && note->linkList().size() <= 1
               ? KeyRangeResult::Applied : KeyRangeResult::TransposeUnavailable;
    };
    for (auto* segment = begin; segment != stop; segment = segment->next1()) {
        if (!segment) {
            return KeyRangeResult::TransposeUnavailable;
        }
        if (!segment->isChordRestType() || !segment->enabled()) {
            continue;
        }
        if (segment->tick() < start || segment->tick() >= end) {
            return KeyRangeResult::TransposeUnavailable;
        }
        for (const auto* item : segment->elist()) {
            if (!item || !item->isChord() || !item->staff() || item->staff()->isDrumStaff(start)) {
                continue;
            }
            if (!item->staff()->isPitchedStaff(segment->tick())) {
                return KeyRangeResult::TransposeUnavailable;
            }
            // A chord on an independently keyed staff cannot use the single
            // native interval. Refuse even a nonstandard/empty chord rather
            // than silently excluding notes, including grace chords.
            if (item->staff()->concertKey(start) != source) {
                if (issue) *issue = KeyRangeIssue::IndependentActiveKey;
                return KeyRangeResult::TransposeUnavailable;
            }
            const auto* chord = toChord(item);
            hasReferenceNotes |= !chord->notes().empty() || !chord->graceNotes().empty();
            for (const auto* note : chord->notes()) {
                const auto result = validNote(note);
                if (result != KeyRangeResult::Applied) {
                    return result;
                }
            }
            for (const auto* grace : chord->graceNotes()) {
                for (const auto* note : grace->notes()) {
                    const auto result = validNote(note);
                    if (result != KeyRangeResult::Applied) {
                        return result;
                    }
                }
            }
        }
    }
    // If all staves are silent but their keys differ, no sounding reference
    // establishes which independent key should change. Do not guess.
    if (independentCount && !hasReferenceNotes) {
        if (issue) *issue = KeyRangeIssue::IndependentActiveKey;
        return KeyRangeResult::TransposeUnavailable;
    }
    if (preservedKeyStaffCount) *preservedKeyStaffCount = independentCount;
    return KeyRangeResult::Applied;
}

bool prepareRange(Score& score, const Fraction& start, const Fraction& end, Selection& range)
{
    auto* beginMeasure = score.tick2measure(start);
    auto* endMeasure = end < score.endTick() ? score.tick2measure(end) : nullptr;
    auto* begin = beginMeasure ? beginMeasure->first() : nullptr;
    auto* stop = endMeasure ? endMeasure->first() : nullptr;
    if (!score.nstaves() || !begin || begin->tick() != start
        || (end < score.endTick() && (!stop || stop->tick() != end))) {
        return false;
    }
    const bool saved = score.selectionChanged();
    range.setRange(begin, stop, 0, score.nstaves());
    score.setSelectionChanged(saved);
    return true;
}
}

KeyRangeResult keyTransposeIntervalResult(const Score& score, const Fraction& start, const Fraction& end,
                                            KeyRangeIssue* issue, KeyTransposeOptions options, int* preservedKeyStaffCount)
{
    if (preservedKeyStaffCount) *preservedKeyStaffCount = 0;
    const auto staves = scopedStaves(score, start, end, issue, options);
    return staves.empty() ? KeyRangeResult::Unsupported
           : transposePreflight(score, start, end, staves, score.selection(), score.selectionFilter(),
                                issue, options, preservedKeyStaffCount);
}

bool canTransposeKeyInterval(const Score& score, const Fraction& start, const Fraction& end)
{
    return keyTransposeIntervalResult(score, start, end) == KeyRangeResult::Applied;
}

void prepareKeyChangeAppearance(Score& score, const Fraction& tick, KeyChangeAppearance appearance)
{
    if (appearance.cancellationNaturals && score.style().styleI(Sid::keySigNaturals) == int(KeySigNatural::NONE)) {
        score.undoChangeStyleVal(Sid::keySigNaturals, PropertyValue(int(KeySigNatural::BEFORE)));
    }
    if (!appearance.doubleBarline || !score.masterScore()->excerpts().empty()) return;
    auto* current = score.tick2measure(tick);
    auto* previous = current && current->tick() == tick ? current->prevMeasure() : nullptr;
    if (!previous || previous->repeatEnd() || current->repeatStart() || !score.nstaves()) return;
    for (const auto* staff : score.staves()) {
        const auto* barline = previous->endBarLine(staff->idx());
        if (!barline || barline->barLineType() != BarLineType::NORMAL) return;
    }
    auto* barline = const_cast<BarLine*>(previous->endBarLine(score.staves().front()->idx()));
    score.undoChangeBarLineType(barline, BarLineType::DOUBLE, true);
}

namespace {
KeyRangeResult changeConcertKey(mu::notation::INotationUndoStack& undo, Score& score, const Fraction& start,
                                const Fraction& end, Key target, const Selection* selection, const SelectionFilter& filter,
                                KeyChangeAppearance appearance, bool atonal = false, KeyTransposeOptions options = {})
{
    if (undo.isLocked() || int(target) < -7 || int(target) > 7) {
        return KeyRangeResult::Unsupported;
    }
    // The opt-in is for transposition only. Preserve existing nontranspose
    // signature editing semantics and all atonal handling.
    if (!selection) options = {};
    const auto staffs = scopedStaves(score, start, end, nullptr, options);
    if (staffs.empty()) {
        return KeyRangeResult::Unsupported;
    }
    if (selection) {
        const auto result = transposePreflight(score, start, end, staffs, *selection, filter, nullptr, options);
        if (result != KeyRangeResult::Applied) {
            return result;
        }
    }
    const auto source = staffs.front().before.concertKey();
    // The same preflight proved that every independently keyed staff has no
    // chord or grace-note onset in this exact span. Leave its complete key
    // timeline unchanged, rather than normalizing it to the common key.
    const auto alreadyTarget = [target, atonal, source, options](const StaffKeys& entry) {
        if (options.preserveIndependentSilentKeys && entry.before.concertKey() != source) return true;
        return atonal ? entry.before.isAtonal() : !entry.before.isAtonal() && entry.before.concertKey() == target;
    };
    if (std::all_of(staffs.begin(), staffs.end(), alreadyTarget)) {
        return KeyRangeResult::Applied;
    }

    undo.prepareChanges(muse::TranslatableString("undoableAction", "Change key signature"));
    auto* transaction = score.transactionManager()->currentTransaction();
    if (!transaction || (selection && !Transpose::transpose(*transaction, &score, *selection, filter,
                           TransposeMode::TO_KEY, TransposeDirection::CLOSEST, target, 0, false, false, false))) {
        undo.rollbackChanges();
        return KeyRangeResult::Failed;
    }

    bool insertedRestore = false;
    for (const auto& entry : staffs) {
        if (alreadyTarget(entry)) {
            continue;
        }
        // Write the restore point first. It also bounds any native update
        // performed by changing the earlier signature.
        if (end < score.endTick() && entry.staff->currentKeyTick(end) != end) {
            auto restore = entry.after;
            restore.setKey(restore.concertKey());
            EditKeySig::undoChangeKeySig(*transaction, &score, entry.staff, end, restore);
            insertedRestore = true;
        }
        auto signature = entry.before;
        signature.setConcertKey(target);
        if (atonal || signature.isAtonal()) {
            signature.setCustom(atonal);
            signature.setMode(atonal ? KeyMode::NONE : KeyMode::UNKNOWN);
        }
        EditKeySig::undoChangeKeySig(*transaction, &score, entry.staff, start, signature);
        const auto applied = entry.staff->keySigEvent(start);
        if (applied.isAtonal() != atonal || (!atonal && applied.concertKey() != target)
            || (end < score.endTick() && (entry.staff->keySigEvent(end) != entry.after
                                        || entry.staff->keySigEvent(end).key() != entry.after.key()))) {
            undo.rollbackChanges();
            return KeyRangeResult::Failed;
        }
    }
    prepareKeyChangeAppearance(score, start, appearance);
    if (insertedRestore && appearance.doubleBarline) prepareKeyChangeAppearance(score, end, { false, true });
    undo.commitChanges();
    return KeyRangeResult::Applied;
}
}

KeyRangeResult changeBoundedConcertKey(mu::notation::INotationUndoStack& undo, Score& score, const Fraction& start,
                                      const Fraction& end, Key target, bool transposeNotes, KeyChangeAppearance appearance, KeyTransposeOptions options)
{
    return changeConcertKey(undo, score, start, end, target, transposeNotes ? &score.selection() : nullptr,
                            score.selectionFilter(), appearance, false, options);
}

KeyRangeResult changeBoundedAtonalKey(mu::notation::INotationUndoStack& undo, Score& score, const Fraction& start,
                                      const Fraction& end, KeyChangeAppearance appearance)
{
    return changeConcertKey(undo, score, start, end, Key::C, nullptr, score.selectionFilter(), appearance, true);
}

std::optional<Fraction> nextConcertKeyBoundary(const Score& score, const Fraction& start)
{
    auto end = score.endTick();
    bool foundStaff = false;
    for (auto* staff : score.staves()) {
        if (staff->isDrumStaff(start)) continue;
        foundStaff = true;
        const auto* keys = staff->keyList();
        const auto next = keys->upper_bound(start.ticks());
        if (next != keys->end()) end = std::min(end, Fraction::fromTicks(next->first));
    }
    return foundStaff && start < end ? std::optional<Fraction>(end) : std::nullopt;
}

KeyRangeResult keyTransposeSpanResult(Score& score, const Fraction& start, const Fraction& end,
                                        KeyRangeIssue* issue, KeyTransposeOptions options, int* preservedKeyStaffCount)
{
    if (preservedKeyStaffCount) *preservedKeyStaffCount = 0;
    Selection range(&score);
    if (!prepareRange(score, start, end, range)) {
        if (issue) *issue = KeyRangeIssue::InvalidSpan;
        return KeyRangeResult::TransposeUnavailable;
    }
    const auto staves = scopedStaves(score, start, end, issue, options);
    return staves.empty() ? KeyRangeResult::Unsupported
           : transposePreflight(score, start, end, staves, range, SelectionFilter(), issue, options, preservedKeyStaffCount);
}

bool canTransposeKeySpan(Score& score, const Fraction& start, const Fraction& end)
{
    return keyTransposeSpanResult(score, start, end) == KeyRangeResult::Applied;
}

KeyRangeResult changeConcertKeySpan(mu::notation::INotationUndoStack& undo, Score& score,
                                    const Fraction& start, const Fraction& end, Key target, KeyChangeAppearance appearance, KeyTransposeOptions options)
{
    Selection range(&score);
    if (!prepareRange(score, start, end, range)) return KeyRangeResult::TransposeUnavailable;
    return changeConcertKey(undo, score, start, end, target, &range, SelectionFilter(), appearance, false, options);
}
}
