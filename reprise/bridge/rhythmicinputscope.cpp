// SPDX-License-Identifier: GPL-3.0-only
#include "rhythmicinputscope.h"

#include <algorithm>
#include <utility>
#include <QUuid>

#include "engraving/dom/accidental.h"
#include "engraving/dom/chord.h"
#include "engraving/editing/editnote.h"
#include "engraving/editing/editvisibility.h"
#include "engraving/editing/editenharmonicspelling.h"
#include "engraving/editing/edittie.h"
#include "engraving/dom/tie.h"
#include "engraving/dom/spanner.h"
#include "notation/inotationundostack.h"
#include "engraving/dom/input.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/note.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"
#include "engraving/dom/utils.h"
#include "engraving/editing/noteinput.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/sig.h"
#include "engraving/editing/addremoveelement.h"
#include "engraving/editing/transaction/transaction.h"

using namespace mu::engraving;
using namespace mu::engraving::leasedinput;

namespace reprise {
namespace {

Target editableTarget(const RhythmicInputScope::ResolveTarget& resolve, NoteEntryMethod method, bool allowAfterEnd = false)
{
    Target target = resolve ? resolve() : Target {};
    if (!target.score || !target.revision || target.score->readOnly()) {
        return {};
    }
    const InputState& input = target.score->inputState();
    if (!input.noteEntryMode() || input.noteEntryMethod() != method
        || !input.segment() || (!allowAfterEnd && input.beyondScore()) || input.slur()
        || input.noteType() != NoteType::NORMAL || !input.articulationIds().empty()
        || input.tick() != target.tick || input.track() != target.track) {
        return {};
    }
    return target;
}

bool sameCursor(const Target& a, const Target& b)
{
    return a.score && a.score == b.score && a.tick == b.tick && a.track == b.track
           && a.revision == b.revision && a.notationUndo == b.notationUndo && a.cursorRevision == b.cursorRevision;
}

ChordRest* appearanceEntry(const Target& target)
{
    if (!target.score || !target.notationUndo || target.track >= target.score->ntracks()) return nullptr;
    auto& score = *target.score;
    const auto* undo = score.undoStack();
    if (undo->isLocked() || undo->hasActiveTransaction() || score.selection().isRange() || score.selection().isLocked()) {
        return nullptr;
    }
    auto* entry = score.inputState().cr();
    if (!entry || entry->track() != target.track || entry->tick() != target.tick
        || (!entry->isChord() && entry->type() != ElementType::REST)
        || entry->links() || entry->isGrace() || entry->staffMove()) return nullptr;
    const auto* staff = entry->staff();
    const auto* measure = entry->measure();
    if (!staff || !staff->part() || !measure || measure->isMMRest() || measure->isMeasureRepeatGroup(staff->idx())
        || staff->staffList().size() != 1 || staff->staffType(target.tick)->group() != StaffGroup::STANDARD) return nullptr;
    const auto* instrument = staff->part()->instrument(target.tick);
    return instrument && !instrument->useDrumset() ? entry : nullptr;
}

Chord* independentlyStemmedChord(ChordRest* entry)
{
    if (!entry || !entry->isChord() || entry->beam()) return nullptr;
    auto* chord = toChord(entry);
    return chord->stem() && !chord->tremoloTwoChord() ? chord : nullptr;
}

std::optional<bool> entryVisibility(ChordRest* entry)
{
    if (!entry || entry->beam()) return {};
    if (entry->isRest()) return entry->visible();
    auto* chord = toChord(entry);
    if (chord->notes().empty() || chord->tremoloTwoChord()) return {};
    for (const auto* note : chord->notes()) {
        if (note->links() || note->tieBack() || note->tieFor() || note->incomingPartialTie() || note->outgoingPartialTie()
            || !note->spannerFor().empty() || !note->spannerBack().empty()) return {};
    }
    return std::any_of(chord->notes().cbegin(), chord->notes().cend(), [](const Note* note) { return note->visible(); });
}

Note* singularCursorNote(ChordRest* entry)
{
    if (!entry || !entry->isChord()) return nullptr;
    auto* chord = toChord(entry);
    if (chord->notes().size() != 1) return nullptr;
    auto* note = chord->notes().front();
    return note->links() ? nullptr : note;
}

bool canCycleSpelling(const Note* note)
{
    return note && !note->tieFor() && !note->tieBack() && !note->incomingPartialTie() && !note->outgoingPartialTie()
           && note->spannerFor().empty() && note->spannerBack().empty()
           && !mu::engraving::Accidental::isMicrotonal(note->accidentalType());
}

Note* nextMatchingTieNote(Note* note)
{
    if (!note || note->outgoingPartialTie()) return nullptr;
    if (auto* tie = note->tieFor()) return tie->endNote();
    auto* chord = note->chord();
    const auto nextTick = chord->tick() + chord->actualTicks();
    const auto track = note->track();
    auto* segment = chord->segment()->next1(SegmentType::ChordRest);
    while (segment && segment->tick() < nextTick && !segment->element(track)) {
        segment = segment->next1(SegmentType::ChordRest);
    }
    auto* next = segment && segment->tick() == nextTick ? segment->element(track) : nullptr;
    if (!next || !next->isChord()) return nullptr;

    Note* result = nullptr;
    for (auto* candidate : toChord(next)->notes()) {
        if (candidate->pitch() == note->pitch() && candidate->tpc1() == note->tpc1() && candidate->tpc2() == note->tpc2()) {
            if (result) return nullptr; // No guessed endpoint for an enharmonic unison.
            result = candidate;
        }
    }
    return result;
}

}

std::optional<NoteVal> resolveDisplayedDiatonicStep(const Score& score, const Segment& segment,
                                                   track_idx_t track, int offset)
{
    const int middleC = absStep(60);
    if (segment.score() != &score || segment.segmentType() != SegmentType::ChordRest || track >= score.ntracks()
        || offset < absStep(0) - middleC || offset > absStep(127) - middleC
        || !segment.measure() || segment.measure()->isMMRest()) {
        return {};
    }
    const auto staffIndex = track2staff(track);
    const auto* staff = score.staff(staffIndex);
    const auto tick = segment.tick();
    if (!staff || staff->staffType(tick)->group() != StaffGroup::STANDARD || !staff->part()) {
        return {};
    }
    const auto* instrument = staff->part()->instrument(tick);
    if (!instrument || instrument->useDrumset() || !staff->part()->stringData(tick, staffIndex)) {
        return {};
    }
    Position position {};
    position.segment = const_cast<Segment*>(&segment); // Native Position holds a non-const pointer; resolver only reads it.
    position.staffIdx = staffIndex;
    position.line = relStep(middleC + offset, staff->clef(tick));
    bool error = false;
    const auto resolved = NoteInput::noteValForPosition(&score, position, AccidentalType::NONE, error);
    return !error && resolved.pitch >= 0 && resolved.pitch <= 127 ? std::optional<NoteVal>(resolved) : std::nullopt;
}
RhythmicInputScope::RhythmicInputScope(ResolveTarget resolve, NoteEntryMethod method)
    : m_resolve(std::move(resolve)), m_method(method), m_expected(editableTarget(m_resolve, m_method, true))
{
    if (m_expected.score) {
        m_navigationOnly = m_expected.score->inputState().beyondScore();
        m_token = QUuid::createUuid().toString(QUuid::WithoutBraces);
    }
}

EntryResult RhythmicInputScope::moveMeasure(const QString& token, MeasureDirection direction)
{
    if (m_token.isEmpty() || m_token != token) {
        return EntryResult::Stale;
    }
    m_token.clear();
    if (direction != MeasureDirection::Previous && direction != MeasureDirection::Next && direction != MeasureDirection::Current) {
        return EntryResult::Invalid;
    }
    const Target current = editableTarget(m_resolve, m_method);
    if (current.score != m_expected.score || current.track != m_expected.track || current.tick != m_expected.tick
        || current.revision != m_expected.revision || current.notationUndo != m_expected.notationUndo
        || current.cursorRevision != m_expected.cursorRevision) {
        return EntryResult::Stale;
    }

    auto& score = *current.score;
    auto& input = score.inputState();
    const auto* undo = score.undoStack();
    if (current.track >= score.ntracks() || undo->isLocked() || undo->hasActiveTransaction()
        || score.selection().isRange() || score.selection().isLocked()) {
        return EntryResult::Unsupported;
    }
    auto* measure = input.segment()->measure();
    auto* neighbor = direction == MeasureDirection::Current ? measure
                     : direction == MeasureDirection::Previous ? measure->prevMeasure() : measure->nextMeasure();
    if (!neighbor) {
        return EntryResult::Unchanged;
    }
    const auto staffIdx = track2staff(current.track);
    if (neighbor->isMMRest() || neighbor->isMeasureRepeatGroup(staffIdx)
        || score.staff(staffIdx)->staffType(neighbor->tick())->group() != StaffGroup::STANDARD) {
        return EntryResult::Unsupported;
    }

    for (auto* segment = neighbor->first(SegmentType::ChordRest);
         segment && segment->measure() == neighbor; segment = segment->next(SegmentType::ChordRest)) {
        auto* element = segment->element(current.track);
        if (!element || (element->type() == ElementType::REST && toRest(element)->isGap())) {
            continue;
        }
        // Move to the first actual entry on this track, not an invisible
        // gap used to pad a voice. No note entry or transaction.
        EngravingItem* anchor = element->isChord() ? toChord(element)->upNote() : element;
        if (!anchor || (!anchor->isNote() && anchor->type() != ElementType::REST)) {
            return EntryResult::Unsupported;
        }
        score.select(anchor, SelectType::SINGLE, staffIdx);
        return EntryResult::Applied;
    }
    return EntryResult::Unsupported;
}
EntryResult RhythmicInputScope::moveStaff(const QString& token, StaffDirection direction)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    if (direction != StaffDirection::Up && direction != StaffDirection::Down) return EntryResult::Invalid;
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;

