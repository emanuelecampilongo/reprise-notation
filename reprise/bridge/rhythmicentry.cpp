// SPDX-License-Identifier: GPL-3.0-only
#include "rhythmicentry.h"
#include "rhythmicinputscope.h"
#include "notation/inotationundostack.h"

#include <array>
#include <memory>

#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/input.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/sig.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/addremoveelement.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"

using namespace mu::engraving;

leasedinput::EntryResult leasedinput::replacePlainRest(const Target& expected, const ResolveTarget& resolveCurrent,
                                                       const TDuration& duration, const std::vector<Pitch>& pitches,
                                                       CursorMove cursorMove)
{
    if (!resolveCurrent || !expected.score || !expected.revision) {
        return EntryResult::Stale;
    }

    if ((cursorMove != CursorMove::Stay && cursorMove != CursorMove::ToEnd)
        || !duration.isValid() || duration.isMeasure() || duration.fraction() <= Fraction(0, 1)
        || pitches.size() > 128) {
        return EntryResult::Invalid;
    }

    const Target current = resolveCurrent();
    if (expected.score != current.score || expected.tick != current.tick || expected.track != current.track
        || expected.revision != current.revision || expected.notationUndo != current.notationUndo
        || expected.cursorRevision != current.cursorRevision) {
        return EntryResult::Stale;
    }

    MasterScore& score = *current.score;
    const auto track = current.track;
    auto* manager = score.transactionManager();
    auto* undoStack = score.undoStack();
    if (score.readOnly() || !undoStack || undoStack->isLocked() || undoStack->hasActiveTransaction()
        || manager->currentTransaction() || score.selection().isRange()
        || track >= score.ntracks() || track % VOICES != 0) {
        return EntryResult::Unsupported;
    }

    const Staff* staff = score.staff(track2staff(track));
    if (!staff->isPitchedStaff(current.tick) || staff->staffList().size() != 1
        || staff->timeStretch(current.tick) != Fraction(1, 1)) {
        return EntryResult::Unsupported;
    }

    Segment* segment = score.tick2segment(current.tick, false, SegmentType::ChordRest);
    auto* item = segment ? segment->element(track) : nullptr;
    if (!item || !item->isRest() || item->type() != ElementType::REST) {
        return EntryResult::Unsupported;
    }

    // Resolve in the revalidated cursor, before changing any score object.
    // Keep NoteVal intact: a sounding MIDI pitch cannot encode enharmonic spelling.
    std::vector<NoteVal> resolvedNotes;
    std::array<bool, 128> seen {};
    for (const Pitch& pitch : pitches) {
        if (pitch.velocity < 0 || pitch.velocity > 127) return EntryResult::Invalid;
        auto value = NoteVal(pitch.concertPitch);
        if (pitch.displayedStep) {
            if (pitch.concertPitch != -1) return EntryResult::Invalid;
            const auto resolved = reprise::resolveDisplayedDiatonicStep(score, *segment, track, *pitch.displayedStep);
            if (!resolved) return EntryResult::Unsupported;
            value = *resolved;
        }
        if (value.pitch < 0 || value.pitch > 127 || seen[value.pitch]) return EntryResult::Invalid;
        seen[value.pitch] = true;
        value.velocityOverride = pitch.velocity;
        resolvedNotes.push_back(value);
    }
    Rest* rest = toRest(item);
    Measure* measure = segment->measure();
    const Fraction end = current.tick + duration.fraction();
    const Fraction originalEnd = current.tick + rest->actualTicks();
    if (!measure || measure->isMMRest() || measure->isMeasureRepeatGroup(track2staff(track))
        || rest->track() != track || !rest->visible() || rest->offset() != PointF()
        || !rest->autoplace() || rest->isGap() || rest->isSmall() || rest->tuplet() || rest->links()
        || rest->beam() || !rest->el().empty() || !rest->lyrics().empty()
        || !segment->annotations().empty() || end > originalEnd || originalEnd > measure->endTick()
        || rest->ticks() != rest->actualTicks()
        || !score.spannerMap().findOverlapping(current.tick.ticks(), originalEnd.ticks()).empty()) {
        return EntryResult::Unsupported;
    }

    const auto& selected = score.selection().elements();
    const auto& liveInput = score.inputState();
    if (!selected.empty()
        && (selected.size() != 1 || selected.front() != rest || !rest->selected()
            || !liveInput.noteEntryMode() || liveInput.segment() != segment || liveInput.track() != track)) {
        return EntryResult::Unsupported;
    }
    if (selected.empty() && rest->selected()) {
        return EntryResult::Unsupported;
    }

    if (end == originalEnd && pitches.empty() && rest->durationType() == duration) {
        return EntryResult::Unchanged;
    }

    struct Remainder {
        std::unique_ptr<Segment> segment;
        std::unique_ptr<Rest> rest;
    };
    std::vector<Remainder> remainder;
    if (end < originalEnd) {
        // Divide only this rest, never a later rest or any other voice.
        // Leave irregular/pickup measures and interior segments alone.
        if (measure->isAnacrusis()
            || (rest->isFullMeasureRest() && (current.tick != measure->tick() || originalEnd != measure->endTick()))) {
            return EntryResult::Unsupported;
        }
        for (auto* inner = segment->next(); inner && inner->tick() < originalEnd; inner = inner->next()) {
            if (inner->segmentType() == SegmentType::ChordRest) {
                return EntryResult::Unsupported;
            }
        }

        // Same native grouping helper that Measure::fillGap uses. Check the
        // exact planned ticks before creating any undoable object in the score.
        const Fraction len = originalEnd - end;
        const auto durations = toRhythmicDurationList(len, true, end - measure->tick(), measure->timesig(),
                                                      measure, 0, Fraction(1, 1));
        Fraction at = end;
        for (const TDuration& d : durations) {
            if (!d.isValid() || d.isMeasure() || d.fraction() <= Fraction(0, 1) || at + d.fraction() > originalEnd) {
                return EntryResult::Unsupported;
            }
            auto newSegment = std::unique_ptr<Segment>(Factory::createSegment(measure, SegmentType::ChordRest, at - measure->tick()));
            auto newRest = std::unique_ptr<Rest>(Factory::createRest(newSegment.get()));
            newRest->setTrack(track);
            newRest->setDurationType(d);
            newRest->setTicks(d.fraction());
            remainder.push_back({ std::move(newSegment), std::move(newRest) });
            at += d.fraction();
        }
        if (at != originalEnd) {
            return EntryResult::Unsupported;
        }
    }

    Segment* nextInput = nullptr;
    InputState originalInput = score.inputState();
    if (cursorMove == CursorMove::ToEnd) {
        if (!originalInput.noteEntryMode() || originalInput.segment() != segment || originalInput.track() != track) {
            return EntryResult::Stale;
        }
        if (!remainder.empty()) {
            nextInput = remainder.front().segment.get();
        } else {
            nextInput = score.tick2segment(end, false, SegmentType::ChordRest);
            if (!nextInput || nextInput->tick() != end || nextInput->measure()->isMMRest() || !nextInput->element(track)) {
                return EntryResult::Unsupported; // Don't fabricate a cursor position or append a measure.
            }
        }
    }

    // Build the entire replacement while detached. No makeGap, incremental
    // pitch edits or rollback. The validated splice becomes one native Undo.
    std::unique_ptr<ChordRest> replacement;
    if (pitches.empty()) {
        replacement.reset(Factory::createRest(segment));
    } else {
        replacement.reset(Factory::createChord(segment));
    }
    replacement->setTrack(track);
    replacement->setDurationType(duration);
    replacement->setTicks(duration.fraction());
    if (replacement->isChord()) {
        auto* chord = toChord(replacement.get());
        for (const NoteVal& value : resolvedNotes) {
            auto* note = Factory::createNote(chord);
            chord->add(note);
            note->setNval(value, current.tick);
        }
    }

    const auto undoIndex = undoStack->currentIndex();
    const auto apply = [&](Transaction& tx) {
        tx.push(new ChangeElement(rest, replacement.release()));
        for (auto& part : remainder) {
            // Same segment-before-element ordering as Measure::undoGetSegment
            // and Score::undoAddCR; Undo removes the rest before its segment.
            tx.push(new AddElement(part.segment.release()));
            tx.push(new AddElement(part.rest.release()));
        }
        if (nextInput) {
            score.inputState().setSegment(nextInput);
            score.inputState().setBeyondScore(false);
        }
    };
    const muse::TranslatableString label("engraving", "Replace rest with rhythmic entry");
    if (current.notationUndo) {
        // The native notation wrapper owns stackChanged. Do not separately
        // notify or wrap a second engraving transaction.
        current.notationUndo->transaction(label, apply);
    } else {
        manager->transaction(label, apply); // Only engine-level fixtures.
    }
    if (undoStack->currentIndex() != undoIndex + 1) {
        // Native transaction may itself unwind on a reported engine error.
        // It doesn't guarantee restoration of transient InputState on unwind.
        if (nextInput) {
            score.setInputState(originalInput);
        }
        return EntryResult::Unsupported;
    }
    return EntryResult::Applied;
}
