// SPDX-License-Identifier: GPL-3.0-only
#include "durationreflow.h"
#include "rhythmicinputscope.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/input.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/part.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/spannermap.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/tie.h"
#include "engraving/editing/transaction/undostack.h"
#include "notation/inotationundostack.h"
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <vector>

using namespace mu::engraving;
using namespace mu::engraving::leasedinput;
using namespace mu::notation;

namespace reprise {
namespace {
// Move only a plain contiguous voice into a proven rest; never overwrite music.
bool isMovableEntry(const ChordRest* entry)
{
    if (!entry || entry->tuplet() || entry->isMeasureRepeat() || entry->isFullMeasureRest()
        || entry->linkList().size() > 1 || entry->beam() || !entry->lyrics().empty()
        || !entry->segment()->annotations().empty()) {
        return false;
    }
    if (!entry->isChord()) {
        return entry->isRest();
    }
    const auto* chord = toChord(entry);
    if (!chord->startingSpanners().empty() || !chord->endingSpanners().empty() || !chord->graceNotes().empty()
        || chord->tremoloTwoChord() || chord->tremoloSingleChord() || !chord->articulations().empty()) {
        return false;
    }
    return std::all_of(chord->notes().cbegin(), chord->notes().cend(), [](const Note* note) {
        return note->linkList().size() <= 1 && !note->tieFor() && !note->tieBack()
               && note->spannerFor().empty() && note->spannerBack().empty();
    });
}

enum class ReflowEdit { Retime, InsertBeforeNext, InsertBeforeCascade, InsertBeforeTruncate };

// Splitting or moving anything richer than plain notation can strand an
// attachment at its former position. The new splice fails closed.
bool isPlainSpliceEntry(const ChordRest& entry)
{
    if (!entry.visible() || !entry.autoplace() || entry.isSmall() || !entry.el().empty()
        || entry.offset() != PointF() || entry.ticks() != entry.actualTicks() || entry.staffMove()) return false;
    if (entry.isRest()) return !toRest(&entry)->isGap();
    const auto* chord = toChord(&entry);
    return chord->noteType() == NoteType::NORMAL && !chord->arpeggio() && !chord->chordLine();
}

struct SpillSplit {
    ChordRest* entry;
    Fraction start;
    Fraction length;
    TDuration prefix;
};

struct SpillPlan {
    Measure* current = nullptr;
    Measure* following = nullptr;
    Measure* endMeasure = nullptr;
    ChordRest* followingRest = nullptr;
    std::vector<std::pair<ChordRest*, Fraction>> shifts;
    std::vector<SpillSplit> splits;
    std::optional<TDuration> insertionPrefix;
    bool truncates = false;
    std::vector<ChordRest*> removedEntries;
    std::optional<std::pair<ChordRest*, TDuration>> shortenedEntry;
    Fraction newEnd;
};

bool planSplitAt(SpillPlan& plan, ChordRest* entry, const Fraction& start, const Fraction& end, const Fraction& barEnd)
{
    const TDuration prefix(barEnd - start);
    const TDuration suffix(end - barEnd);
    if (!prefix.isValid() || !suffix.isValid() || prefix.fraction() != barEnd - start || suffix.fraction() != end - barEnd) {
        return false;
    }
    plan.splits.push_back({ entry, start, end - start, prefix });
    return true;
}

std::optional<SpillPlan> planSpillIntoEmptyMeasure(Score* score, ChordRest* entry, const TDuration& value,
                                                ReflowEdit edit = ReflowEdit::Retime)
{
    if (score->excerpt() || !isMovableEntry(entry) || entry->voice() != 0
        || entry->staff()->timeStretch(entry->tick()) != Fraction(1, 1)) {
        return std::nullopt;
    }
    const bool inserting = edit == ReflowEdit::InsertBeforeNext;
    const auto change = inserting ? value.fraction() : value.fraction() - entry->ticks();
    auto* current = entry->measure();
    auto* following = current->nextMeasure();
    const auto barEnd = current->tick() + current->ticks();
    if (change <= Fraction(0, 1) || !following || following->isMMRest() || current->repeatEnd() || following->repeatStart()
        || following->tick() != barEnd
        || entry->staff()->timeStretch(barEnd) != Fraction(1, 1)) {
        return std::nullopt;
    }

    const auto track = entry->track();
    ChordRest* followingRest = nullptr;
    for (auto* s = following->first(SegmentType::ChordRest); s && s->measure() == following;
         s = s->next(SegmentType::ChordRest)) {
        if (!s->annotations().empty()) {
            return std::nullopt;
        }
        auto* item = s->element(track);
        if (!item) {
            continue;
        }
        if (followingRest || !item->isRest() || s->tick() != barEnd) {
            return std::nullopt;
        }
        followingRest = toChordRest(item);
        if (!followingRest->isFullMeasureRest() || followingRest->linkList().size() > 1 || followingRest->beam()
            || !followingRest->lyrics().empty()) {
            return std::nullopt;
        }
    }
    if (!followingRest) {
        return std::nullopt;
    }

    const auto followingEnd = following->tick() + following->ticks();
    if (inserting) {
        auto* staff = entry->staff();
        const auto* part = staff->part();
        if (!isPlainSpliceEntry(*followingRest) || !part || staff->staffList().size() != 1
            || !staff->isPitchedStaff(entry->tick()) || !staff->isPitchedStaff(barEnd)
            || current->sectionBreak() || current->isMeasureRepeatGroup(staff->idx())
            || following->isMeasureRepeatGroup(staff->idx()) || current->timesig() != following->timesig()
            || current->ticks() != following->ticks() || entry->tick() + value.fraction() > barEnd) return {};
        const auto nextInstrument = part->instruments().upper_bound(entry->tick().ticks());
        if (nextInstrument != part->instruments().end() && nextInstrument->first < followingEnd.ticks()) return {};
        for (auto* bar : { current, following }) {
            for (auto* s = bar->first(); s && s->measure() == bar; s = s->next()) {
                if (s->tick() <= entry->tick() || s->tick() >= followingEnd) continue;
                if (!s->annotations().empty()) return {};
                const auto type = s->segmentType();
                if (type & (SegmentType::ClefTypes | SegmentType::KeySigTypes | SegmentType::TimeSigTypes | SegmentType::Breath)) {
                    const auto* mark = s->element(track);
                    if (mark && !mark->generated()) return {};
                }
            }
        }
    }
    if (!score->spannerMap().findOverlapping(entry->tick().ticks(), followingEnd.ticks()).empty()) {
        return std::nullopt;
    }

    SpillPlan plan;
    plan.current = current;
    plan.following = following;
    plan.endMeasure = following;
    plan.followingRest = followingRest;
    auto oldEnd = inserting ? entry->tick() : entry->endTick();
    const auto editedEnd = entry->tick() + value.fraction();
    bool crossesBarline = editedEnd > barEnd;
    if (crossesBarline && (editedEnd > followingEnd || !planSplitAt(plan, entry, entry->tick(), editedEnd, barEnd))) {
        return std::nullopt;
    }
    auto* firstMove = inserting ? entry->segment() : entry->segment()->next(SegmentType::ChordRest);
    for (auto* s = firstMove; s && s->measure() == current;
         s = s->next(SegmentType::ChordRest)) {
        auto* item = s->element(track);
        if (!item) {
            continue;
        }
        if ((!item->isChord() && !item->isRest()) || s->tick() != oldEnd) {
            return std::nullopt;
        }
        auto* subsequent = toChordRest(item);
        if (!isMovableEntry(subsequent) || (inserting && !isPlainSpliceEntry(*subsequent))) {
            return std::nullopt;
        }
        oldEnd = subsequent->endTick();
        const auto start = s->tick() + change;
        const auto end = oldEnd + change;
        if (end > followingEnd) {
            return std::nullopt;
        }
        if (start < barEnd && end > barEnd && !planSplitAt(plan, subsequent, start, end, barEnd)) {
            return std::nullopt;
        }
        crossesBarline = crossesBarline || end > barEnd;
        plan.shifts.emplace_back(subsequent, start);
    }
    if (!crossesBarline || oldEnd != barEnd) {
        return std::nullopt;
    }
    plan.newEnd = oldEnd + change;
    return plan;
}

std::optional<SpillPlan> planSpillThroughOccupiedMeasures(Score* score, ChordRest* entry, const TDuration& value,
                                                       ReflowEdit edit = ReflowEdit::Retime)
{
    if (score->excerpt() || !isMovableEntry(entry) || entry->voice() != 0) {
        return std::nullopt;
    }
    const bool inserting = edit == ReflowEdit::InsertBeforeCascade;
    const auto delta = inserting ? value.fraction() : value.fraction() - entry->ticks();
    auto* current = entry->measure();
    const auto barLength = current->ticks();
    const auto firstEnd = current->tick() + barLength;
    const auto insertionEnd = entry->tick() + value.fraction();
    if (delta <= Fraction(0, 1) || delta > barLength || (!inserting && insertionEnd > firstEnd)
        || !current->nextMeasure()) {
        return std::nullopt;
    }

    SpillPlan plan;
    plan.current = current;
    plan.following = current->nextMeasure();
    const auto track = entry->track();
    auto* staff = entry->staff();
    auto oldCursor = inserting ? entry->tick() : entry->endTick();
    auto* firstMove = inserting ? entry->segment() : entry->segment()->next(SegmentType::ChordRest);
    const auto* part = staff->part();
    if (inserting) {
        if (!part || staff->staffList().size() != 1) return {};
        if (insertionEnd > firstEnd) {
            const TDuration prefix(firstEnd - entry->tick());
            const TDuration suffix(insertionEnd - firstEnd);
            if (!prefix.isValid() || !suffix.isValid() || prefix.fraction() != firstEnd - entry->tick()
                || suffix.fraction() != insertionEnd - firstEnd) return {};
            plan.insertionPrefix = prefix;
        }
    }

    int barsVisited = 0;
    for (auto* bar = current; bar && barsVisited < 16; bar = bar->nextMeasure(), ++barsVisited) {
        const auto barEnd = bar->tick() + bar->ticks();
        if (bar->isMMRest() || bar->ticks() != barLength || bar->repeatEnd() || (bar != current && bar->repeatStart())
            || staff->timeStretch(bar->tick()) != Fraction(1, 1)) {
            return std::nullopt;
        }
        if (inserting) {
            if (bar->sectionBreak() || bar->isMeasureRepeatGroup(staff->idx()) || bar->timesig() != current->timesig()
                || !staff->isPitchedStaff(bar->tick()) || staff->staffType(bar->tick()) != staff->staffType(entry->tick())
                || (bar != current && (staff->clef(bar->tick()) != staff->clef(entry->tick())
                                       || staff->concertKey(bar->tick()) != staff->concertKey(entry->tick())))) return {};
            for (auto* s = bar->first(); s && s->measure() == bar; s = s->next()) {
                if (s->tick() <= entry->tick() || s->tick() >= barEnd) continue;
                if (!s->annotations().empty()) return {};
                if (s->segmentType() & (SegmentType::ClefTypes | SegmentType::KeySigTypes | SegmentType::TimeSigTypes | SegmentType::Breath)) {
                    const auto* mark = s->element(track);
                    if (mark && !mark->generated()) return {};
                }
            }
        }
        auto* start = bar == current ? firstMove : bar->first(SegmentType::ChordRest);
        for (auto* s = start; s && s->measure() == bar; s = s->next(SegmentType::ChordRest)) {
            if (!s->annotations().empty()) {
                return std::nullopt;
            }
            auto* item = s->element(track);
            if (!item) {
                continue;
            }
            if ((!item->isChord() && !item->isRest()) || s->tick() != oldCursor) {
                return std::nullopt;
            }
            auto* entryToMove = toChordRest(item);
            if (entryToMove->isFullMeasureRest()) {
                if (barsVisited < 2 || s->tick() != bar->tick() || entryToMove->endTick() != barEnd
                    || entryToMove->linkList().size() > 1 || entryToMove->beam() || !entryToMove->lyrics().empty()
                    || !score->spannerMap().findOverlapping(entry->tick().ticks(), barEnd.ticks()).empty()) {
                    return std::nullopt;
                }
                for (auto* tail = s->next(SegmentType::ChordRest); tail && tail->measure() == bar;
                     tail = tail->next(SegmentType::ChordRest)) {
                    if (tail->element(track) || !tail->annotations().empty()) {
                        return std::nullopt;
                    }
                }
                if (inserting) {
                    const auto nextInstrument = part->instruments().upper_bound(entry->tick().ticks());
                    if (!isPlainSpliceEntry(*entryToMove)
                        || (nextInstrument != part->instruments().end() && nextInstrument->first < barEnd.ticks())) return {};
                }
                plan.followingRest = entryToMove;
                plan.endMeasure = bar;
                plan.newEnd = oldCursor + delta;
                return plan;
            }
            if (!isMovableEntry(entryToMove) || (inserting && !isPlainSpliceEntry(*entryToMove))) {
                return std::nullopt;
            }
            oldCursor = entryToMove->endTick();
            const auto startTick = s->tick() + delta;
            const auto endTick = oldCursor + delta;
            auto* destination = score->tick2measure(startTick);
            if (!destination || destination->isMMRest() || destination->repeatStart() || destination->repeatEnd()
                || startTick < destination->tick()) {
                return std::nullopt;
            }
            const auto barline = destination->tick() + destination->ticks();
            if (endTick > barline) {
                const auto* after = destination->nextMeasure();
                if (!after || after->tick() != barline || after->isMMRest() || after->repeatStart()
                    || endTick > after->tick() + after->ticks() || !planSplitAt(plan, entryToMove, startTick, endTick, barline)) {
                    return std::nullopt;
                }
            }
            plan.shifts.emplace_back(entryToMove, startTick);
        }
        if (oldCursor != barEnd) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<SpillPlan> planOverflow(Score* score, ChordRest* entry, const TDuration& value)
{
    if (auto spill = planSpillIntoEmptyMeasure(score, entry, value)) {
        return spill;
    }
    return planSpillThroughOccupiedMeasures(score, entry, value);
}

std::optional<SpillPlan> planInsertionTruncatedAtMeasureEnd(Score* score, ChordRest* anchor, const TDuration& value)
{
    if (!isMovableEntry(anchor) || !isPlainSpliceEntry(*anchor) || anchor->voice() != 0) return {};
    auto* const bar = anchor->measure();
    const auto start = anchor->tick(), end = bar->endTick();
    auto* const staff = anchor->staff();
    const auto* part = staff->part();
    if (!part || !staff->isPitchedStaff(start) || staff->staffList().size() != 1
        || staff->timeStretch(bar->tick()) != Fraction(1, 1) || bar->isMeasureRepeatGroup(staff->idx())
        || !score->spannerMap().findOverlapping(start.ticks(), end.ticks()).empty()) return {};
    const auto nextInstrument = part->instruments().upper_bound(start.ticks());
    if (nextInstrument != part->instruments().end() && nextInstrument->first < end.ticks()) return {};

    SpillPlan plan;
    plan.current = plan.endMeasure = bar;
    plan.newEnd = end;
    plan.truncates = true;
    const auto track = anchor->track();
    const Fraction delta = value.fraction();
    const auto insertionEnd = start + delta;
    if (insertionEnd > end) {
        const TDuration prefix(end - start);
        if (!prefix.isValid() || prefix.fraction() != end - start) return {};
        plan.insertionPrefix = prefix;
    }

    auto oldCursor = start;
    for (auto* s = anchor->segment(); s && s->measure() == bar; s = s->next()) {
        if (!s->annotations().empty()) return {};
        if (s->segmentType() & (SegmentType::ClefTypes | SegmentType::KeySigTypes | SegmentType::TimeSigTypes | SegmentType::Breath)) {
            const auto* mark = s->element(track);
            if (mark && !mark->generated()) return {};
        }
        if (!s->isChordRestType()) continue;
        auto* item = s->element(track);
        if (!item) continue;
        if ((!item->isChord() && item->type() != ElementType::REST) || s->tick() != oldCursor) return {};
        auto* candidate = toChordRest(item);
        if (!isMovableEntry(candidate) || !isPlainSpliceEntry(*candidate)) return {};
        if (candidate->isChord() && !std::all_of(toChord(candidate)->notes().cbegin(), toChord(candidate)->notes().cend(),
                                               [](const Note* note) { return note->el().empty(); })) return {};
        const auto shiftedStart = oldCursor + delta;
        oldCursor = candidate->endTick();
        if (shiftedStart >= end) {
            plan.removedEntries.push_back(candidate);
            continue;
        }
        plan.shifts.emplace_back(candidate, shiftedStart);
        if (oldCursor + delta > end) {
            const TDuration shorter(end - shiftedStart);
            if (!shorter.isValid() || shorter.fraction() != end - shiftedStart) return {};
            plan.shortenedEntry = std::make_pair(candidate, shorter);
        }
    }
    if (oldCursor != end || (plan.removedEntries.empty() && !plan.shortenedEntry && !plan.insertionPrefix)) return {};
    return plan;
}

bool applySpill(Score* score, const SpillPlan& plan, ChordRest* entry, const TDuration& value,
                const INotationUndoStackPtr& undo, std::unique_ptr<ChordRest> insertion = {})
{
    auto* origin = insertion ? entry->segment() : nullptr;
    undo->prepareChanges(insertion ? muse::TranslatableString("undoableAction", "Insert rhythmic entry")
                                   : muse::TranslatableString("undoableAction", "Set duration"));
    const auto track = entry->track();
    const bool anchorRemoved = std::find(plan.removedEntries.cbegin(), plan.removedEntries.cend(), entry) != plan.removedEntries.cend();
    if (plan.followingRest) score->removeChordRest(plan.followingRest, false);
    for (auto it = plan.removedEntries.crbegin(); it != plan.removedEntries.crend(); ++it) {
        const auto* segment = (*it)->segment();
        score->removeChordRest(*it, false);
        if (segment->element(track)) {
            undo->rollbackChanges();
            return false;
        }
    }
    if (!insertion && std::none_of(plan.splits.cbegin(), plan.splits.cend(), [entry](const SpillSplit& split) {
        return split.entry == entry;
    })) {
        score->undoChangeChordRestLen(entry, value);
    }
    for (auto it = plan.shifts.crbegin(); it != plan.shifts.crend(); ++it) {
        const auto& [subsequent, tick] = *it;
        auto* measure = score->tick2measure(tick);
        auto* destination = measure ? measure->undoGetSegment(SegmentType::ChordRest, tick) : nullptr;
        if (!destination || destination->element(track)) {
            undo->rollbackChanges();
            return false;
        }
        score->undoChangeParent(subsequent, destination, subsequent->staffIdx(), false);
        if (destination->element(track) != subsequent) {
            undo->rollbackChanges();
            return false;
        }
    }
    if (plan.shortenedEntry) {
        const auto& [shortened, duration] = *plan.shortenedEntry;
        score->undoChangeChordRestLen(shortened, duration);
        if (shortened->ticks() != duration.fraction()) {
            undo->rollbackChanges();
            return false;
        }
    }
    for (auto it = plan.splits.crbegin(); it != plan.splits.crend(); ++it) {
        const auto& split = *it;
        auto* leftBar = score->tick2measure(split.start);
        auto* rightBar = leftBar ? leftBar->nextMeasure() : nullptr;
        if (!rightBar) {
            undo->rollbackChanges();
            return false;
        }
        const auto boundary = rightBar->tick();
        const auto* boundarySlot = rightBar->findSegment(SegmentType::ChordRest, boundary);
        if (boundarySlot && boundarySlot->element(track)) {
            undo->rollbackChanges();
            return false;
        }
        score->undoChangeChordRestLen(split.entry, split.prefix);
        // The shifted voice already has a gap at the barline. Insert only the
        // continuation: changeCRlen may expand that gap over later entries.
        const TDuration suffix(split.length - split.prefix.fraction());
        ChordRest* continuation = split.entry->isChord()
                                  ? static_cast<ChordRest*>(score->addChord(boundary, suffix, toChord(split.entry), true, nullptr))
                                  : static_cast<ChordRest*>(score->setRest(boundary, track, suffix.fraction(), suffix.dots() > 0, nullptr, false));
        if (!continuation) {
            undo->rollbackChanges();
            return false;
        }
        const auto* leftSlot = leftBar->findSegment(SegmentType::ChordRest, split.start);
        const auto* rightSlot = rightBar->findSegment(SegmentType::ChordRest, boundary);
        const auto* left = leftSlot ? leftSlot->element(track) : nullptr;
        const auto* right = rightSlot ? rightSlot->element(track) : nullptr;
        if (left != split.entry || !right || right->type() != left->type()
            || toChordRest(left)->ticks() != split.prefix.fraction()
            || toChordRest(right)->ticks() != split.length - split.prefix.fraction()) {
            undo->rollbackChanges();
            return false;
        }
        if (left->isChord() && !std::all_of(toChord(left)->notes().cbegin(), toChord(left)->notes().cend(),
                                           [right](const Note* note) {
            const auto* tie = note->tieFor();
            return tie && tie->endNote() && tie->endNote()->chord() == right;
        })) {
            undo->rollbackChanges();
            return false;
        }
    }
    for (const auto& [subsequent, tick] : plan.shifts) {
        const auto* bar = score->tick2measure(tick);
        const auto* slot = bar ? bar->findSegment(SegmentType::ChordRest, tick) : nullptr;
        if (!slot || slot->element(track) != subsequent) {
            undo->rollbackChanges();
            return false;
        }
    }
    const auto followingEnd = plan.endMeasure->tick() + plan.endMeasure->ticks();
    if (plan.newEnd < followingEnd && !score->setRest(plan.newEnd, track, followingEnd - plan.newEnd, false, nullptr, false)) {
        undo->rollbackChanges();
        return false;
    }
    if (insertion) {
        if (!origin || origin->element(track)
            || (!anchorRemoved && (!entry->segment() || entry->segment()->element(track) != entry))) {
            undo->rollbackChanges();
            return false;
        }
        auto* inserted = insertion.release();
        score->undoAddCR(inserted, origin->measure(), origin->tick());
        if (origin->element(track) != inserted) {
            undo->rollbackChanges();
            return false;
        }
        if (plan.insertionPrefix && !plan.truncates) {
            const auto tick = plan.following->tick();
            const auto* slot = plan.following->findSegment(SegmentType::ChordRest, tick);
            if (slot && slot->element(track)) {
                undo->rollbackChanges();
                return false;
            }
            const TDuration suffix(value.fraction() - plan.insertionPrefix->fraction());
            const auto* continuation = inserted->isChord()
                                       ? static_cast<ChordRest*>(score->addChord(tick, suffix, toChord(inserted), true, nullptr))
                                       : static_cast<ChordRest*>(score->setRest(tick, track, suffix.fraction(), suffix.dots() > 0, nullptr, false));
            if (!continuation || continuation->tick() != tick || continuation->ticks() != suffix.fraction()
                || continuation->type() != inserted->type()
                || (inserted->isChord() && !std::all_of(toChord(inserted)->notes().cbegin(), toChord(inserted)->notes().cend(),
                    [continuation](const Note* note) {
                        const auto* tie = note->tieFor();
                        return tie && tie->endNote() && tie->endNote()->chord() == continuation;
                    }))) {
                undo->rollbackChanges();
                return false;
            }
        }
        // Verify exact voice coverage, including all rests produced by the
        // native remainder helper. Reject holes, overlaps or misplaced splits.
        for (auto* bar = plan.current; bar; bar = bar->nextMeasure()) {
            auto nextTick = bar->tick();
            for (auto* s = bar->first(SegmentType::ChordRest); s && s->measure() == bar; s = s->next(SegmentType::ChordRest)) {
                const auto* item = s->element(track);
                if (!item) continue;
                if ((!item->isChord() && !item->isRest()) || s->tick() != nextTick) {
                    undo->rollbackChanges();
                    return false;
                }
                nextTick = toChordRest(item)->endTick();
            }
            if (nextTick != bar->endTick()) {
                undo->rollbackChanges();
                return false;
            }
            if (bar == plan.endMeasure) break;
        }
        // There is no surviving original caret anchor when the explicit
        // truncate route deletes it. Keep the real caret on the new entry.
        score->inputState().setSegment(anchorRemoved ? origin : entry->segment());
        score->inputState().setBeyondScore(false);
    }
    undo->commitChanges();
    return true;
}

std::optional<SpillPlan> makePlan(ChordRest* entry, int numerator, int denominator, int dots, TDuration& value,
                                  ReflowEdit edit = ReflowEdit::Retime)
{
    if (!entry || !entry->staff() || !entry->measure() || !entry->score() || entry->score()->readOnly()
        || !entry->score()->undoStack() || entry->score()->undoStack()->hasActiveTransaction()
        || entry->score() != entry->score()->masterScore() || !entry->score()->masterScore()->excerpts().empty()
        || numerator != 1 || denominator < 1 || denominator > 64 || (denominator & (denominator - 1))
        || dots < 0 || dots > 1 || entry->measure()->isMMRest() || entry->measure()->repeatStart()
        || !entry->staff()->staffType(entry->tick())
        || entry->staff()->staffType(entry->tick())->group() != StaffGroup::STANDARD) {
        return {};
    }
    const auto* part = entry->staff()->part();
    const auto* instrument = part ? part->instrument(entry->tick()) : nullptr;
    if (!instrument || instrument->useDrumset()) {
        return {};
    }
    const Fraction target(dots ? 3 : 1, denominator * (dots ? 2 : 1));
    value = TDuration(target);
    if (!value.isValid() || value.fraction() != target) {
        return {};
    }
    const auto plan = edit == ReflowEdit::InsertBeforeNext ? planSpillIntoEmptyMeasure(entry->score(), entry, value, edit)
                      : edit == ReflowEdit::InsertBeforeCascade ? planSpillThroughOccupiedMeasures(entry->score(), entry, value, edit)
                      : edit == ReflowEdit::InsertBeforeTruncate ? planInsertionTruncatedAtMeasureEnd(entry->score(), entry, value)
                                                                : planOverflow(entry->score(), entry, value);
    if (!plan) {
        return {};
    }
    for (auto bar = plan->current; bar; bar = bar->nextMeasure()) {
        if (bar->ticks() != bar->timesig() || bar->repeatStart() || bar->repeatEnd()) {
            return {};
        }
        if (bar == plan->endMeasure) {
            return plan;
        }
    }
    return {};
}
struct PreparedInsertion {
    ChordRest* anchor = nullptr;
    TDuration value;
    SpillPlan spill;
    std::vector<NoteVal> notes;
};

EntryResult prepareInsertion(const Target& expected, const ResolveTarget& resolveCurrent, int denominator, int dots,
                             const std::vector<Pitch>& pitches, RhythmicInsertSpill spill, PreparedInsertion& prepared)
{
    if (!resolveCurrent || !expected.score || !expected.notationUndo || !expected.revision || !expected.cursorRevision) {
        return EntryResult::Stale;
    }
    const auto current = resolveCurrent();
    if (expected.score != current.score || expected.tick != current.tick || expected.track != current.track
        || expected.revision != current.revision || expected.notationUndo != current.notationUndo
        || expected.cursorRevision != current.cursorRevision) return EntryResult::Stale;

    auto& score = *current.score;
    const auto& input = score.inputState();
    if (!score.undoStack() || input.cursorRevision() != current.cursorRevision
        || score.undoStack()->editRevision() != current.revision || !input.noteEntryMode() || input.beyondScore()
        || !input.segment() || input.tick() != current.tick || input.track() != current.track) return EntryResult::Stale;
    if (current.notationUndo->isLocked() || score.undoStack()->isLocked() || score.selection().isRange()
        || score.selection().isLocked() || current.track >= score.ntracks()) return EntryResult::Unsupported;
    if (denominator < 1 || denominator > 64 || (denominator & (denominator - 1)) || dots < 0 || dots > 1
        || pitches.size() > 128) return EntryResult::Invalid;

    auto* segment = input.segment();
    if (!segment->isChordRestType()) return EntryResult::Unsupported;
    auto* item = segment->element(current.track);
    if (!item || (!item->isChord() && item->type() != ElementType::REST)) return EntryResult::Unsupported;
    const auto& selected = score.selection().elements();
    if (!selected.empty() && (selected.size() != 1
        || (selected.front() != item && (!selected.front()->isNote() || toNote(selected.front())->chord() != item)))) {
        return EntryResult::Unsupported;
    }
    prepared.anchor = toChordRest(item);
    ReflowEdit edit;
    switch (spill) {
    case RhythmicInsertSpill::NextEmptyMeasure: edit = ReflowEdit::InsertBeforeNext; break;
    case RhythmicInsertSpill::ThroughOccupiedMeasures: edit = ReflowEdit::InsertBeforeCascade; break;
    case RhythmicInsertSpill::TruncateAtMeasureEnd: edit = ReflowEdit::InsertBeforeTruncate; break;
    default: return EntryResult::Invalid;
    }
    const auto plan = makePlan(prepared.anchor, 1, denominator, dots, prepared.value, edit);
    if (!plan) return EntryResult::Unsupported;

    std::array<bool, 128> seen {};
    for (const auto& pitch : pitches) {
        if (pitch.velocity < 0 || pitch.velocity > 127) return EntryResult::Invalid;
        auto value = NoteVal(pitch.concertPitch);
        if (pitch.displayedStep) {
            if (pitch.concertPitch != -1) return EntryResult::Invalid;
            const auto resolved = resolveDisplayedDiatonicStep(score, *segment, current.track, *pitch.displayedStep);
            if (!resolved) return EntryResult::Unsupported;
            value = *resolved;
        }
        if (value.pitch < 0 || value.pitch > 127 || seen[value.pitch]) return EntryResult::Invalid;
        seen[value.pitch] = true;
        value.velocityOverride = pitch.velocity;
        prepared.notes.push_back(value);
    }
    prepared.spill = *plan;
    return EntryResult::Applied; // a legal plan, not an edit
}
}

QVariantMap durationReflowPreview(ChordRest* entry, int numerator, int denominator, int dots)
{
    TDuration value;
    const auto plan = makePlan(entry, numerator, denominator, dots, value);
    if (!plan) {
        return {};
    }
    int measures = 1;
    for (auto bar = plan->current; bar && bar != plan->endMeasure; bar = bar->nextMeasure()) {
        ++measures;
    }
    return { { "measures", measures }, { "moved", static_cast<int>(plan->shifts.size()) },
             { "split", static_cast<int>(plan->splits.size()) } };
}

QString applyDurationReflow(const INotationPtr& notation, ChordRest* entry, int numerator, int denominator, int dots)
{
    if (!notation || !notation->undoStack() || notation->undoStack()->isLocked()) {
        return QStringLiteral("stale");
    }
    TDuration value;
    const auto plan = makePlan(entry, numerator, denominator, dots, value);
    if (!plan) {
        return QStringLiteral("unsupported");
    }
    return applySpill(entry->score(), *plan, entry, value, notation->undoStack())
           ? QStringLiteral("applied") : QStringLiteral("unsupported");
}

QVariantMap previewRhythmicInsertBefore(const Target& expected, const ResolveTarget& resolveCurrent,
    int denominator, int dots, const std::vector<Pitch>& pitches, RhythmicInsertSpill spill)
{
    PreparedInsertion prepared;
    if (prepareInsertion(expected, resolveCurrent, denominator, dots, pitches, spill, prepared) != EntryResult::Applied) return {};
    int measures = 1;
    for (auto* bar = prepared.spill.current; bar && bar != prepared.spill.endMeasure; bar = bar->nextMeasure()) ++measures;
    return { { "measures", measures }, { "moved", static_cast<int>(prepared.spill.shifts.size()) },
             { "split", static_cast<int>(prepared.spill.splits.size()) + int(!prepared.spill.truncates && prepared.spill.insertionPrefix.has_value()) },
             { "removed", static_cast<int>(prepared.spill.removedEntries.size()) },
             { "shortened", int(prepared.spill.shortenedEntry.has_value()) + int(prepared.spill.truncates && prepared.spill.insertionPrefix.has_value()) } };
}

EntryResult applyRhythmicInsertBefore(const Target& expected, const ResolveTarget& resolveCurrent,
    int denominator, int dots, const std::vector<Pitch>& pitches, RhythmicInsertSpill spill)
{
    PreparedInsertion prepared;
    const auto result = prepareInsertion(expected, resolveCurrent, denominator, dots, pitches, spill, prepared);
    if (result != EntryResult::Applied) return result;
    auto* segment = prepared.anchor->segment();
    std::unique_ptr<ChordRest> insertion;
    if (prepared.notes.empty()) {
        insertion.reset(Factory::createRest(segment));
    } else {
        insertion.reset(Factory::createChord(segment));
    }
    insertion->setTrack(expected.track);
    const auto firstDuration = prepared.spill.insertionPrefix.value_or(prepared.value);
    insertion->setDurationType(firstDuration);
    insertion->setTicks(firstDuration.fraction());
    if (insertion->isChord()) {
        auto* chord = toChord(insertion.get());
        for (const auto& value : prepared.notes) {
            auto* note = Factory::createNote(chord);
            chord->add(note);
            note->setNval(value, expected.tick);
        }
    }
    // Revalidate the caller's lease after building the detached objects.
    // In particular, native MIDI callbacks may change the port snapshot
    // while the owner thread is planning. No live score object changed yet.
    const auto now = resolveCurrent();
    if (expected.score != now.score || expected.tick != now.tick || expected.track != now.track
        || expected.revision != now.revision || expected.notationUndo != now.notationUndo
        || expected.cursorRevision != now.cursorRevision) return EntryResult::Stale;
    return applySpill(expected.score, prepared.spill, prepared.anchor, prepared.value, expected.notationUndo, std::move(insertion))
           ? EntryResult::Applied : EntryResult::Unsupported;
}
}