    auto& score = *current.score;
    const auto* undo = score.undoStack();
    auto* segment = score.inputState().segment();
    auto* measure = segment ? segment->measure() : nullptr;
    if (!measure || measure->isMMRest() || current.track >= score.ntracks() || undo->isLocked()
        || undo->hasActiveTransaction() || score.selection().isRange() || score.selection().isLocked()) {
        return EntryResult::Unsupported;
    }

    // Only hidden staves may be skipped. Never skip a visible incompatible staff
    // and end up silently editing on a different staff than requested.
    const auto sourceStaff = track2staff(current.track);
    auto dest = sourceStaff;
    do {
        if (direction == StaffDirection::Up) {
            if (dest == 0) return EntryResult::Unchanged;
            --dest;
        } else {
            if (dest + 1 >= score.nstaves()) return EntryResult::Unchanged;
            ++dest;
        }
    } while (!measure->visible(dest));

    const auto* staff = score.staff(dest);
    if (!staff || !staff->part() || measure->isMeasureRepeatGroup(dest)
        || staff->staffType(current.tick)->group() != StaffGroup::STANDARD) return EntryResult::Unsupported;
    const auto* instrument = staff->part()->instrument(current.tick);
    if (!instrument || instrument->useDrumset()) return EntryResult::Unsupported;
    const track_idx_t track = dest * VOICES + current.track % VOICES;
    const auto targetAnchor = [track](Segment* at) -> EngravingItem* {
        auto* e = at->element(track);
        if (!e) return nullptr;
        if (e->isChord()) return toChord(e)->upNote();
        if (e->type() == ElementType::REST && !toRest(e)->isGap()) return e;
        return nullptr;
    };

    // Preserve the onset when that voice has an anchor there. Otherwise
    // enter the same frame at its first anchor, not in another voice/measure.
    auto* anchor = targetAnchor(segment);
    if (!anchor) {
        for (auto* at = measure->first(SegmentType::ChordRest); at && at->measure() == measure;
             at = at->next(SegmentType::ChordRest)) {
            anchor = targetAnchor(at);
            if (anchor) break;
        }
    }
    if (!anchor) return EntryResult::Unsupported;
    score.select(anchor, SelectType::SINGLE, dest);
    return EntryResult::Applied;
}

EntryResult RhythmicInputScope::moveEntry(const QString& token, EntryDirection direction)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    if (direction != EntryDirection::Previous && direction != EntryDirection::Next) return EntryResult::Invalid;
    const auto current = editableTarget(m_resolve, m_method, true);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto& score = *current.score;
    auto& input = score.inputState();
    auto* start = input.segment();
    auto* measure = start ? start->measure() : nullptr;
    const auto* undo = score.undoStack();
    if (!measure || current.track >= score.ntracks() || undo->isLocked() || undo->hasActiveTransaction()
        || score.selection().isRange() || score.selection().isLocked()) return EntryResult::Unsupported;
    const auto staffIdx = track2staff(current.track);
    const auto* staff = score.staff(staffIdx);
    const auto eligibleMeasure = [&](Measure* m) {
        return m && !m->isMMRest() && m->visible(staffIdx) && !m->isMeasureRepeatGroup(staffIdx)
               && staff && staff->part() && staff->staffType(m->tick())->group() == StaffGroup::STANDARD
               && staff->part()->instrument(m->tick()) && !staff->part()->instrument(m->tick())->useDrumset();
    };
    if (!eligibleMeasure(measure)) return EntryResult::Unsupported;
    const bool backwards = direction == EntryDirection::Previous;
    if (input.beyondScore() && !backwards) return EntryResult::Unchanged;
    auto* neighbor = backwards ? measure->prevMeasure() : measure->nextMeasure();
    const auto step = [backwards](Segment* s) {
        return backwards ? s->prev1(SegmentType::ChordRest) : s->next1(SegmentType::ChordRest);
    };
    // The end boundary retains the last segment; Previous there selects
    // that entry instead of skipping it. Cross at most one adjacent measure.
    for (auto* at = input.beyondScore() ? start : step(start); at; at = step(at)) {
        auto* m = at->measure();
        if (m != measure && m != neighbor) return EntryResult::Unsupported;
        if (!eligibleMeasure(m)) return EntryResult::Unsupported;
        const auto* instrument = staff->part()->instrument(at->tick());
        if (!instrument || instrument->useDrumset() || staff->staffType(at->tick())->group() != StaffGroup::STANDARD)
            return EntryResult::Unsupported;
        auto* entry = at->element(current.track);
        if (!entry || (entry->type() == ElementType::REST && toRest(entry)->isGap())) continue;
        auto* anchor = entry->isChord() ? static_cast<EngravingItem*>(toChord(entry)->upNote()) : entry;
        if (!anchor || (!entry->isChord() && entry->type() != ElementType::REST)) return EntryResult::Unsupported;
        const auto duration = input.duration();
        score.select(anchor, SelectType::SINGLE, staffIdx);
        // Selection alone may not move the note-input caret (notably when
        // the selected item already matches). Set the verified same-track
        // segment explicitly; this is navigation, never an undo transaction.
        input.setTrack(current.track);
        input.setSegment(at);
        input.setBeyondScore(false);
        input.setDuration(duration);
        return EntryResult::Applied;
    }
    return EntryResult::Unchanged;
}

bool isOwnedRhythmicContinuation(const Target& before, const Target& after,
                                  const RhythmicInputScope::Request& request, EntryResult outcome)
{
    const bool restAdvance = outcome == EntryResult::Unchanged && request.fillTupletRest && request.notes.empty()
        && request.cursorMove == CursorMove::ToEnd;
    if ((outcome != EntryResult::Applied && !restAdvance) || !before.score || before.score != after.score
        || !before.notationUndo || before.notationUndo != after.notationUndo || before.track != after.track
        || !before.revision || (restAdvance ? after.revision != before.revision
            : after.revision <= before.revision || after.revision - before.revision != 1)
        || !before.cursorRevision || !after.cursorRevision) {
        return false;
    }
    if (request.cursorMove == CursorMove::Stay) {
        return after.tick == before.tick && after.cursorRevision == before.cursorRevision;
    }
    TDuration duration(Fraction(request.numerator, request.denominator));
    duration.setDots(request.dots);
    auto elapsed = duration.fraction();
    if (request.startTuplet || request.fillTupletRest) {
        const auto* at = after.score->tick2segment(before.tick, false, SegmentType::ChordRest);
        const auto* entry = at ? at->cr(before.track) : nullptr;
        if (!entry || !entry->tuplet() || entry->ticks() != elapsed) return false;
        elapsed = entry->actualTicks();
    }
    return request.cursorMove == CursorMove::ToEnd && after.tick == before.tick + elapsed
           && after.cursorRevision > before.cursorRevision && after.cursorRevision - before.cursorRevision == 1;
}

RhythmicInputScope::Appearance RhythmicInputScope::cursorAppearance() const
{
    const auto current = editableTarget(m_resolve, m_method);
    if (m_token.isEmpty() || !sameCursor(current, m_expected)) return {};
    auto* entry = appearanceEntry(current);
    const auto* chord = independentlyStemmedChord(entry);
    auto* note = singularCursorNote(entry);
    std::optional<bool> tiedForward;
    if (auto* next = nextMatchingTieNote(note)) {
        const bool tied = note->tieFor() != nullptr;
        if (EditTie::setExistingNoteTie(note, next, !tied, true)) tiedForward = tied;
    }
    return {entryVisibility(entry), chord ? std::optional<bool>(chord->up()) : std::nullopt,
            canCycleSpelling(note), tiedForward, entry && entry->isRest() && !toRest(entry)->isGap()};
}

EntryResult RhythmicInputScope::setCursorAppearance(const QString& token, const AppearanceRequest& request)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    if (int(request.visible.has_value()) + int(request.stem.has_value()) + int(request.resetRestOffset) != 1) {
        return EntryResult::Invalid;
    }
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto* entry = appearanceEntry(current);
    if (!entry) return EntryResult::Unsupported;

    const auto* undo = current.score->undoStack();
    const auto undoIndex = undo->currentIndex();
    if (request.resetRestOffset) {
        if (!entry->isRest() || toRest(entry)->isGap()) return EntryResult::Unsupported;
        if (entry->offset() == entry->propertyDefault(Pid::OFFSET).value<muse::PointF>()) return EntryResult::Unchanged;
        current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Reset rest position"), [&](Transaction&) {
            entry->undoResetProperty(Pid::OFFSET);
        });
    } else if (request.visible) {
        const auto before = entryVisibility(entry);
        if (!before) return EntryResult::Unsupported;
        current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Set entry visibility"), [&](Transaction& tx) {
            if (entry->isRest()) {
                if (entry->visible() != *request.visible) EditVisibility::undoChangeVisible(tx, entry, *request.visible);
                return;
            }
            for (auto* note : toChord(entry)->notes()) {
                if (note->visible() != *request.visible) EditVisibility::undoChangeVisible(tx, note, *request.visible);
            }
        });
    } else {
        auto* chord = independentlyStemmedChord(entry);
        if (!chord) return EntryResult::Unsupported;
        DirectionV direction;
        switch (*request.stem) {
        case StemDirection::Automatic: direction = DirectionV::AUTO; break;
        case StemDirection::Up: direction = DirectionV::UP; break;
        case StemDirection::Down: direction = DirectionV::DOWN; break;
        default: return EntryResult::Invalid;
        }
        if (chord->stemDirection() == direction) return EntryResult::Unchanged;
        current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Set stem direction"), [&](Transaction&) {
            chord->undoChangeProperty(Pid::STEM_DIRECTION, direction);
        });
    }
    return undo->currentIndex() == undoIndex + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult RhythmicInputScope::cycleCursorNoteSpelling(const QString& token, bool both)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto* note = singularCursorNote(appearanceEntry(current));
    if (!canCycleSpelling(note)) return EntryResult::Unsupported;
    const auto* undo = current.score->undoStack();
    const auto index = undo->currentIndex();
    current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Change enharmonic spelling"), [&](Transaction&) {
        EditEnharmonicSpelling::changeNoteEnharmonicSpelling(note, both);
    });
    return undo->currentIndex() == index + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult RhythmicInputScope::cycleAlignedCursorNoteSpelling(const QString& token, int displayedStep)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto* entry = appearanceEntry(current);
    auto* anchor = singularCursorNote(entry);
    if (!canCycleSpelling(anchor) || !anchor->visible() || !tpcIsValid(anchor->tpc())) return EntryResult::Unsupported;

    if (displayedStep < absStep(0) - absStep(60) || displayedStep > absStep(127) - absStep(60)) {
        return EntryResult::Invalid;
    }
    const auto clef = anchor->staff()->clef(current.tick);
    if (anchor->line() != relStep(absStep(60) + displayedStep, clef)) return EntryResult::Unsupported;
    const auto* undo = current.score->undoStack();
    const auto index = undo->currentIndex();
    current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Change enharmonic spelling"), [&](Transaction&) {
        EditEnharmonicSpelling::changeNoteEnharmonicSpelling(anchor, false);
    });
    return undo->currentIndex() == index + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult RhythmicInputScope::setNextCursorNoteTie(const QString& token, bool tied)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto* note = singularCursorNote(appearanceEntry(current));
    auto* next = nextMatchingTieNote(note);
    if (!note || !next || !EditTie::setExistingNoteTie(note, next, tied, true)) return EntryResult::Unsupported;
    bool changed = false;
    current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Set tie"), [&](Transaction&) {
        changed = EditTie::setExistingNoteTie(note, next, tied);
    });
    return changed ? EntryResult::Applied : EntryResult::Unchanged;
}

namespace {
bool isPlainEditableChord(const Chord& chord, mu::notation::INotationUndoStack& undo)
{
    auto* score = chord.score();
    auto* segment = chord.segment();
    const auto* staff = chord.staff();
    const auto* measure = chord.measure();
    const auto tick = chord.tick();
    const auto track = chord.track();
    const auto* instrument = staff && staff->part() ? staff->part()->instrument(tick) : nullptr;
    if (!score || !segment || !measure || !staff || !instrument || instrument->useDrumset()
        || staff->staffType(tick)->group() != StaffGroup::STANDARD || staff->staffList().size() != 1
        || staff->timeStretch(tick) != Fraction(1, 1) || measure->isMMRest() || measure->isMeasureRepeatGroup(staff->idx())
        || track >= score->ntracks() || segment->element(track) != &chord || score->readOnly()
        || undo.isLocked() || score->undoStack()->hasActiveTransaction() || score->selection().isRange()
        || score->selection().isLocked() || chord.generated() || chord.noteType() != NoteType::NORMAL
        || chord.staffMove() || chord.links() || chord.tuplet() || chord.beam()
        || chord.tremoloTwoChord() || chord.tremoloSingleChord() || !chord.graceNotes().empty()
        || !chord.articulations().empty() || !chord.lyrics().empty() || !chord.el().empty()
        || !chord.startingSpanners().empty() || !chord.endingSpanners().empty() || !segment->annotations().empty()
        || chord.notes().empty() || !chord.durationType().isValid() || chord.ticks() <= Fraction(0, 1)
        || chord.ticks() != chord.durationType().fraction() || chord.endTick() > measure->endTick()) {
        return false;
    }
    for (const auto* note : chord.notes()) {
        if (note->links() || note->tieBack() || note->tieFor() || note->incomingPartialTie() || note->outgoingPartialTie()
            || !note->el().empty() || !note->spannerFor().empty() || !note->spannerBack().empty()) return false;
    }
    return true;
}

bool selectionMatchesCursorChord(Score& score, const Chord& chord)
{
    const auto& selected = score.selection().elements();
    return selected.empty() || (selected.size() == 1 && (selected.front() == &chord
        || (selected.front()->isNote() && toNote(selected.front())->chord() == &chord)));
}
}

EntryResult replacePlainChordWithRest(Chord& chord, mu::notation::INotationUndoStack& undo)
{
    if (!isPlainEditableChord(chord, undo)) return EntryResult::Unsupported;
    auto* score = chord.score();
    auto* segment = chord.segment();
    const auto track = chord.track();
    const auto length = chord.ticks();
    const auto index = score->undoStack()->currentIndex();
    undo.transaction(muse::TranslatableString("undoableAction", "Replace chord with rest"), [&](Transaction&) {
        score->deleteItem(&chord);
    });
    auto* replacement = segment->element(track);
    return replacement && replacement->type() == ElementType::REST && toRest(replacement)->ticks() == length
        && score->undoStack()->currentIndex() == index + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult RhythmicInputScope::replaceCursorChordWithRest(const QString& token, CursorRestReplacement kind)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    if (kind != CursorRestReplacement::EntireChord && kind != CursorRestReplacement::SingletonChord) return EntryResult::Invalid;
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto* entry = appearanceEntry(current);
    if (!entry || !entry->isChord()) return EntryResult::Unsupported;
    auto* chord = toChord(entry);
    if (kind == CursorRestReplacement::SingletonChord && chord->notes().size() != 1) return EntryResult::Unsupported;
    if (!selectionMatchesCursorChord(*current.score, *chord)) return EntryResult::Unsupported;
    auto* segment = chord->segment();
    const auto result = replacePlainChordWithRest(*chord, *current.notationUndo);
    if (result == EntryResult::Applied) {
        current.score->select(segment->element(current.track), SelectType::SINGLE, track2staff(current.track));
    }
    return result;
}

EntryResult RhythmicInputScope::editCursorChordPitch(const QString& token, CursorChordPitchEdit operation, int step)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    if ((operation != CursorChordPitchEdit::Add && operation != CursorChordPitchEdit::Remove)
        || step < absStep(0) - absStep(60) || step > absStep(127) - absStep(60)) return EntryResult::Invalid;
    const auto current = editableTarget(m_resolve, m_method);
    if (!sameCursor(current, m_expected)) return EntryResult::Stale;
    auto* entry = appearanceEntry(current);
    if (!entry || !entry->isChord()) return EntryResult::Unsupported;
    auto& score = *current.score;
    auto* chord = toChord(entry);
    if (!selectionMatchesCursorChord(score, *chord) || !isPlainEditableChord(*chord, *current.notationUndo)) {
        return EntryResult::Unsupported;
    }
    const auto line = relStep(absStep(60) + step, chord->staff()->clef(current.tick));
    Note* exact = nullptr;
    for (auto* note : chord->notes()) {
        if (note->line() == line) {
            if (exact) return EntryResult::Unsupported;
            exact = note;
        }
    }

    auto* segment = chord->segment();
    const auto oldIndex = score.undoStack()->currentIndex();
    if (operation == CursorChordPitchEdit::Remove) {
        if (!exact) return EntryResult::Unchanged;
        if (chord->notes().size() == 1) {
            const auto outcome = replacePlainChordWithRest(*chord, *current.notationUndo);
            if (outcome == EntryResult::Applied)
                score.select(segment->element(current.track), SelectType::SINGLE, track2staff(current.track));
            return outcome;
        }
        current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Remove note from chord"), [&](Transaction&) {
            score.deleteItem(exact);
        });
    } else {
        const auto pitch = resolveDisplayedDiatonicStep(score, *segment, current.track, step);
        if (!pitch) return EntryResult::Unsupported;
        if (exact || chord->findNote(pitch->pitch)) return EntryResult::Unchanged;
        Note* added = nullptr;
        current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Add note to chord"), [&](Transaction& tx) {
            // The native helper advances its input state. Do not advance the
            // actual cursor while adding a tone to an existing chord.
            InputState scratch = score.inputState();
            added = NoteInput::addNote(tx, &score, chord, *pitch, false, {}, &scratch);
        });
        if (added) score.select(added, SelectType::SINGLE, track2staff(current.track));
    }
    return score.undoStack()->currentIndex() == oldIndex + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult RhythmicInputScope::applyAccidental(const QString& token, const AccidentalRequest& request)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();

    auto type = AccidentalType::NONE;
    switch (request.value) {
    case Accidental::DoubleFlat: type = AccidentalType::FLAT2; break;
    case Accidental::Flat: type = AccidentalType::FLAT; break;
    case Accidental::Natural: type = AccidentalType::NATURAL; break;
    case Accidental::Sharp: type = AccidentalType::SHARP; break;
    case Accidental::DoubleSharp: type = AccidentalType::SHARP2; break;
    case Accidental::RaiseHalfStep:
    case Accidental::LowerHalfStep: break; // resolved from the actual written note below
    default: return EntryResult::Invalid;
    }
    if ((request.omitRedundantNatural && type != AccidentalType::NATURAL)
        || (request.displayedStep
            && (*request.displayedStep < absStep(0) - absStep(60)
                || *request.displayedStep > absStep(127) - absStep(60)))) {
        return EntryResult::Invalid;
    }

    const Target current = editableTarget(m_resolve, m_method);
    if (current.score != m_expected.score || current.tick != m_expected.tick || current.track != m_expected.track
        || current.revision != m_expected.revision || current.cursorRevision != m_expected.cursorRevision
        || current.notationUndo != m_expected.notationUndo) return EntryResult::Stale;

    auto& score = *current.score;
    const auto* undo = score.undoStack();
    if (!current.notationUndo || current.track >= score.ntracks() || undo->isLocked() || undo->hasActiveTransaction()
        || score.selection().isRange() || score.selection().isLocked()) return EntryResult::Unsupported;
    auto* entry = score.inputState().cr();
    if (!entry || !entry->isChord() || entry->track() != current.track || entry->tick() != current.tick
        || entry->isGrace() || entry->tuplet() || entry->links() || entry->staffMove()) return EntryResult::Unsupported;
    auto* chord = toChord(entry);
    const auto* staff = chord->staff();
    const auto* measure = chord->measure();
    const auto* instrument = staff && staff->part() ? staff->part()->instrument(current.tick) : nullptr;
    if (!instrument || instrument->useDrumset() || staff->staffType(current.tick)->group() != StaffGroup::STANDARD
        || staff->staffList().size() != 1 || staff->timeStretch(current.tick) != Fraction(1, 1)
        || !measure || measure->isMMRest() || measure->isMeasureRepeatGroup(staff->idx())) return EntryResult::Unsupported;

    Note* note = nullptr;
    const auto clef = staff->clef(current.tick);
    if (request.displayedStep) {
        const int line = relStep(absStep(60) + *request.displayedStep, clef);
        for (auto* candidate : chord->notes()) {
            if (candidate->line() == line) {
                if (note) return EntryResult::Unsupported; // Enharmonic unison is ambiguous.
                note = candidate;
            }
        }
    } else if (chord->notes().size() == 1) {
        note = chord->notes().front();
    }
    if (!note || note->links() || note->tieBack() || note->tieFor()
        || note->incomingPartialTie() || note->outgoingPartialTie()
        || !note->spannerFor().empty() || !note->spannerBack().empty()
        || mu::engraving::Accidental::isMicrotonal(note->accidentalType())) return EntryResult::Unsupported;
    const auto& selected = score.selection().elements();
    if (selected.size() > 1) return EntryResult::Unsupported;
    if (!selected.empty()) {
        auto* anchor = selected.front();
        if (anchor != chord && (!anchor->isNote() || toNote(anchor)->chord() != chord)) return EntryResult::Unsupported;
    }

    const auto context = measure->findAccidental(note);
    const int delta = request.value == Accidental::RaiseHalfStep ? 1 : request.value == Accidental::LowerHalfStep ? -1 : 0;
    if (delta) {
        const int alteration = int(tpc2alter(note->tpc())) + delta;
        // A bounded relative edit retains the printed diatonic line. Refuse an
        // unsupported spelling rather than silently moving a different note.
        if (alteration < -2 || alteration > 2) return EntryResult::Unsupported;
        type = alteration == 0 ? AccidentalType::NATURAL
             : mu::engraving::Accidental::value2subtype(static_cast<AccidentalVal>(alteration));
    }
    if (request.omitRedundantNatural && context == AccidentalVal::NATURAL) type = AccidentalType::NONE;
    const auto alter = type == AccidentalType::NONE ? context : mu::engraving::Accidental::subtype2value(type);
    const int pitch = line2pitch(note->line(), clef, Key::C) + int(alter)
                      + (note->concertPitch() ? 0 : note->transposition());
    if (pitch < 0 || pitch > 127 || (delta && pitch != note->pitch() + delta)
        || (delta && std::any_of(chord->notes().begin(), chord->notes().end(), [note,pitch](const Note* other) {
            return other != note && other->pitch() == pitch;
        }))) return EntryResult::Unsupported;
    if (type == AccidentalType::NONE && note->pitch() == pitch && !note->accidental()) return EntryResult::Unchanged;

    // The native accidental edit owns spelling/engraving, not the script.
    // The constraints above exclude operations which could alter ties or linked scores.
    const auto undoIndex = undo->currentIndex();
    current.notationUndo->transaction(muse::TranslatableString("undoableAction", "Change accidental"), [&](Transaction&) {
        EditNote::changeAccidental(&score, note, type);
    });
    return undo->currentIndex() == undoIndex + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult RhythmicInputScope::shortenEntry(const QString& token, int numerator, int denominator, int dots)
{
    return retimeEntry(token, numerator, denominator, dots, false);
}

EntryResult RhythmicInputScope::lengthenEntryOverRests(const QString& token, int numerator, int denominator, int dots)
{
    return retimeEntry(token, numerator, denominator, dots, true);
}

EntryResult RhythmicInputScope::retimeEntry(const QString& token, int numerator, int denominator, int dots, bool mayConsumeRests)
{
    if (m_token.isEmpty() || m_token != token) return EntryResult::Stale;
    m_token.clear();
    if (numerator < 1 || numerator > 2 || denominator < 1 || denominator > 128
        || (denominator & (denominator - 1)) || (numerator == 2 && denominator != 1) || dots < 0 || dots > 3) {
        return EntryResult::Invalid;
    }
    TDuration duration(Fraction(numerator, denominator));
    duration.setDots(dots);
    if (!duration.isValid() || duration.isMeasure() || duration.fraction() <= Fraction(0, 1)) return EntryResult::Invalid;

    const Target current = editableTarget(m_resolve, m_method);
    if (!current.score || current.score != m_expected.score || current.tick != m_expected.tick
        || current.track != m_expected.track || current.revision != m_expected.revision
        || current.cursorRevision != m_expected.cursorRevision || current.notationUndo != m_expected.notationUndo) return EntryResult::Stale;
    auto* entry = current.score->inputState().cr();
    if (!current.notationUndo || !entry || entry->track() != current.track || entry->tick() != current.tick)
        return EntryResult::Unsupported;
    return retimeExplicitEntry(*entry, *current.notationUndo, duration, mayConsumeRests);
}

static EntryResult retimeEntryWithNativeGap(ChordRest& entry, mu::notation::INotationUndoStack& notationUndo,
                                           const TDuration& duration, Note* pointerNote)
{
    auto* score = entry.score();
    if (!score || score->readOnly() || notationUndo.isLocked() || !duration.isValid() || duration.isMeasure()
        || duration.fraction() <= Fraction(0, 1) || entry.isGrace() || entry.isFullMeasureRest()
        || (!entry.isChord() && entry.type() != ElementType::REST)) return EntryResult::Unsupported;
    const auto* undo = score->undoStack();
    const auto& selection = score->selection();
    auto* selected = pointerNote ? static_cast<EngravingItem*>(pointerNote)
                     : selection.isSingle() ? selection.element() : nullptr;
    if (!undo || undo->isLocked() || undo->hasActiveTransaction() || selection.isLocked() || selection.isRange()
        || !selected || InputState::chordRest(selected) != &entry
        || !entry.segment() || entry.segment()->element(entry.track()) != &entry) return EntryResult::Unsupported;
    if (entry.durationType() == duration) return EntryResult::Unchanged;
    const auto index = undo->currentIndex();
    notationUndo.transaction(muse::TranslatableString("undoableAction", "Change note duration"), [&](Transaction&) {
        // Native retiming preserves its selected item. Select the verified hit
        // first so it never tries to reselect a later note covered by this edit.
        if (pointerNote) score->select(pointerNote, SelectType::SINGLE, pointerNote->staffIdx());
        score->changeCRlen(&entry, duration);
    });
    return undo->currentIndex() == index + 1 ? EntryResult::Applied : EntryResult::Unchanged;
}

EntryResult retimeSelectedEntryWithNativeGap(ChordRest& entry, mu::notation::INotationUndoStack& notationUndo,
                                            const TDuration& duration)
{
    return retimeEntryWithNativeGap(entry, notationUndo, duration, nullptr);
}

EntryResult retimePointerNoteWithNativeGap(Note& note, mu::notation::INotationUndoStack& notationUndo,
                                          const TDuration& duration)
{
    auto* chord = note.chord();
    return chord && note.score() == chord->score() && muse::contains(chord->notes(), &note)
           ? retimeEntryWithNativeGap(*chord, notationUndo, duration, &note) : EntryResult::Unsupported;
}

EntryResult retimeExplicitEntry(ChordRest& target, mu::notation::INotationUndoStack& notationUndo,
                                const TDuration& duration, std::optional<bool> expansion, ExplicitEntryTarget source)
{
    if (!target.score() || notationUndo.isLocked() || !duration.isValid() || duration.isMeasure()
        || duration.fraction() <= Fraction(0, 1)) return EntryResult::Unsupported;
    auto& score = *target.score();
    const auto track = target.track();
    const auto tick = target.tick();
    const auto* undo = score.undoStack();
    if (score.readOnly() || track >= score.ntracks() || track % VOICES
        || undo->isLocked() || undo->hasActiveTransaction() || score.selection().isRange()
        || score.selection().isLocked()) return EntryResult::Unsupported;

    auto* entry = &target;
    if (entry->isGrace()
        || (entry->type() != ElementType::CHORD && entry->type() != ElementType::REST) || entry->isFullMeasureRest()
        || entry->tuplet() || entry->links() || entry->staffMove() || entry->beam() || !entry->visible()
        || entry->ticks() != entry->actualTicks()) return EntryResult::Unsupported;
    auto* segment = entry->segment();
    auto* measure = entry->measure();
    const auto* staff = entry->staff();
    const auto* instrument = staff && staff->part() ? staff->part()->instrument(tick) : nullptr;
    if (!measure || !segment || segment->element(track) != entry || measure->isMMRest() || measure->isAnacrusis() || !instrument
        || instrument->useDrumset() || (staff->staffType(tick)->group() != StaffGroup::STANDARD
            && !(entry->isChord() && staff->staffType(tick)->group() == StaffGroup::TAB))
        || staff->staffList().size() != 1 || staff->timeStretch(tick) != Fraction(1, 1)
        || measure->isMeasureRepeatGroup(staff->idx())
        || (entry->isRest() && toRest(entry)->isGap())) return EntryResult::Unsupported;
    if (entry->isChord()) {
        const auto* chord = toChord(entry);
        if (!chord->graceNotes().empty() || chord->tremoloTwoChord() || chord->tremoloSingleChord()) return EntryResult::Unsupported;
        for (const auto* note : chord->notes()) {
            if (note->links() || note->tieBack() || note->tieFor() || note->incomingPartialTie() || note->outgoingPartialTie()
                || !note->spannerFor().empty() || !note->spannerBack().empty()) return EntryResult::Unsupported;
        }
    }
    const auto& selection = score.selection().elements();
    if (source == ExplicitEntryTarget::CurrentSelection && !selection.empty()
        && (selection.size() != 1 || (selection.front() != entry
            && (!selection.front()->isNote() || toNote(selection.front())->chord() != entry)))) return EntryResult::Unsupported;
    if (entry->durationType() == duration) return EntryResult::Unchanged;
    const auto end = tick + duration.fraction();
    const auto oldEnd = tick + entry->ticks();
    if (end == oldEnd || (expansion && (end > oldEnd) != *expansion)
        || end > measure->endTick() || oldEnd > measure->endTick()) return EntryResult::Unsupported;
    const bool pointerShortening = source == ExplicitEntryTarget::VerifiedPointer && end < oldEnd;
    for (auto* inner = segment->next(); inner && inner->tick() < oldEnd; inner = inner->next()) {
        if (inner->segmentType() == SegmentType::ChordRest
            && (!pointerShortening || inner->element(track))) return EntryResult::Unsupported;
    }

    std::vector<Rest*> consumedRests;
    Fraction retainedTailEnd = oldEnd;
    if (end > oldEnd) {
        // Only contiguous, explicit, undecorated rests in this track can be
        // consumed. A spatial gap or a later note is never treated as room.
        for (auto* s = segment->next(); s && s->measure() == measure && retainedTailEnd < end; s = s->next()) {
            if (s->tick() < oldEnd) continue;
            if (s->segmentType() != SegmentType::ChordRest || s->generated() || s->links() || s->header() || s->trailer()
                || s->tick() != retainedTailEnd || !s->annotations().empty()) {
                return EntryResult::Unsupported;
            }
            auto* element = s->element(track);
            if (!element || element->type() != ElementType::REST
                || std::count_if(s->elist().cbegin(), s->elist().cend(), [](const auto* item) { return item != nullptr; }) != 1) {
                return EntryResult::Unsupported;
            }
            auto* rest = toRest(element);
            if (rest->generated() || !rest->visible() || rest->isGap() || rest->isFullMeasureRest()
                || rest->isSmall() || rest->durationType().dots() != 0
                || rest->tuplet() || rest->links() || rest->staffMove() || rest->beam()
                || !rest->el().empty() || !rest->lyrics().empty() || rest->isUserModified()
                || rest->ticks() != rest->durationType().fraction() || rest->ticks() != rest->actualTicks()
                || rest->ticks() <= Fraction(0, 1)) return EntryResult::Unsupported;
            const auto& cursor = score.inputState();
            if (s == cursor.segment() || s == cursor.lastSegment()) return EntryResult::Unsupported;
            consumedRests.push_back(rest);
            retainedTailEnd += rest->ticks();
        }
        if (retainedTailEnd < end || retainedTailEnd > measure->endTick()) return EntryResult::Unsupported;
        // A partial final rest cannot hide an intervening chord/rest or a
        // structural boundary. Do not write into a segment owned by anything else.
        const auto* afterLastRest = consumedRests.back()->segment()->next();
        if (afterLastRest && afterLastRest->measure() == measure && afterLastRest->tick() < retainedTailEnd) {
            return EntryResult::Unsupported;
        }
    }
    for (const auto& interval : score.spannerMap().findOverlapping(tick.ticks(), retainedTailEnd.ticks())) {
        if (!pointerShortening || !interval.value) return EntryResult::Unsupported;
        const auto* span = interval.value;
        // A shorter pointer-targeted chord retains both its identity and its tick.
        // Overlapping markings on other tracks and ordinary slur/hairpin anchors
        // do not occupy a rest slot; do not make those unrelated marks block the edit.
        if (span->track() != track && span->effectiveTrack2() != track) continue;
        if (!span->isSlur() && !span->isHairpin()) return EntryResult::Unsupported;
    }

    struct Remainder {
        std::unique_ptr<Segment> segment;
        std::unique_ptr<Rest> rest;
    };
    std::vector<Remainder> planned;
    Fraction at = end;
    const auto rests = end == retainedTailEnd ? std::vector<TDuration>() :
                       toRhythmicDurationList(retainedTailEnd - end, true, end - measure->tick(), measure->timesig(),
                                              measure, 0, Fraction(1, 1));
    for (const auto& value : rests) {
        if (!value.isValid() || value.isMeasure() || value.fraction() <= Fraction(0, 1) || at + value.fraction() > retainedTailEnd) {
            return EntryResult::Unsupported;
        }
        // In a polyphonic score the exact slot may already host a shorter note
        // on another staff/voice. Reuse it without rewriting its other tracks.
        Segment* existing = pointerShortening ? measure->findSegment(SegmentType::ChordRest, at) : nullptr;
        if (existing && (!existing->enabled() || existing->element(track))) return EntryResult::Unsupported;
        auto slot = existing ? std::unique_ptr<Segment>()
                             : std::unique_ptr<Segment>(Factory::createSegment(measure, SegmentType::ChordRest, at - measure->tick()));
        auto rest = std::unique_ptr<Rest>(Factory::createRest(existing ? existing : slot.get()));
        rest->setTrack(track);
        rest->setDurationType(value);
        rest->setTicks(value.fraction());
        planned.push_back({std::move(slot), std::move(rest)});
        at += value.fraction();
    }
    if (at != retainedTailEnd) return EntryResult::Unsupported;

    // Change the real element in place (including its pitches and marking
    // identity); do not invoke changeCRlen/makeGap or consume a later note.
    const auto oldIndex = undo->currentIndex();
    notationUndo.transaction(muse::TranslatableString("undoableAction", "Set duration"), [&](Transaction& tx) {
        for (auto* rest : consumedRests) {
            auto* slot = rest->segment();
            tx.push(new RemoveElement(rest));
            tx.push(new RemoveElement(slot));
        }
        score.undoChangeChordRestLen(entry, duration);
        for (auto& remainder : planned) {
            if (remainder.segment) tx.push(new AddElement(remainder.segment.release()));
            tx.push(new AddElement(remainder.rest.release()));
        }
    });
    return undo->currentIndex() == oldIndex + 1 ? EntryResult::Applied : EntryResult::Unsupported;
}

EntryResult RhythmicInputScope::requestEntry(const QString& token, const Request& request)
{
    if (m_token.isEmpty() || m_token != token) {
        return EntryResult::Stale;
    }
    m_token.clear(); // Single use, even on a refused edit; never replay in another view.
    if (m_navigationOnly) return EntryResult::Unsupported;
    const auto count = request.notes.size();
    switch (request.kind) {
    case EntryKind::SingleNote: if (count != 1) return EntryResult::Invalid; break;
    case EntryKind::Chord: if (count < 2 || count > 128) return EntryResult::Invalid; break;
    case EntryKind::Rest: if (count != 0) return EntryResult::Invalid; break;
    default: return EntryResult::Invalid;
    }
    switch (request.cursorMove) {
    case CursorMove::Stay:
    case CursorMove::ToEnd: break;
    default: return EntryResult::Invalid;
    }
    if (request.dots < 0 || request.dots > 3 || request.numerator < 1 || request.numerator > 2
        || request.denominator < 1 || request.denominator > 128
        || (request.denominator & (request.denominator - 1))
        || (request.numerator == 2 && request.denominator != 1)) {
        return EntryResult::Invalid;
    }
    TDuration duration(Fraction(request.numerator, request.denominator));
    duration.setDots(request.dots);
    if (request.startTuplet && request.fillTupletRest) return EntryResult::Invalid;
    if (request.startTuplet || request.fillTupletRest) {
        return replaceTupletRest(m_expected, [this]() { return editableTarget(m_resolve, m_method); },
                                 duration, request.notes, request.startTuplet, request.cursorMove);
    }
    return replacePlainRest(m_expected, [this]() { return editableTarget(m_resolve, m_method); },
                            duration, request.notes, request.cursorMove);
}
}
