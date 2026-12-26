// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>
#include <QVector>
#include <QCoreApplication>
#include <QJSEngine>
#include <QDir>
#include <QFile>
#include <QKeyEvent>
#include "scopedrhythmickey.h"
#include "scopedrhythmicrequest.h"
#include "async/asyncable.h"
#include "notation/internal/notationundostack.h"
#include "engraving/dom/input.h"
#include "rhythmicinputscope.h"
#include "scopedinputobservation.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/tuplet.h"
#include "engraving/editing/addremoveelement.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/note.h"
#include "engraving/dom/pitchspelling.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/utils.h"
#include "engraving/dom/segment.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "utils/scorerw.h"
#include "rhythmicentry.h"
using namespace mu::engraving;
using namespace mu::engraving::leasedinput;

class LeasedRhythmicEntry : public ::testing::Test
{
protected:
    void SetUp() override
    {
        score.reset(ScoreRW::readScore(u"note_data/empty.mscx"));
        ASSERT_TRUE(score);
    }
    EngravingItem* slot()
    {
        auto* segment = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
        return segment ? segment->element(0) : nullptr;
    }
    Target target() { return { score.get(), Fraction(0, 1), 0, 1 }; }
    EntryResult apply(const std::vector<Pitch>& pitches, TDuration duration = TDuration(Fraction(1, 1)))
    {
        return replacePlainRest(target(), [&]() { return target(); }, duration, pitches);
    }
    std::unique_ptr<MasterScore> score;
};

TEST_F(LeasedRhythmicEntry, BoundedTupletWritesNotesAndRestWithAtomicUndo)
{
    auto* original = slot();
    ASSERT_TRUE(original && original->isRest());
    auto& cursor = score->inputState();
    cursor.setTrack(0);
    cursor.setSegment(toRest(original)->segment());
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    cursor.setNoteEntryMode(true);
    const auto index = score->undoStack()->currentIndex();
    const auto current = [&]() { return Target{score.get(), cursor.tick(), cursor.track(), 1}; };
    const TDuration eighth(DurationType::V_EIGHTH);
    const auto write = [&](const std::vector<Pitch>& notes, std::optional<Fraction> ratio) {
        return replaceTupletRest(current(), current, eighth, notes, ratio, CursorMove::ToEnd);
    };
    EXPECT_EQ(EntryResult::Unsupported, replaceTupletRest(current(), current, TDuration(DurationType::V_WHOLE),
                                                         {{60,0}}, Fraction(3,2), CursorMove::ToEnd));
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    ASSERT_EQ(EntryResult::Applied, write({{60,0},{64,0}}, Fraction(3,2)));
    auto* first = toChord(slot());
    ASSERT_TRUE(first && first->tuplet());
    auto* tuplet = first->tuplet();
    EXPECT_EQ(Fraction(3,2), tuplet->ratio());
    EXPECT_EQ(3u, tuplet->elements().size());
    EXPECT_EQ(2u, first->notes().size());
    EXPECT_EQ(eighth, first->durationType());
    EXPECT_EQ(Fraction(1,12), first->actualTicks());
    EXPECT_EQ(Fraction(1,12), cursor.tick());
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    // Refuse nested construction and a value that does not fit the slot.
    EXPECT_EQ(EntryResult::Unsupported, write({{65,0}}, Fraction(3,2)));
    EXPECT_EQ(EntryResult::Unsupported, replaceTupletRest(current(), current, TDuration(DurationType::V_QUARTER),
                                                         {{65,0}}, {}, CursorMove::ToEnd));
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    ASSERT_EQ(EntryResult::Unchanged, write({}, {}));
    EXPECT_EQ(Fraction(1,6), cursor.tick());
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    ASSERT_EQ(EntryResult::Applied, write({{67,0}}, {}));
    EXPECT_EQ(Fraction(1,4), cursor.tick());
    EXPECT_EQ(index+2, score->undoStack()->currentIndex());
    EXPECT_EQ(3u, tuplet->elements().size());
    auto* third = score->tick2segment(Fraction(1,6), false, SegmentType::ChordRest)->cr(0);
    ASSERT_TRUE(third && third->isChord());
    EXPECT_EQ(67, toChord(third)->upNote()->pitch());
    EXPECT_EQ(tuplet, third->tuplet());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    EXPECT_EQ(original, slot());
}

TEST_F(LeasedRhythmicEntry, BoundedTupletFirstRestAndWrongVoice)
{
    auto* original = slot();
    ASSERT_TRUE(original && original->isRest());
    auto& cursor = score->inputState();
    cursor.setTrack(1);
    cursor.setSegment(toRest(original)->segment());
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    cursor.setNoteEntryMode(true);
    const auto index = score->undoStack()->currentIndex();
    const auto current = [&]() { return Target{score.get(), cursor.tick(), cursor.track(), 1}; };
    const TDuration eighth(DurationType::V_EIGHTH);
    EXPECT_EQ(EntryResult::Unsupported, replaceTupletRest(current(), current, eighth, {{60,0}}, Fraction(3,2), CursorMove::ToEnd));
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    cursor.setTrack(0);
    ASSERT_EQ(EntryResult::Applied, replaceTupletRest(current(), current, eighth, {}, Fraction(3,2), CursorMove::ToEnd));
    ASSERT_TRUE(slot()->isRest());
    EXPECT_TRUE(toRest(slot())->tuplet());
    EXPECT_EQ(Fraction(1,12), cursor.tick());
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(original, slot());
}

TEST_F(LeasedRhythmicEntry, EveryDeclaredEqualSubdivisionRatioAdvancesAndUndoesExactly)
{
    const TDuration eighth(DurationType::V_EIGHTH);
    for (const Fraction ratio : {Fraction(2,3), Fraction(3,2), Fraction(4,3), Fraction(5,4),
                                 Fraction(6,4), Fraction(7,4), Fraction(8,6)}) {
        SCOPED_TRACE(ratio.toString().toStdString());
        score.reset(ScoreRW::readScore(u"note_data/empty.mscx"));
        ASSERT_TRUE(score && slot() && slot()->isRest());
        auto* original = slot();
        auto& cursor = score->inputState();
        cursor.setTrack(0);
        cursor.setSegment(toRest(original)->segment());
        cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
        cursor.setNoteEntryMode(true);
        const auto current = [&]() { return Target{score.get(), cursor.tick(), cursor.track(), 1}; };
        const auto index = score->undoStack()->currentIndex();
        const auto step = eighth.fraction() / ratio;
        if (replaceTupletRest(current(), current, eighth, {{60,0}}, ratio, CursorMove::ToEnd) != EntryResult::Applied) {
            EXPECT_EQ(index, score->undoStack()->currentIndex());
            EXPECT_EQ(original, slot());
            ADD_FAILURE() << "declared ratio could not be written";
            continue;
        }
        auto* chord = toChord(slot());
        ASSERT_TRUE(chord && chord->tuplet());
        auto* tuplet = chord->tuplet();
        EXPECT_EQ(size_t(ratio.numerator()), tuplet->elements().size());
        EXPECT_EQ(ratio, tuplet->ratio());
        EXPECT_EQ(step, cursor.tick());
        for (int i = 1; i < ratio.numerator(); ++i) {
            ASSERT_EQ(EntryResult::Applied, replaceTupletRest(current(), current, eighth, {{61+i,0}}, {}, CursorMove::ToEnd));
            EXPECT_EQ(step * (i+1), cursor.tick());
        }
        EXPECT_EQ(eighth.fraction() * ratio.denominator(), cursor.tick());
        EXPECT_EQ(index + ratio.numerator(), score->undoStack()->currentIndex());
        for (int i = 0; i < ratio.numerator(); ++i) score->undoRedo(true, nullptr);
        EXPECT_EQ(index, score->undoStack()->currentIndex());
        EXPECT_EQ(original, slot());
    }
}
TEST_F(LeasedRhythmicEntry, SelectedTupletContinuationUsesFreshLeaseAndNativeUndo)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    } source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto* original = slot();
    ASSERT_TRUE(original && original->isRest());
    score->select(original, SelectType::SINGLE, 0);
    auto& input = score->inputState();
    input.setSegment(toRest(original)->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target{score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision()};
    };
    const auto index = score->undoStack()->currentIndex();
    for(int i = 0; i < 3; ++i) {
        SCOPED_TRACE(i);
        Scope::Request request{Scope::EntryKind::SingleNote, 1, 8, 0, {{60+i, 0}}, CursorMove::ToEnd};
        if(i == 0) request.startTuplet = Fraction(3,2);
        else request.fillTupletRest = true;
        const auto before = resolve();
        Scope scope(resolve);
        const auto result = scope.requestEntry(scope.cursorToken(), request);
        ASSERT_EQ(EntryResult::Applied, result);
        const auto after = resolve();
        EXPECT_EQ(Fraction(i+1, 12), after.tick);
        EXPECT_TRUE(reprise::isOwnedRhythmicContinuation(before, after, request, result))
            << "cursor revisions " << before.cursorRevision << " -> " << after.cursorRevision
            << "; score revisions " << before.revision << " -> " << after.revision;
        const auto& selected = score->selection().elements();
        EXPECT_TRUE(selected.empty() || (selected.size() == 1 && selected.front() == input.cr()))
            << "selection does not match next input entry";
    }
    EXPECT_EQ(index+3, score->undoStack()->currentIndex());
    for(int i=0;i<3;++i) undo->undo(nullptr);
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    EXPECT_EQ(original, slot());
}
TEST_F(LeasedRhythmicEntry, SingleAndChordUndoRedo)
{
    for (const std::vector<Pitch>& pitches : { std::vector<Pitch>{{64, 75}}, std::vector<Pitch>{{60, 75}, {64, 90}, {67, 87}} }) {
        ASSERT_TRUE(slot());
        auto* original = slot();
        ASSERT_TRUE(original->isRest());
        auto idx = score->undoStack()->currentIndex();
        ASSERT_EQ(EntryResult::Applied, apply(pitches));
        ASSERT_TRUE(slot()->isChord());
        auto* chord = toChord(slot());
        ASSERT_EQ(pitches.size(), chord->notes().size());
        for (size_t i = 0; i < pitches.size(); ++i) {
            EXPECT_EQ(pitches[i].concertPitch, chord->notes()[i]->pitch());
            EXPECT_EQ(pitches[i].velocity, chord->notes()[i]->userVelocity());
        }
        EXPECT_EQ(idx + 1, score->undoStack()->currentIndex());
        EXPECT_EQ(EntryResult::Unsupported, apply(pitches)); // No overwrite.
        EXPECT_EQ(idx + 1, score->undoStack()->currentIndex());
        score->undoRedo(true, nullptr);
        EXPECT_EQ(original, slot());
        EXPECT_EQ(idx, score->undoStack()->currentIndex());
        score->undoRedo(false, nullptr);
        EXPECT_EQ(chord, slot());
        score->undoRedo(true, nullptr);
    }
}

TEST_F(LeasedRhythmicEntry, ExplicitRestAndNoOp)
{
    auto* original = slot();
    ASSERT_TRUE(original && original->isRest());
    ASSERT_TRUE(toChordRest(original)->isFullMeasureRest());
    auto idx = score->undoStack()->currentIndex();
    ASSERT_EQ(EntryResult::Applied, apply({}));
    EXPECT_TRUE(slot()->isRest());
    EXPECT_FALSE(toChordRest(slot())->isFullMeasureRest());
    EXPECT_EQ(EntryResult::Unchanged, apply({}));
    EXPECT_EQ(idx + 1, score->undoStack()->currentIndex());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(original, slot());
}

TEST_F(LeasedRhythmicEntry, RejectsBeforeUndo)
{
    auto* original = slot();
    auto idx = score->undoStack()->currentIndex();
    EXPECT_EQ(EntryResult::Invalid, apply({{64, 80}, {64, 60}}));
    EXPECT_EQ(EntryResult::Unsupported, apply({{64, 80}}, TDuration(Fraction(2, 1))));
    auto stale = target();
    ++stale.revision;
    EXPECT_EQ(EntryResult::Stale, replacePlainRest(stale, [&]() { return target(); }, TDuration(Fraction(1, 1)), {}));
    EXPECT_EQ(EntryResult::Stale, replacePlainRest(target(), []() { return Target{}; }, TDuration(Fraction(1, 1)), {}));
    score->transactionManager()->transaction(muse::TranslatableString("engraving", "Test"), [&](Transaction&) {
        EXPECT_EQ(EntryResult::Unsupported, apply({{64, 80}}));
    });
    EXPECT_EQ(original, slot());
    EXPECT_EQ(idx, score->undoStack()->currentIndex());
}

TEST_F(LeasedRhythmicEntry, SplitsWholeRestWithinMeasureAndUndoRedo)
{
    auto* original = slot();
    ASSERT_TRUE(original);
    auto* measure = toChordRest(original)->measure();
    ASSERT_TRUE(measure && measure->nextMeasure());
    auto* next = measure->nextMeasure();
    auto* nextStart = next->findSegment(SegmentType::ChordRest, next->tick());
    ASSERT_TRUE(nextStart);
    auto* nextRest = nextStart->element(0);
    const Fraction end = measure->endTick();
    const auto index = score->undoStack()->currentIndex();

    using Pitches = std::vector<Pitch>;
    using Case = std::pair<TDuration, Pitches>;
    for (const auto& [duration, pitches] : {
        Case { TDuration(Fraction(1, 4)), {{ 65, 87 }} },
        Case { TDuration(Fraction(1, 8)), {{ 60, 65 }, { 64, 82 }, { 67, 91 }} },
        Case { TDuration(Fraction(1, 128)), {} }
    }) {
        ASSERT_EQ(EntryResult::Applied, apply(pitches, duration));
        ASSERT_TRUE(slot());
        EXPECT_EQ(pitches.empty(), slot()->isRest());
        EXPECT_EQ(duration.fraction(), toChordRest(slot())->ticks());
        if (!pitches.empty()) {
            ASSERT_TRUE(slot()->isChord());
            EXPECT_EQ(pitches.size(), toChord(slot())->notes().size());
        }

        auto verifySpan = [&]() {
            Fraction expected = measure->tick();
            for (auto* s = measure->first(); s; s = s->next()) {
                auto* item = s->segmentType() == SegmentType::ChordRest ? s->element(0) : nullptr;
                if (!item) {
                    continue;
                }
                ASSERT_TRUE(item->isChordRest());
                EXPECT_EQ(expected, s->tick());
                if (expected != measure->tick()) {
                    EXPECT_TRUE(item->isRest());
                }
                expected += toChordRest(item)->actualTicks();
            }
            EXPECT_EQ(end, expected);
            EXPECT_EQ(end, measure->endTick());
            EXPECT_EQ(end, next->tick());
            EXPECT_EQ(nextRest, nextStart->element(0));
        };

        verifySpan();
        EXPECT_EQ(index + 1, score->undoStack()->currentIndex());
        auto* added = slot();
        score->undoRedo(true, nullptr);
        EXPECT_EQ(index, score->undoStack()->currentIndex());
        EXPECT_EQ(original, slot());
        EXPECT_EQ(nullptr, measure->findSegment(SegmentType::ChordRest, measure->tick() + duration.fraction()));
        score->undoRedo(false, nullptr);
        EXPECT_EQ(added, slot());
        verifySpan();
        score->undoRedo(true, nullptr);
    }
}

TEST_F(LeasedRhythmicEntry, RefusesAnOccupiedInteriorSegmentEvenInAnotherVoice)
{
    auto* original = slot();
    ASSERT_TRUE(original);
    auto* measure = toChordRest(original)->measure();
    const Fraction at = measure->tick() + Fraction(1, 4);
    Segment* interior = nullptr;
    score->transactionManager()->transaction(muse::TranslatableString("engraving", "Test fixture"), [&](Transaction& tx) {
        interior = measure->undoGetSegment(SegmentType::ChordRest, at);
        auto* r = Factory::createRest(interior, TDuration(Fraction(1, 4)));
        r->setTrack(1);
        r->setTicks(Fraction(1, 4));
        tx.push(new AddElement(r));
    });
    ASSERT_TRUE(interior && interior->element(1));
    auto idx = score->undoStack()->currentIndex();
    EXPECT_EQ(EntryResult::Unsupported, apply({{63, 90}}, TDuration(Fraction(1, 8))));
    EXPECT_EQ(original, slot());
    EXPECT_EQ(nullptr, interior->element(0));
    EXPECT_EQ(idx, score->undoStack()->currentIndex());
}
TEST_F(LeasedRhythmicEntry, ScopedNoteChordRestAdvancesNativeInputAndUndoesPositions)
{
    using Scope = reprise::RhythmicInputScope;
    const auto kind = Scope::EntryKind::SingleNote;
    const auto move = CursorMove::ToEnd;
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isChordRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    uint64_t revision = 1;
    const auto resolver = [&]() { return Target { score.get(), input.tick(), input.track(), revision }; };
    auto idx = score->undoStack()->currentIndex();

    const QVector<Scope::Request> sequence {
        { kind, 1, 4, 0, {{60, 75}}, move },
        { Scope::EntryKind::Chord, 1, 8, 0, {{62, 70}, {65, 80}}, move },
        { Scope::EntryKind::Rest, 1, 16, 0, {}, move }
    };
    const QVector<Fraction> positions { Fraction(0, 1), Fraction(1, 4), Fraction(3, 8), Fraction(7, 16) };

    for (qsizetype i = 0; i < sequence.size(); ++i) {
        Scope scope(resolver);
        const auto token = scope.cursorToken();
        ASSERT_FALSE(token.isEmpty());
        ASSERT_EQ(EntryResult::Applied, scope.requestEntry(token, sequence[i]));
        EXPECT_EQ(positions[i + 1], input.tick());
        EXPECT_EQ(idx + static_cast<size_t>(i + 1), score->undoStack()->currentIndex());
        EXPECT_EQ(EntryResult::Stale, scope.requestEntry(token, sequence[i]));
        ++revision;
    }
    for (qsizetype i = sequence.size(); i > 0; --i) {
        score->undoRedo(true, nullptr);
        EXPECT_EQ(positions[i - 1], input.tick());
        auto* restored = input.cr();
        ASSERT_TRUE(restored);
        EXPECT_TRUE(restored->isRest());
    }
    for (qsizetype i = 0; i < sequence.size(); ++i) {
        score->undoRedo(false, nullptr);
        EXPECT_EQ(positions[i + 1], input.tick());
    }
}

TEST_F(LeasedRhythmicEntry, ScopedRefusesWrongGenerationAndDisabledOrChangedInput)
{
    using Scope = reprise::RhythmicInputScope;
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isChordRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    uint64_t revision = 1;
    const auto resolver = [&]() { return Target { score.get(), input.tick(), input.track(), revision }; };
    const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{60, 75}}, CursorMove::Stay };
    auto idx = score->undoStack()->currentIndex();
    Scope disabled(resolver);
    EXPECT_TRUE(disabled.cursorToken().isEmpty());

    input.setNoteEntryMode(true);
    Scope earlier(resolver);
    Scope another(resolver);
    ASSERT_FALSE(earlier.cursorToken().isEmpty());
    EXPECT_EQ(EntryResult::Stale, earlier.requestEntry(another.cursorToken(), request));
    ++revision;
    EXPECT_EQ(EntryResult::Stale, earlier.requestEntry(earlier.cursorToken(), request));

    Scope changed(resolver);
    input.setTrack(1);
    EXPECT_EQ(EntryResult::Stale, changed.requestEntry(changed.cursorToken(), request));
    input.setTrack(0);
    Scope stay(resolver);
    EXPECT_EQ(EntryResult::Applied, stay.requestEntry(stay.cursorToken(), request));
    EXPECT_EQ(Fraction(0, 1), input.tick());
    EXPECT_EQ(idx + 1, score->undoStack()->currentIndex());
}
TEST_F(LeasedRhythmicEntry, AcceptsOnlyMatchingSingleSelectionAndRestoresItOnUndo)
{
    using Scope = reprise::RhythmicInputScope;
    auto* original = slot();
    ASSERT_TRUE(original && original->isRest());
    auto& input = score->inputState();
    auto* start = toChordRest(original)->segment();
    auto* later = score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(later && later->element(0));
    auto* other = later->element(0);
    const auto resolver = [&]() { return Target { score.get(), input.tick(), input.track(), 1 }; };
    const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{60, 75}}, CursorMove::ToEnd };

    // Same native SINGLE selection as startNoteInput uses, at the first rest.
    score->select(other, SelectType::SINGLE, 0);
    input.setSegment(start);
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    Scope mismatch(resolver);
    EXPECT_EQ(EntryResult::Unsupported, mismatch.requestEntry(mismatch.cursorToken(), request));
    ASSERT_EQ(1u, score->selection().elements().size());
    EXPECT_EQ(other, score->selection().elements().front());

    score->select(original, SelectType::SINGLE, 0);
    score->select(other, SelectType::ADD, 0);
    input.setSegment(start);
    Scope multiple(resolver);
    ASSERT_EQ(2u, score->selection().elements().size());
    EXPECT_EQ(EntryResult::Unsupported, multiple.requestEntry(multiple.cursorToken(), request));
    EXPECT_EQ(2u, score->selection().elements().size());

    score->select(original, SelectType::SINGLE, 0);
    ASSERT_EQ(1u, score->selection().elements().size());
    ASSERT_EQ(original, score->selection().elements().front());
    input.setSegment(start);
    Scope matching(resolver);
    ASSERT_EQ(EntryResult::Applied, matching.requestEntry(matching.cursorToken(), request));
    EXPECT_TRUE(score->selection().elements().empty());
    EXPECT_EQ(Fraction(1, 4), input.tick());
    score->undoRedo(true, nullptr);
    ASSERT_EQ(1u, score->selection().elements().size());
    EXPECT_EQ(original, score->selection().elements().front());
    EXPECT_EQ(start, input.segment());
    score->undoRedo(false, nullptr);
    EXPECT_TRUE(score->selection().elements().empty());
    EXPECT_EQ(Fraction(1, 4), input.tick());
}
TEST_F(LeasedRhythmicEntry, MeasureNavigationMovesSelectionAndCursorButDoesNotWrite)
{
    using Scope = reprise::RhythmicInputScope;
    using Direction = Scope::MeasureDirection;
    auto* start = slot();
    ASSERT_TRUE(start && start->isRest());
    auto* next = score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(next && next->element(0));
    auto& input = score->inputState();
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    input.setDuration(TDuration(Fraction(1, 8)));
    score->select(start, SelectType::SINGLE, 0);
    uint64_t revision = 1;
    const auto resolver = [&]() { return Target { score.get(), input.tick(), input.track(), revision }; };
    const auto undoIndex = score->undoStack()->currentIndex();
    Scope first(resolver);
    const auto firstToken = first.cursorToken();
    ASSERT_FALSE(firstToken.isEmpty());
    EXPECT_EQ(EntryResult::Unchanged, first.moveMeasure(firstToken, Direction::Previous));
    EXPECT_EQ(EntryResult::Stale, first.moveMeasure(firstToken, Direction::Next));
    EXPECT_EQ(Fraction(0, 1), input.tick());

    Scope forward(resolver);
    EXPECT_EQ(EntryResult::Applied, forward.moveMeasure(forward.cursorToken(), Direction::Next));
    EXPECT_EQ(next, input.segment());
    EXPECT_EQ(0u, input.track());
    EXPECT_EQ(next->element(0), score->selection().elements().front());
    EXPECT_EQ(Fraction(1, 8), input.duration().fraction());
    EXPECT_TRUE(input.noteEntryMode());

    Scope back(resolver);
    EXPECT_EQ(EntryResult::Applied, back.moveMeasure(back.cursorToken(), Direction::Previous));
    EXPECT_EQ(start, input.cr());
    EXPECT_EQ(start, score->selection().elements().front());
    EXPECT_EQ(undoIndex, score->undoStack()->currentIndex());

    Scope stale(resolver);
    ++revision;
    EXPECT_EQ(EntryResult::Stale, stale.moveMeasure(stale.cursorToken(), Direction::Next));
    EXPECT_EQ(start, input.cr());
}

TEST_F(LeasedRhythmicEntry, EntryNavigationAlignsSelectionAndCursorWithoutUndo)
{
    using Scope = reprise::RhythmicInputScope;
    using Direction = Scope::EntryDirection;
    class ScoreSource final : public mu::notation::IGetScore {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    } source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    auto* start = toChordRest(slot())->segment();
    input.setSegment(start);
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target{score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision()};
    };
    Scope add(resolve);
    ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(),
        {Scope::EntryKind::SingleNote, 1, 4, 0, {{60,75}}, Scope::CursorMove::ToEnd}));
    auto* note = toChord(start->element(0))->upNote();
    auto* after = input.segment();
    ASSERT_TRUE(after && after != start && after->element(0)->isRest());
    // Reproduce the native left-arrow mismatch: selection is the previous
    // note while the input caret still points at the following rest.
    score->select(note, SelectType::SINGLE, 0);
    input.setSegment(after);
    input.setDuration(TDuration(Fraction(1,8)));
    const auto before = score->undoStack()->currentIndex();
    const auto revision = score->undoStack()->editRevision();
    const auto move = [&](Direction direction) {
        Scope lease(resolve);
        return lease.moveEntry(lease.cursorToken(), direction);
    };
    ASSERT_EQ(EntryResult::Applied, move(Direction::Previous));
    EXPECT_EQ(start, input.segment()); EXPECT_EQ(note, score->selection().element());
    EXPECT_EQ(Fraction(1,8), input.duration().fraction());
    EXPECT_EQ(EntryResult::Unchanged, move(Direction::Previous));
    Scope dot(resolve);
    ASSERT_EQ(EntryResult::Applied, dot.lengthenEntryOverRests(dot.cursorToken(),1,4,1));
    EXPECT_EQ(1, note->chord()->durationType().dots());
    EXPECT_EQ(before+1, score->undoStack()->currentIndex());
    undo->undo(nullptr);
    ASSERT_EQ(start, input.segment());
    ASSERT_EQ(EntryResult::Applied, move(Direction::Next));
    EXPECT_EQ(after, input.segment()); EXPECT_EQ(after->element(0), score->selection().element());
    ASSERT_EQ(EntryResult::Applied, move(Direction::Next)); // half rest of first measure
    auto* tail = input.segment();
    ASSERT_TRUE(tail && tail->measure() == start->measure());
    ASSERT_EQ(EntryResult::Applied, move(Direction::Next)); // first note/rest of adjacent measure
    EXPECT_EQ(Fraction(1,1), input.tick()); EXPECT_EQ(track_idx_t(0), input.track());
    ASSERT_EQ(EntryResult::Applied, move(Direction::Previous)); EXPECT_EQ(tail,input.segment());
    EXPECT_EQ(before, score->undoStack()->currentIndex());
    EXPECT_GE(score->undoStack()->editRevision(), revision); // edit+undo may advance revision
    const auto navRevision = score->undoStack()->editRevision();
    // A terminal cursor permits navigation only, not edits.
    auto* last = score->lastMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(last && last->element(0));
    input.setSegment(last); input.setBeyondScore(true);
    Scope afterEnd(resolve);
    ASSERT_TRUE(afterEnd.navigationOnly());
    EXPECT_EQ(EntryResult::Unsupported, afterEnd.requestEntry(afterEnd.cursorToken(),
        {Scope::EntryKind::SingleNote,1,4,0,{{64,0}},Scope::CursorMove::ToEnd}));
    EXPECT_EQ(EntryResult::Unchanged, move(Direction::Next));
    ASSERT_EQ(EntryResult::Applied, move(Direction::Previous));
    EXPECT_FALSE(input.beyondScore()); EXPECT_EQ(last,input.segment());
    EXPECT_EQ(last->element(0),score->selection().element());
    EXPECT_EQ(navRevision,score->undoStack()->editRevision()); EXPECT_EQ(before,score->undoStack()->currentIndex());
    Scope stale(resolve);
    input.setTrack(1);
    EXPECT_EQ(EntryResult::Stale,stale.moveEntry(stale.cursorToken(),Direction::Previous));
    EXPECT_EQ(track_idx_t(1),input.track());
}

TEST_F(LeasedRhythmicEntry, EntryNavigationKeepsExactSecondaryVoiceAndSkipsPadding)
{
    using Scope = reprise::RhythmicInputScope;
    using Direction = Scope::EntryDirection;
    ASSERT_EQ(EntryResult::Applied, apply({{60,0}}, TDuration(DurationType::V_QUARTER)));
    auto* start = toChordRest(slot())->segment();
    auto* next = start->next(SegmentType::ChordRest);
    ASSERT_TRUE(next && next->element(0));
    auto* next2 = next->next(SegmentType::ChordRest);
    ASSERT_TRUE(next2 && next2->element(0));
    score->transactionManager()->transaction(muse::TranslatableString("test", "Secondary voice fixtures"), [&](Transaction& tx) {
        for (auto* at : {start,next,next2}) {
            auto* rest = Factory::createRest(at,TDuration(DurationType::V_QUARTER));
            rest->setTrack(1); rest->setTicks(Fraction(1,4));
            if (at == next) rest->setGap(true);
            tx.push(new AddElement(rest));
        }
    });
    auto& input=score->inputState();
    input.setNoteEntryMode(true); input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    score->select(start->element(1),SelectType::SINGLE,0); input.setTrack(1); input.setSegment(start);
    const auto resolve=[&](){return Target{score.get(),input.tick(),input.track(),score->undoStack()->editRevision(),{},input.cursorRevision()};};
    const auto index=score->undoStack()->currentIndex();
    Scope right(resolve);
    EXPECT_EQ(EntryResult::Applied,right.moveEntry(right.cursorToken(),Direction::Next));
    EXPECT_EQ(next2,input.segment()); EXPECT_EQ(track_idx_t(1),input.track()); EXPECT_EQ(next2->element(1),score->selection().element());
    Scope left(resolve);
    EXPECT_EQ(EntryResult::Applied,left.moveEntry(left.cursorToken(),Direction::Previous));
    EXPECT_EQ(start,input.segment()); EXPECT_EQ(track_idx_t(1),input.track()); EXPECT_EQ(start->element(1),score->selection().element());
    EXPECT_EQ(index,score->undoStack()->currentIndex());
}
TEST_F(LeasedRhythmicEntry, ResolvesKeySignatureInTrebleAndBass)
{
    std::unique_ptr<MasterScore> piano(ScoreRW::readScore(u"all_elements_data/goldberg.mscx"));
    ASSERT_TRUE(piano && piano->firstMeasure());
    auto* segment = piano->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    EXPECT_EQ(ClefType::G, piano->staff(0)->clef(segment->tick()));
    EXPECT_EQ(ClefType::F, piano->staff(1)->clef(segment->tick()));
    const auto index = piano->undoStack()->currentIndex();
    for (track_idx_t track : {track_idx_t(0), track_idx_t(VOICES)}) {
        const auto middle = reprise::resolveDisplayedDiatonicStep(*piano, *segment, track, 0);
        ASSERT_TRUE(middle);
        EXPECT_EQ(60, middle->pitch);
        const auto sharp = reprise::resolveDisplayedDiatonicStep(*piano, *segment, track, 3);
        ASSERT_TRUE(sharp);
        EXPECT_EQ(66, sharp->pitch);
        const auto lower = reprise::resolveDisplayedDiatonicStep(*piano, *segment, track, -7);
        ASSERT_TRUE(lower);
        EXPECT_EQ(48, lower->pitch);
    }
    EXPECT_EQ(index, piano->undoStack()->currentIndex());
    EXPECT_FALSE(reprise::resolveDisplayedDiatonicStep(*piano, *segment, piano->ntracks(), 0));
    EXPECT_FALSE(reprise::resolveDisplayedDiatonicStep(*piano, *segment, 0, 1000000));
    EXPECT_FALSE(reprise::resolveDisplayedDiatonicStep(*score, *segment, 0, 0));
}

TEST_F(LeasedRhythmicEntry, ResolvesTransposingClarinetInWrittenAndConcertDisplay)
{
    std::unique_ptr<MasterScore> clarinet(ScoreRW::readScore(u"note_data/tpc-transpose.mscx"));
    ASSERT_TRUE(clarinet && clarinet->firstMeasure());
    auto* segment = clarinet->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    EXPECT_EQ(-2, clarinet->staff(0)->transpose(segment->tick()).chromatic);
    clarinet->style().set(Sid::concertPitch, false);
    const auto written = reprise::resolveDisplayedDiatonicStep(*clarinet, *segment, 0, 0);
    ASSERT_TRUE(written);
    EXPECT_EQ(58, written->pitch);
    EXPECT_EQ(Tpc::TPC_C, written->tpc2);
    EXPECT_EQ(Tpc::TPC_B_B, written->tpc1);
    clarinet->style().set(Sid::concertPitch, true);
    const auto concert = reprise::resolveDisplayedDiatonicStep(*clarinet, *segment, 0, 0);
    ASSERT_TRUE(concert);
    EXPECT_EQ(60, concert->pitch);
    EXPECT_EQ(Tpc::TPC_C, concert->tpc1);
}
TEST_F(LeasedRhythmicEntry, SpelledEntryKeepsCFlatThroughUndoRedo)
{
    using Scope = reprise::RhythmicInputScope;
    score->style().set(Sid::concertPitch, true);
    KeySigEvent key;
    key.setKey(Key::G_B);
    score->staff(0)->setKey(Fraction(0, 1), key);
    auto* original = slot();
    ASSERT_TRUE(original && original->isRest());
    auto& input = score->inputState();
    input.setSegment(toChordRest(original)->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolver = [&]() { return Target { score.get(), input.tick(), input.track(), 1 }; };
    auto index = score->undoStack()->currentIndex();
    Scope bad(resolver);
    Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{-1, 0, 100}}, CursorMove::ToEnd };
    EXPECT_EQ(EntryResult::Unsupported, bad.requestEntry(bad.cursorToken(), request));
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    EXPECT_EQ(original, slot());

    Scope good(resolver);
    request.notes[0].displayedStep = 0;
    ASSERT_EQ(EntryResult::Applied, good.requestEntry(good.cursorToken(), request));
    ASSERT_TRUE(slot()->isChord());
    const auto* note = toChord(slot())->notes().front();
    EXPECT_EQ(59, note->pitch());
    EXPECT_EQ(Tpc::TPC_C_B, note->tpc1());
    EXPECT_EQ(index + 1, score->undoStack()->currentIndex());
    score->undoRedo(true, nullptr);
    EXPECT_EQ(original, slot());
    score->undoRedo(false, nullptr);
    ASSERT_TRUE(slot()->isChord());
    EXPECT_EQ(Tpc::TPC_C_B, toChord(slot())->notes().front()->tpc1());
}

TEST_F(LeasedRhythmicEntry, NotationStackAnnouncesUndoAvailabilityOncePerCommit)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    muse::async::Asyncable observer;
    std::vector<std::pair<bool, bool>> enabled;
    undo->stackChanged().onNotify(&observer, [&]() { enabled.emplace_back(undo->canUndo(), undo->canRedo()); });
    auto* before = slot();
    ASSERT_TRUE(before && before->isRest());
    auto& input = score->inputState();
    input.setSegment(toChordRest(before)->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolver = [&]() { return Target { score.get(), input.tick(), input.track(), undo->currentStateIndex() + 1, undo }; };
    EXPECT_FALSE(undo->canUndo());
    EXPECT_FALSE(undo->canRedo());
    const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{60, 75}}, CursorMove::Stay };
    const auto pristineRevision = score->undoStack()->editRevision();
    Scope edit(resolver);
    ASSERT_EQ(EntryResult::Applied, edit.requestEntry(edit.cursorToken(), request));
    QCoreApplication::processEvents();
    ASSERT_EQ(1u, enabled.size());
    const auto committedRevision = score->undoStack()->editRevision();
    EXPECT_GT(committedRevision, pristineRevision);
    EXPECT_EQ(std::make_pair(true, false), enabled.back());
    EXPECT_EQ(1u, undo->undoRedoActionCount());

    Scope refused(resolver);
    EXPECT_EQ(EntryResult::Unsupported, refused.requestEntry(refused.cursorToken(), request));
    QCoreApplication::processEvents();
    EXPECT_EQ(1u, enabled.size());
    undo->undo(nullptr);
    QCoreApplication::processEvents();
    ASSERT_EQ(2u, enabled.size());
    EXPECT_EQ(std::make_pair(false, true), enabled.back());
    EXPECT_EQ(before, slot());
    undo->redo(nullptr);
    QCoreApplication::processEvents();
    ASSERT_EQ(3u, enabled.size());
    EXPECT_GT(score->undoStack()->editRevision(), committedRevision);
    EXPECT_EQ(std::make_pair(true, false), enabled.back());
    EXPECT_TRUE(slot()->isChord());
}

TEST(ScopedInputObservation, DeliveredCursorEdgesAndOldOwnerIsolation)
{
    reprise::ScopedInputEpoch epoch;
    reprise::ScopedInputObservation observer(epoch);
    muse::async::Notification selection;
    muse::async::Notification changed;
    auto first = std::make_shared<int>(1);
    auto second = std::make_shared<int>(2);
    ASSERT_TRUE(observer.rebind(first));
    observer.add(selection);
    observer.add(changed);
    const auto atA = epoch.snapshot();
    selection.notify(); // A to B
    changed.notify();   // B to A (before the next delivered key)
    QCoreApplication::processEvents();
    EXPECT_FALSE(epoch.matches(atA));
    EXPECT_GE(epoch.snapshot(), atA + 2);

    ASSERT_TRUE(observer.rebind(second));
    const auto next = epoch.snapshot();
    selection.notify(); // Old score can no longer modify the new lease.
    QCoreApplication::processEvents();
    EXPECT_TRUE(epoch.matches(next));
}

TEST_F(LeasedRhythmicEntry, NativeCursorRevisionRejectsReturnToTheSameSegment)
{
    using Scope = reprise::RhythmicInputScope;
    auto& input = score->inputState();
    auto* a = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
    auto* b = score->tick2segment(Fraction(1, 1), false, SegmentType::ChordRest);
    ASSERT_TRUE(a && b);
    input.setSegment(a);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const InputState earlier = input;
    const auto resolver = [&]() {
        return Target { score.get(), input.tick(), input.track(), 1, {}, input.cursorRevision() };
    };
    Scope pending(resolver);
    ASSERT_FALSE(pending.cursorToken().isEmpty());
    input.moveInputPos(b);
    input.moveInputPos(a);
    EXPECT_EQ(a, input.segment());
    EXPECT_GT(input.cursorRevision(), earlier.cursorRevision());
    EXPECT_EQ(EntryResult::Stale, pending.moveMeasure(pending.cursorToken(), Scope::MeasureDirection::Next));

    const auto beforeRestore = input.cursorRevision();
    score->setInputState(earlier); // Same restoration routine used by native Undo and Redo.
    EXPECT_EQ(a, input.segment());
    EXPECT_GT(input.cursorRevision(), beforeRestore);
    const auto beforeTrack = input.cursorRevision();
    input.setTrack(1);
    input.setTrack(0);
    EXPECT_GT(input.cursorRevision(), beforeTrack);
    const auto beforeMode = input.cursorRevision();
    input.setNoteEntryMode(false);
    input.setNoteEntryMode(true);
    EXPECT_GT(input.cursorRevision(), beforeMode);
}

TEST_F(LeasedRhythmicEntry, OnlySingleOwnedNativeWriteAdvancesContinuation)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{60, 75}}, CursorMove::ToEnd };
    for (int i = 0; i < 2; ++i) {
        const Target before = resolve();
        Scope scope(resolve);
        const auto token = scope.cursorToken();
        const auto outcome = scope.requestEntry(token, request);
        ASSERT_EQ(EntryResult::Applied, outcome);
        const Target after = resolve();
        EXPECT_TRUE(reprise::isOwnedRhythmicContinuation(before, after, request, outcome));
        EXPECT_FALSE(reprise::isOwnedRhythmicContinuation(before, after, request, EntryResult::Unsupported));
        auto* current = input.segment();
        input.setSegment(toChordRest(slot())->segment());
        input.setSegment(current);
        EXPECT_FALSE(reprise::isOwnedRhythmicContinuation(before, resolve(), request, outcome));
    }
    EXPECT_EQ(Fraction(1, 2), input.tick());
    const Target beforeUndo = resolve();
    undo->undo(nullptr);
    undo->redo(nullptr);
    EXPECT_EQ(beforeUndo.tick, input.tick());
    EXPECT_GT(resolve().revision, beforeUndo.revision);
    Scope restart(resolve);
    EXPECT_EQ(EntryResult::Applied, restart.moveMeasure(restart.cursorToken(), Scope::MeasureDirection::Current));
    EXPECT_EQ(Fraction(0, 1), input.tick());
    EXPECT_EQ(2u, undo->undoRedoActionCount()); // Move is not an edit.
}

TEST_F(LeasedRhythmicEntry, FirstMeasureEntryIgnoresVoicePaddingButNotWrittenRests)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target {score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision()};
    };
    Scope addRest(resolve);
    ASSERT_EQ(EntryResult::Applied, addRest.requestEntry(addRest.cursorToken(),
        {Scope::EntryKind::Rest, 1, 4, 0, {}, Scope::CursorMove::ToEnd}));
    Scope addNote(resolve);
    ASSERT_EQ(EntryResult::Applied, addNote.requestEntry(addNote.cursorToken(),
        {Scope::EntryKind::SingleNote, 1, 4, 0, {{60, 75}}, Scope::CursorMove::ToEnd}));
    ASSERT_EQ(Fraction(1, 2), input.tick());
    ASSERT_TRUE(slot() && slot()->type() == ElementType::REST);
    auto* padding = toRest(slot());
    const auto index = score->undoStack()->currentIndex();
    Scope written(resolve);
    EXPECT_EQ(EntryResult::Applied, written.moveMeasure(written.cursorToken(), Scope::MeasureDirection::Current));
    EXPECT_EQ(Fraction(0, 1), input.tick());
    padding->setGap(true); // Fixture only: invisible voice padding, not a written rest.
    Scope afterPadding(resolve);
    EXPECT_EQ(EntryResult::Applied, afterPadding.moveMeasure(afterPadding.cursorToken(), Scope::MeasureDirection::Current));
    EXPECT_EQ(Fraction(1, 4), input.tick());
    EXPECT_EQ(track_idx_t(0), input.track());
    EXPECT_EQ(index, score->undoStack()->currentIndex());
}

TEST_F(LeasedRhythmicEntry, CursorChordToRestPreservesDurationOnsetAndUndo)
{
    using Scope = reprise::RhythmicInputScope;
    using Replacement = Scope::CursorRestReplacement;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    for (const auto& pitches : {std::vector<Pitch>{{60, 75}}, std::vector<Pitch>{{60, 75}, {64, 80}}}) {
        ASSERT_EQ(EntryResult::Applied, apply(pitches, TDuration(Fraction(1, 4))));
        ASSERT_TRUE(slot() && slot()->isChord());
        auto* chord = toChord(slot());
        auto* segment = chord->segment();
        auto* nextRest = segment->next(SegmentType::ChordRest)->element(0);
        ASSERT_TRUE(nextRest && nextRest->isRest());
        auto& input = score->inputState();
        input.setSegment(segment);
        input.setTrack(0);
        input.setNoteEntryMode(true);
        input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
        input.setDuration(TDuration(Fraction(1, 8))); // Doesn't determine replacement length.
        score->select(chord->upNote(), SelectType::SINGLE, 0);
        const auto resolve = [&]() {
            return Target {score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision()};
        };
        const auto index = score->undoStack()->currentIndex();
        if (pitches.size() > 1) {
            Scope wrongMode(resolve);
            EXPECT_EQ(EntryResult::Unsupported, wrongMode.replaceCursorChordWithRest(wrongMode.cursorToken(), Replacement::SingletonChord));
            EXPECT_EQ(index, score->undoStack()->currentIndex());
            EXPECT_EQ(chord, slot());
        }
        Scope target(resolve);
        ASSERT_EQ(EntryResult::Applied, target.replaceCursorChordWithRest(target.cursorToken(),
            pitches.size() > 1 ? Replacement::EntireChord : Replacement::SingletonChord));
        ASSERT_TRUE(slot() && slot()->type() == ElementType::REST);
        EXPECT_EQ(Fraction(1, 4), toRest(slot())->ticks());
        EXPECT_EQ(Fraction(0, 1), input.tick());
        EXPECT_EQ(track_idx_t(0), input.track());
        EXPECT_EQ(nextRest, segment->next(SegmentType::ChordRest)->element(0));
        EXPECT_EQ(index + 1, score->undoStack()->currentIndex());
        undo->undo(nullptr);
        EXPECT_EQ(chord, slot());
        EXPECT_EQ(index, score->undoStack()->currentIndex());
        undo->undo(nullptr); // Restore the fixture, independent of the next case.
    }
}

TEST_F(LeasedRhythmicEntry, CursorChordPitchEditsExactDisplayedLineAndUndo)
{
    using Scope = reprise::RhythmicInputScope;
    using Edit = Scope::CursorChordPitchEdit;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    ASSERT_EQ(EntryResult::Applied, apply({{60, 75}, {64, 80}}, TDuration(Fraction(1, 4))));
    ASSERT_TRUE(slot() && slot()->isChord());
    auto* chord = toChord(slot());
    score->select(chord->upNote(), SelectType::SINGLE, 0); // Deliberately select E, not the requested C.
    auto& input = score->inputState();
    input.setSegment(chord->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    score->doLayout();
    const auto resolve = [&]() {
        return Target {score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision()};
    };
    const auto index = score->undoStack()->currentIndex();
    Scope noF(resolve);
    EXPECT_EQ(EntryResult::Unchanged, noF.editCursorChordPitch(noF.cursorToken(), Edit::Remove, 3));
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    Scope removeC(resolve);
    ASSERT_EQ(EntryResult::Applied, removeC.editCursorChordPitch(removeC.cursorToken(), Edit::Remove, 0));
    ASSERT_EQ(1u, chord->notes().size());
    EXPECT_EQ(64, chord->upNote()->pitch());
    EXPECT_EQ(index + 1, score->undoStack()->currentIndex());
    EXPECT_EQ(Fraction(0, 1), input.tick());
    undo->undo(nullptr);
    EXPECT_EQ(2u, chord->notes().size());
    Scope addF(resolve);
    ASSERT_EQ(EntryResult::Applied, addF.editCursorChordPitch(addF.cursorToken(), Edit::Add, 3));
    EXPECT_EQ(3u, chord->notes().size());
    EXPECT_NE(nullptr, chord->findNote(65));
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    EXPECT_EQ(Fraction(0, 1), input.tick());
    EXPECT_EQ(index + 1, score->undoStack()->currentIndex());
    undo->undo(nullptr);
    EXPECT_EQ(2u, chord->notes().size());
}

TEST_F(LeasedRhythmicEntry, ScopedAccidentalMutatesOnlyOneSpelledNoteAndUndo)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ASSERT_EQ(EntryResult::Applied, apply({{60, 75}, {64, 75}}));
    auto* chord = toChord(slot());
    auto* c = chord->notes().front();
    auto* e = chord->notes().back();
    ASSERT_EQ(60, c->pitch());
    ASSERT_EQ(64, e->pitch());

    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    input.setSegment(chord->segment());
    input.setTrack(chord->track());
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const auto attempt = [&](Scope::Accidental value, std::optional<int> step, bool omit = false) {
        Scope scope(resolve);
        return scope.applyAccidental(scope.cursorToken(), {value, step, omit});
    };
    const auto initial = score->undoStack()->currentIndex();
    EXPECT_EQ(EntryResult::Unsupported, attempt(Scope::Accidental::Sharp, {}));
    EXPECT_EQ(EntryResult::Unsupported, attempt(Scope::Accidental::Sharp, 1));
    EXPECT_EQ(initial, score->undoStack()->currentIndex());
    ASSERT_EQ(EntryResult::Applied, attempt(Scope::Accidental::Sharp, 0));
    EXPECT_EQ(chord, slot());
    EXPECT_EQ(61, c->pitch());
    EXPECT_EQ(Tpc::TPC_C_S, c->tpc1());
    EXPECT_EQ(64, e->pitch());
    EXPECT_EQ(initial + 1, score->undoStack()->currentIndex());
    EXPECT_EQ(chord->segment(), input.segment());
    undo->undo(nullptr);
    EXPECT_EQ(60, c->pitch());
    EXPECT_EQ(Tpc::TPC_C, c->tpc1());
    undo->redo(nullptr);
    EXPECT_EQ(61, c->pitch());
    EXPECT_EQ(Tpc::TPC_C_S, c->tpc1());
    ASSERT_EQ(EntryResult::Applied, attempt(Scope::Accidental::Natural, 0, true));
    EXPECT_EQ(60, c->pitch());
    EXPECT_EQ(64, e->pitch());
    ASSERT_EQ(EntryResult::Applied, attempt(Scope::Accidental::RaiseHalfStep, 0));
    EXPECT_EQ(61, c->pitch());
    EXPECT_EQ(64, e->pitch());
    ASSERT_EQ(EntryResult::Applied, attempt(Scope::Accidental::RaiseHalfStep, 0));
    EXPECT_EQ(62, c->pitch());
    const auto doubleSharpIndex = score->undoStack()->currentIndex();
    EXPECT_EQ(EntryResult::Unsupported, attempt(Scope::Accidental::RaiseHalfStep, 0));
    EXPECT_EQ(doubleSharpIndex, score->undoStack()->currentIndex());
    ASSERT_EQ(EntryResult::Applied, attempt(Scope::Accidental::LowerHalfStep, 0));
    EXPECT_EQ(61, c->pitch());
    EXPECT_EQ(64, e->pitch());
    undo->undo(nullptr);
    EXPECT_EQ(62, c->pitch());
    EXPECT_EQ(64, e->pitch());
}

TEST_F(LeasedRhythmicEntry, ShortenKeepsChordIdentityPitchesAndBarWithOneUndo)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    TDuration dotted(Fraction(1, 4));
    dotted.setDots(1);
    ASSERT_EQ(EntryResult::Applied, apply({{60, 75}, {64, 75}}, dotted));
    auto* chord = toChord(slot());
    auto* firstPitch = chord->notes().front();
    auto* secondPitch = chord->notes().back();
    auto* next = score->tick2segment(Fraction(3, 8), false, SegmentType::ChordRest);
    ASSERT_TRUE(next);
    auto* originalRemainder = next->element(0);
    ASSERT_TRUE(originalRemainder && originalRemainder->isRest());
    const auto measureLength = chord->measure()->ticks();
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    input.setSegment(chord->segment());
    input.setTrack(chord->track());
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const auto initial = score->undoStack()->currentIndex();
    Scope larger(resolve);
    EXPECT_EQ(EntryResult::Unsupported, larger.shortenEntry(larger.cursorToken(), 1, 2, 0));
    EXPECT_EQ(initial, score->undoStack()->currentIndex());
    EXPECT_EQ(dotted, chord->durationType());

    Scope change(resolve);
    ASSERT_EQ(EntryResult::Applied, change.shortenEntry(change.cursorToken(), 1, 4, 0));
    EXPECT_EQ(initial + 1, score->undoStack()->currentIndex());
    ASSERT_EQ(chord, slot());
    EXPECT_EQ(firstPitch, chord->notes().front());
    EXPECT_EQ(secondPitch, chord->notes().back());
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    EXPECT_EQ(Fraction(0, 1), input.tick());
    EXPECT_EQ(measureLength, chord->measure()->ticks());
    EXPECT_EQ(originalRemainder, next->element(0));
    auto* gap = score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest);
    ASSERT_TRUE(gap && gap->tick() == Fraction(1, 4));
    auto* rest = gap->element(0);
    ASSERT_TRUE(rest && rest->isRest());
    EXPECT_EQ(Fraction(1, 8), toRest(rest)->ticks());

    undo->undo(nullptr);
    EXPECT_EQ(chord, slot());
    EXPECT_EQ(dotted, chord->durationType());
    EXPECT_NE(gap, score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest));
    EXPECT_EQ(originalRemainder, next->element(0));
    undo->redo(nullptr);
    EXPECT_EQ(chord, slot());
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    EXPECT_EQ(gap, score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest));
    EXPECT_EQ(originalRemainder, next->element(0));
}

TEST_F(LeasedRhythmicEntry, LengthenUsesOnlyAdjacentPlainRestAndPreservesChordNextNoteAndUndo)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ASSERT_EQ(EntryResult::Applied, apply({{60, 75}, {64, 81}}, TDuration(Fraction(1, 4))));
    auto* chord = toChord(slot());
    auto* originalFirst = chord->notes().front();
    auto* originalLast = chord->notes().back();
    const auto firstTPC = originalFirst->tpc1();
    auto* originalRestSegment = chord->measure()->findSegment(SegmentType::ChordRest, Fraction(1, 4));
    ASSERT_TRUE(originalRestSegment);
    ASSERT_TRUE(originalRestSegment->element(0) && originalRestSegment->element(0)->isRest());
    auto* originalRest = toRest(originalRestSegment->element(0));
    ASSERT_EQ(Fraction(1, 4), originalRest->ticks());
    const Target later { score.get(), Fraction(1, 2), 0, 1 };
    ASSERT_EQ(EntryResult::Applied, replacePlainRest(later, [&]() { return later; },
                                                    TDuration(Fraction(1, 2)), {{67, 83}}));
    auto* laterSegment = chord->measure()->findSegment(SegmentType::ChordRest, later.tick);
    ASSERT_TRUE(laterSegment && laterSegment->element(0) && laterSegment->element(0)->isChord());
    auto* laterNote = toChord(laterSegment->element(0))->upNote();

    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    input.setSegment(chord->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const auto lengthen = [&](int n, int d, int dots) {
        Scope scope(resolve);
        return scope.lengthenEntryOverRests(scope.cursorToken(), n, d, dots);
    };
    const auto initial = score->undoStack()->currentIndex();
    const auto measureLength = chord->measure()->ticks();
    EXPECT_EQ(EntryResult::Unsupported, lengthen(1, 1, 0)); // A later chord is never room.
    EXPECT_EQ(EntryResult::Unsupported, lengthen(2, 1, 0)); // Would cross the bar.
    originalRest->setSmall(true);
    EXPECT_EQ(EntryResult::Unsupported, lengthen(1, 4, 1)); // Decorated/nonplain rest.
    originalRest->setSmall(false);
    EXPECT_EQ(initial, score->undoStack()->currentIndex());
    EXPECT_EQ(originalRest, originalRestSegment->element(0));
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    ASSERT_EQ(EntryResult::Applied, lengthen(1, 4, 1));
    EXPECT_EQ(initial + 1, score->undoStack()->currentIndex());
    EXPECT_EQ(Fraction(3, 8), chord->ticks());
    EXPECT_EQ(1, chord->durationType().dots());
    EXPECT_EQ(chord, slot());
    EXPECT_EQ(originalFirst, chord->notes().front());
    EXPECT_EQ(originalLast, chord->notes().back());
    EXPECT_EQ(firstTPC, originalFirst->tpc1());
    EXPECT_EQ(67, laterNote->pitch());
    EXPECT_EQ(later.tick, laterNote->tick());
    EXPECT_EQ(measureLength, chord->measure()->ticks());
    EXPECT_EQ(Fraction(0, 1), input.tick());
    EXPECT_FALSE(chord->measure()->findSegment(SegmentType::ChordRest, Fraction(1, 4)));
    auto* suffix = chord->measure()->findSegment(SegmentType::ChordRest, Fraction(3, 8));
    ASSERT_TRUE(suffix && suffix->element(0) && suffix->element(0)->isRest());
    EXPECT_EQ(Fraction(1, 8), toRest(suffix->element(0))->ticks());

    undo->undo(nullptr);
    EXPECT_EQ(initial, score->undoStack()->currentIndex());
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    EXPECT_EQ(originalRest, originalRestSegment->element(0));
    EXPECT_EQ(originalRestSegment, chord->measure()->findSegment(SegmentType::ChordRest, Fraction(1, 4)));
    EXPECT_FALSE(chord->measure()->findSegment(SegmentType::ChordRest, Fraction(3, 8)));
    undo->redo(nullptr);
    EXPECT_EQ(initial + 1, score->undoStack()->currentIndex());
    EXPECT_EQ(Fraction(3, 8), chord->ticks());
    EXPECT_EQ(suffix, chord->measure()->findSegment(SegmentType::ChordRest, Fraction(3, 8)));
    Scope undot(resolve);
    EXPECT_EQ(EntryResult::Applied, undot.shortenEntry(undot.cursorToken(), 1, 4, 0));
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    EXPECT_EQ(later.tick, laterNote->tick());

    // Undo both edits, then consume the complete adjacent rest with no suffix.
    undo->undo(nullptr);
    undo->undo(nullptr);
    ASSERT_EQ(initial, score->undoStack()->currentIndex());
    ASSERT_EQ(EntryResult::Applied, lengthen(1, 2, 0));
    EXPECT_EQ(Fraction(1, 2), chord->ticks());
    EXPECT_EQ(later.tick, laterNote->tick());
    EXPECT_EQ(initial + 1, score->undoStack()->currentIndex());
}

TEST_F(LeasedRhythmicEntry, RepeatedDotsUseOnlyAvailableRestsAndUndoIndependently)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    } source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    ASSERT_EQ(EntryResult::Applied, apply({{60,0}}, TDuration(DurationType::V_QUARTER)));
    auto* chord = toChord(slot());
    ASSERT_TRUE(chord);
    auto* note = chord->upNote();
    auto& cursor = score->inputState();
    score->select(note, SelectType::SINGLE, 0);
    cursor.setNoteEntryMode(true);
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target{score.get(), cursor.tick(), cursor.track(), score->undoStack()->editRevision(), undo, cursor.cursorRevision()};
    };
    // Exercise the runtime's actual QJSEngine module on normalized Qt key
    // events, then decode its typed request and commit through the live scope.
    QJSEngine engine;
    auto modules = engine.newObject();
    engine.globalObject().setProperty(QStringLiteral("modules"), modules);
    ASSERT_FALSE(engine.evaluate(QStringLiteral("function require(key) { return modules[key]; }")).isError());
    const auto candidate = qEnvironmentVariable("REPRISE_QA_BUNDLE_ROOT");
    const auto moduleRoot = candidate.isEmpty() ? QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../speed-entry")
                            : QDir(candidate).filePath(QStringLiteral("speed-entry"));
    const auto load = [&](const QString& name) {
        QFile file(QDir(moduleRoot).filePath(name));
        if (!file.open(QIODevice::ReadOnly)) return QJSValue();
        return engine.evaluate(QStringLiteral("(function(){let exports = {};\n")
                               + QString::fromUtf8(file.readAll()) + QStringLiteral("\nreturn exports;})()"), file.fileName());
    };
    for (const auto& module : {QStringLiteral("alphakey-policy.js"), QStringLiteral("transient-entry-policy.js"),
                               QStringLiteral("measure-navigation.js")}) {
        const auto script = load(module);
        ASSERT_TRUE(script.isObject() && !script.isError()) << script.toString().toStdString();
        modules.setProperty(QStringLiteral("./") + module, script);
    }
    auto script = load(QStringLiteral("computer-keyboard.js"));
    ASSERT_TRUE(script.isObject() && !script.isError()) << script.toString().toStdString();
    auto callback = script.property(QStringLiteral("rhythmKey"));
    ASSERT_TRUE(callback.isCallable());
    const auto dispatch = [&](const QKeyEvent& input, Scope& scope, bool eligible = true) {
        const auto event = reprise::normalizeRhythmicKeyEvent(input);
        if (!event) return QJSValue(false);
        auto state = engine.newObject();
        state.setProperty(QStringLiteral("windows"), true);
        state.setProperty(QStringLiteral("generation"), QString::number(score->undoStack()->editRevision()));
        state.setProperty(QStringLiteral("entryIsChord"), true);
        state.setProperty(QStringLiteral("entryDots"), chord->durationType().dots());
        state.setProperty(QStringLiteral("entryBaseNumerator"), 1);
        state.setProperty(QStringLiteral("entryBaseDenominator"), 4);
        state.setProperty(QStringLiteral("ctrl"), input.modifiers().testFlag(Qt::ControlModifier));
        state.setProperty(QStringLiteral("shift"), input.modifiers().testFlag(Qt::ShiftModifier));
        const auto& key = event->logical;
        return callback.call({key.phase,key.key,key.plain,key.keypad,key.repeat,eligible,
                              input.type() == QEvent::KeyPress ? scope.cursorToken() : QString(), engine.newObject(),
                              event->layoutBracket,state});
    };
    const auto index = score->undoStack()->currentIndex();
    for (int dots=1; dots<=3; ++dots) {
        Scope scope(resolve);
        const auto mods = dots == 2 ? Qt::NoModifier : Qt::KeypadModifier;
        const auto before = dispatch(QKeyEvent(QEvent::ShortcutOverride, Qt::Key_Period, mods, "."), scope);
        ASSERT_TRUE(before.isBool() && before.toBool());
        EXPECT_EQ(index+dots-1, score->undoStack()->currentIndex());
        const auto value = dispatch(QKeyEvent(QEvent::KeyPress, Qt::Key_Period, mods, "."), scope);
        const auto edit = reprise::parseScopedEntryRetiming(value);
        ASSERT_TRUE(edit && edit->consumesRests && edit->dots == dots);
        ASSERT_EQ(EntryResult::Applied, scope.lengthenEntryOverRests(edit->token, edit->numerator, edit->denominator, edit->dots));
        EXPECT_EQ(dots, chord->durationType().dots());
        EXPECT_EQ((Fraction(1,4) * Fraction((1 << (dots+1)) - 1, 1 << dots)), chord->ticks());
        EXPECT_EQ(index+dots, score->undoStack()->currentIndex());
        EXPECT_EQ(note, chord->upNote());
    }
    Scope limit(resolve);
    const auto fourth = dispatch(QKeyEvent(QEvent::KeyPress, Qt::Key_Period, Qt::KeypadModifier, "."), limit);
    EXPECT_TRUE(fourth.isBool() && fourth.toBool());
    const auto inactive = dispatch(QKeyEvent(QEvent::KeyPress, Qt::Key_Period, Qt::KeypadModifier, "."), limit, false);
    EXPECT_TRUE(inactive.isBool() && !inactive.toBool());
    EXPECT_EQ(EntryResult::Invalid, limit.lengthenEntryOverRests(limit.cursorToken(), 1, 4, 4));
    EXPECT_EQ(index+3, score->undoStack()->currentIndex());
    Scope originalValue(resolve);
    ASSERT_EQ(EntryResult::Applied, originalValue.shortenEntry(originalValue.cursorToken(), 1, 4, 0));
    EXPECT_EQ(0, chord->durationType().dots());
    for(int dots=3;dots>=0;--dots) {
        undo->undo(nullptr);
        EXPECT_EQ(dots, chord->durationType().dots());
    }
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    EXPECT_EQ(note, chord->upNote());
}
TEST_F(LeasedRhythmicEntry, RetimeSelectedPriorEntryKeepsActualInputCursorAndLaterNote)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    ASSERT_TRUE(slot() && slot()->isRest());
    auto& cursor = score->inputState();
    cursor.setSegment(toRest(slot())->segment());
    cursor.setTrack(0);
    cursor.setNoteEntryMode(true);
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target {score.get(), cursor.tick(), cursor.track(), score->undoStack()->editRevision(), undo, cursor.cursorRevision()};
    };
    for (const int pitch : {60, 64}) {
        Scope add(resolve);
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(),
            {Scope::EntryKind::SingleNote, 1, 4, 0, {{pitch, 75}}, Scope::CursorMove::ToEnd}));
    }
    ASSERT_TRUE(slot() && slot()->isChord());
    auto* first = toChord(slot());
    auto* after = first->segment()->next(SegmentType::ChordRest);
    ASSERT_TRUE(after && after->element(0) && after->element(0)->isChord());
    auto* following = toChord(after->element(0));
    score->select(first->upNote(), SelectType::SINGLE, 0);
    cursor.setSegment(after);
    cursor.setLastSegment(first->segment());
    const auto index = score->undoStack()->currentIndex();
    ASSERT_EQ(EntryResult::Applied, reprise::retimeExplicitEntry(*first, *undo, TDuration(Fraction(1, 8))));
    EXPECT_EQ(Fraction(1, 8), first->ticks());
    EXPECT_EQ(Fraction(1, 4), following->tick());
    EXPECT_EQ(64, following->upNote()->pitch());
    EXPECT_EQ(after, cursor.segment());
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());

    auto* padding = first->segment()->next(SegmentType::ChordRest);
    ASSERT_TRUE(padding && padding->element(0) && padding->element(0)->isRest());
    cursor.setSegment(padding);
    EXPECT_EQ(EntryResult::Unsupported, reprise::retimeExplicitEntry(*first, *undo, TDuration(Fraction(1, 4))));
    EXPECT_EQ(padding, cursor.segment());
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    cursor.setSegment(after);
    undo->undo(nullptr);
    EXPECT_EQ(Fraction(1, 4), first->ticks());
    EXPECT_EQ(following, after->element(0));
    EXPECT_EQ(index, score->undoStack()->currentIndex());
}

TEST_F(LeasedRhythmicEntry, RetimePointerChordPreservesAllPitchesAndLaterEntry)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    ASSERT_TRUE(slot() && slot()->isRest());
    auto& cursor = score->inputState();
    cursor.setSegment(toRest(slot())->segment());
    cursor.setTrack(0);
    cursor.setNoteEntryMode(true);
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target {score.get(), cursor.tick(), cursor.track(), score->undoStack()->editRevision(), undo, cursor.cursorRevision()};
    };
    {
        Scope add(resolve);
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(),
            {Scope::EntryKind::Chord, 1, 4, 0, {{62, 70}, {65, 80}}, Scope::CursorMove::ToEnd}));
    }
    {
        Scope add(resolve);
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(),
            {Scope::EntryKind::SingleNote, 1, 4, 0, {{64, 75}}, Scope::CursorMove::ToEnd}));
    }
    ASSERT_TRUE(slot() && slot()->isChord());
    auto* chord = toChord(slot());
    auto* next = chord->segment()->next(SegmentType::ChordRest);
    ASSERT_TRUE(next && next->element(0) && next->element(0)->isChord());
    auto* later = toChord(next->element(0));
    score->select(later->upNote(), SelectType::SINGLE, 0);
    cursor.setDuration(TDuration(Fraction(1, 8)));
    const auto oldIndex = score->undoStack()->currentIndex();
    EXPECT_EQ(EntryResult::Unsupported, reprise::retimeExplicitEntry(*chord, *undo, cursor.duration(), false));
    ASSERT_EQ(EntryResult::Applied, reprise::retimeExplicitEntry(*chord, *undo, cursor.duration(), false,
                                                               reprise::ExplicitEntryTarget::VerifiedPointer));
    EXPECT_EQ(Fraction(1, 8), chord->ticks());
    ASSERT_EQ(2u, chord->notes().size());
    EXPECT_EQ(62, chord->downNote()->pitch());
    EXPECT_EQ(65, chord->upNote()->pitch());
    EXPECT_EQ(Fraction(1, 4), later->tick());
    EXPECT_EQ(64, later->upNote()->pitch());
    auto* remainder = chord->segment()->next(SegmentType::ChordRest);
    ASSERT_TRUE(remainder && remainder->element(0));
    EXPECT_TRUE(remainder->element(0)->isRest());
    EXPECT_EQ(oldIndex + 1, score->undoStack()->currentIndex());
    undo->undo(nullptr);
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
    EXPECT_EQ(later, next->element(0));
    EXPECT_EQ(oldIndex, score->undoStack()->currentIndex());
}

TEST_F(LeasedRhythmicEntry, PointerShorteningReusesAnExistingOnsetWithoutChangingItsOtherVoice)
{
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ASSERT_EQ(EntryResult::Applied, apply({{62, 70}, {65, 80}}, TDuration(Fraction(1, 4))));
    ASSERT_TRUE(slot() && slot()->isChord());
    auto* chord = toChord(slot());
    auto* measure = chord->measure();
    const Fraction subdivision(1, 8);
    auto* existing = Factory::createSegment(measure, SegmentType::ChordRest, subdivision);
    auto* otherVoice = Factory::createRest(existing);
    otherVoice->setTrack(1);
    otherVoice->setDurationType(TDuration(Fraction(1, 8)));
    otherVoice->setTicks(Fraction(1, 8));
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    undo->transaction(muse::TranslatableString("undoableAction", "Fixture second voice"), [&](Transaction& tx) {
        tx.push(new AddElement(existing));
        tx.push(new AddElement(otherVoice));
    });

    ASSERT_EQ(existing, measure->findSegment(SegmentType::ChordRest, subdivision));
    ASSERT_EQ(otherVoice, existing->element(1));
    ASSERT_FALSE(existing->element(0));
    const auto index = score->undoStack()->currentIndex();
    const auto duration = TDuration(Fraction(1, 8));
    EXPECT_EQ(EntryResult::Unsupported, reprise::retimeExplicitEntry(*chord, *undo, duration, false));
    ASSERT_EQ(EntryResult::Applied, reprise::retimeExplicitEntry(*chord, *undo, duration, false,
                                                               reprise::ExplicitEntryTarget::VerifiedPointer));
    EXPECT_EQ(index + 1, score->undoStack()->currentIndex());
    EXPECT_EQ(existing, measure->findSegment(SegmentType::ChordRest, subdivision));
    EXPECT_EQ(otherVoice, existing->element(1));
    ASSERT_TRUE(existing->element(0) && existing->element(0)->isRest());
    EXPECT_EQ(Fraction(1, 8), chord->ticks());
    EXPECT_EQ(62, chord->downNote()->pitch());
    EXPECT_EQ(65, chord->upNote()->pitch());
    undo->undo(nullptr);
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    EXPECT_FALSE(existing->element(0));
    EXPECT_EQ(otherVoice, existing->element(1));
    EXPECT_EQ(Fraction(1, 4), chord->ticks());
}

TEST_F(LeasedRhythmicEntry, TimedRestShorteningPreservesNeighborsAndOneUndo)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ASSERT_EQ(EntryResult::Applied, apply({{60, 75}}, TDuration(Fraction(1, 4))));
    ASSERT_TRUE(slot() && slot()->isChord());
    auto* chord = toChord(slot());
    auto* restSegment = chord->measure()->findSegment(SegmentType::ChordRest, Fraction(1, 4));
    ASSERT_TRUE(restSegment && restSegment->element(0) && restSegment->element(0)->isRest());
    auto* rest = toRest(restSegment->element(0));
    ASSERT_EQ(Fraction(1, 4), rest->ticks());
    auto* nextBar = chord->measure()->nextMeasure()->first(SegmentType::ChordRest)->element(0);
    ASSERT_TRUE(nextBar && nextBar->isRest());

    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    score->select(rest, SelectType::SINGLE);
    input.setSegment(restSegment);
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const auto index = score->undoStack()->currentIndex();
    {
        Scope resize(resolve);
        ASSERT_EQ(EntryResult::Applied, resize.shortenEntry(resize.cursorToken(), 1, 8, 0));
    }
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    EXPECT_EQ(Fraction(1, 8), rest->ticks());
    EXPECT_EQ(Fraction(1, 4), input.tick());
    EXPECT_EQ(chord, slot());
    EXPECT_EQ(60, chord->upNote()->pitch());
    EXPECT_EQ(nextBar, chord->measure()->nextMeasure()->first(SegmentType::ChordRest)->element(0));
    undo->undo(nullptr);
    EXPECT_EQ(index, score->undoStack()->currentIndex());
    EXPECT_EQ(Fraction(1, 4), rest->ticks());
    EXPECT_EQ(rest, restSegment->element(0));

    input.setSegment(toChordRest(nextBar)->segment());
    score->select(nextBar, SelectType::SINGLE);
    Scope guard(resolve);
    EXPECT_EQ(EntryResult::Unsupported, guard.shortenEntry(guard.cursorToken(), 1, 8, 0));
    EXPECT_EQ(index, score->undoStack()->currentIndex());
}

TEST_F(LeasedRhythmicEntry, ScopedAppearanceActsOnCursorAndIsUndoable)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ASSERT_EQ(EntryResult::Applied, apply({{60, 75}, {64, 75}}, TDuration(Fraction(1, 4))));
    ASSERT_TRUE(slot() && slot()->isChord());
    auto* chord = toChord(slot());
    auto* later = chord->measure()->nextMeasure()->first(SegmentType::ChordRest)->element(0);
    ASSERT_TRUE(later && later->isRest());
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    input.setSegment(chord->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    score->select(later, SelectType::SINGLE);
    input.setSegment(chord->segment()); // Deliberately keep native selection elsewhere.
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const auto start = score->undoStack()->currentIndex();
    Scope hide(resolve);
    EXPECT_TRUE(hide.cursorAppearance().visible.value_or(false));
    EXPECT_EQ(EntryResult::Applied, hide.setCursorAppearance(hide.cursorToken(), {false, std::nullopt}));
    EXPECT_EQ(start + 1, score->undoStack()->currentIndex());
    for (auto* note : chord->notes()) EXPECT_FALSE(note->visible());
    EXPECT_TRUE(later->visible());
    EXPECT_EQ(chord->tick(), input.tick());
    undo->undo(nullptr);
    for (auto* note : chord->notes()) EXPECT_TRUE(note->visible());

    Scope stale(resolve);
    input.setSegment(toChordRest(later)->segment());
    EXPECT_EQ(EntryResult::Stale, stale.setCursorAppearance(stale.cursorToken(), {false, std::nullopt}));
    EXPECT_TRUE(later->visible());
    Scope rest(resolve);
    EXPECT_EQ(EntryResult::Unsupported, rest.setCursorAppearance(rest.cursorToken(), {std::nullopt, Scope::StemDirection::Up}));

    // The rhythmic lease resets only this rest's position, not the chord
    // selected elsewhere or any score content.
    auto* laterRest = toRest(later);
    const muse::PointF offset(0.0, 3.0);
    ASSERT_TRUE(laterRest->setProperty(Pid::OFFSET, offset));
    score->select(chord->notes().front(), SelectType::SINGLE);
    input.setSegment(laterRest->segment());
    const auto before = score->undoStack()->currentIndex();
    Scope reset(resolve);
    ASSERT_TRUE(reset.cursorAppearance().canResetRestOffset);
    EXPECT_EQ(EntryResult::Applied, reset.setCursorAppearance(reset.cursorToken(), {std::nullopt, std::nullopt, true}));
    EXPECT_TRUE(laterRest->offset().isNull());
    EXPECT_EQ(before + 1, score->undoStack()->currentIndex());
    EXPECT_EQ(laterRest->tick(), input.tick());
    Scope again(resolve);
    EXPECT_EQ(EntryResult::Unchanged, again.setCursorAppearance(again.cursorToken(), {std::nullopt, std::nullopt, true}));
    EXPECT_EQ(before + 1, score->undoStack()->currentIndex());
    undo->undo(nullptr);
    EXPECT_EQ(offset, laterRest->offset());
}

TEST_F(LeasedRhythmicEntry, ScopedNoteSpellingAndTieDoNotFollowTheSelection)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore
    {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{61, 75}}, CursorMove::ToEnd };
    for (int i = 0; i < 2; ++i) {
        Scope add(resolve);
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(), request));
    }
    auto* a = toChord(slot())->notes().front();
    auto* nextSegment = score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest);
    ASSERT_TRUE(nextSegment && nextSegment->element(0) && nextSegment->element(0)->isChord());
    auto* b = toChord(nextSegment->element(0))->notes().front();
    score->select(b, SelectType::SINGLE);
    input.setSegment(a->chord()->segment());
    const int spelling = a->tpc();
    Scope cycle(resolve);
    EXPECT_TRUE(cycle.cursorAppearance().canCycleNoteSpelling);
    ASSERT_EQ(EntryResult::Applied, cycle.cycleCursorNoteSpelling(cycle.cursorToken(), false));
    EXPECT_EQ(61, a->pitch());
    EXPECT_NE(spelling, a->tpc());
    EXPECT_EQ(spelling, b->tpc());
    undo->undo(nullptr);
    EXPECT_EQ(spelling, a->tpc());

    const auto aDuration = a->chord()->ticks();
    const auto bDuration = b->chord()->ticks();
    for (auto* anchor : {a, b}) {
        auto* other = anchor == a ? b : a;
        input.setSegment(anchor->chord()->segment());
        const int pitchStep = absStep(anchor->line(), anchor->staff()->clef(anchor->tick())) - absStep(60);
        const auto beforeSpelling = score->undoStack()->currentIndex();
        Scope offset(resolve);
        EXPECT_EQ(EntryResult::Unsupported, offset.cycleAlignedCursorNoteSpelling(offset.cursorToken(), pitchStep + 1));
        EXPECT_EQ(beforeSpelling, score->undoStack()->currentIndex());
        EXPECT_EQ(spelling, anchor->tpc());
        EXPECT_EQ(spelling, other->tpc());

        Scope aligned(resolve);
        const auto token = aligned.cursorToken();
        ASSERT_EQ(EntryResult::Applied, aligned.cycleAlignedCursorNoteSpelling(token, pitchStep));
        EXPECT_EQ(EntryResult::Stale, aligned.cycleAlignedCursorNoteSpelling(token, pitchStep));
        EXPECT_NE(spelling, anchor->tpc());
        EXPECT_EQ(spelling, other->tpc());
        EXPECT_EQ(61, a->pitch());
        EXPECT_EQ(61, b->pitch());
        EXPECT_EQ(aDuration, a->chord()->ticks());
        EXPECT_EQ(bDuration, b->chord()->ticks());
        EXPECT_EQ(anchor->tick(), input.tick());
        EXPECT_EQ(beforeSpelling + 1, score->undoStack()->currentIndex());
        undo->undo(nullptr);
        EXPECT_EQ(spelling, a->tpc());
        EXPECT_EQ(spelling, b->tpc());
    }

    input.setSegment(a->chord()->segment());
    const auto index = score->undoStack()->currentIndex();
    Scope tie(resolve);
    EXPECT_EQ(std::optional<bool>(false), tie.cursorAppearance().noteTiedForward);
    ASSERT_EQ(EntryResult::Applied, tie.setNextCursorNoteTie(tie.cursorToken(), true));
    EXPECT_EQ(index+1, score->undoStack()->currentIndex());
    EXPECT_NE(nullptr, a->tieFor());
    EXPECT_EQ(a->tieFor(), b->tieBack());
    EXPECT_FALSE(b->tieFor());
    EXPECT_EQ(a->tick(), input.tick());
    Scope untie(resolve);
    EXPECT_EQ(std::optional<bool>(true), untie.cursorAppearance().noteTiedForward);
    ASSERT_EQ(EntryResult::Applied, untie.setNextCursorNoteTie(untie.cursorToken(), false));
    EXPECT_FALSE(a->tieFor());
    undo->undo(nullptr);
    EXPECT_NE(nullptr, a->tieFor());
}

TEST_F(LeasedRhythmicEntry, StaffNavigationKeepsMeasureVoiceDurationAndUndo)
{
    using Scope = reprise::RhythmicInputScope;
    using Direction = Scope::StaffDirection;
    std::unique_ptr<MasterScore> piano(ScoreRW::readScore(u"all_elements_data/goldberg.mscx"));
    ASSERT_TRUE(piano && piano->firstMeasure());
    ASSERT_EQ(2u, piano->nstaves());
    auto* measure = piano->firstMeasure();
    auto* start = measure->first(SegmentType::ChordRest);
    ASSERT_TRUE(start && start->element(0) && start->element(VOICES));
    ASSERT_TRUE(measure->visible(0) && measure->visible(1));
    auto& input = piano->inputState();
    const auto before = piano->undoStack()->currentIndex();
    input.setSegment(start);
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setDuration(TDuration(Fraction(1, 8)));
    const auto resolve = [&]() {
        return Target {piano.get(), input.tick(), input.track(), piano->undoStack()->editRevision(), {}, input.cursorRevision()};
    };
    for (const auto method : {NoteEntryMethod::BY_NOTE_NAME, NoteEntryMethod::BY_DURATION}) {
        input.setNoteEntryMethod(method);
        Scope top(resolve, method);
        const auto token = top.cursorToken();
        ASSERT_FALSE(token.isEmpty());
        EXPECT_EQ(EntryResult::Unchanged, top.moveStaff(token, Direction::Up));
        EXPECT_EQ(EntryResult::Stale, top.moveStaff(token, Direction::Down));

        Scope down(resolve, method);
        ASSERT_EQ(EntryResult::Applied, down.moveStaff(down.cursorToken(), Direction::Down));
        EXPECT_EQ(start, input.segment());
        EXPECT_EQ(track_idx_t(VOICES), input.track());
        EXPECT_EQ(Fraction(1, 8), input.duration().fraction());

        Scope bottom(resolve, method);
        EXPECT_EQ(EntryResult::Unchanged, bottom.moveStaff(bottom.cursorToken(), Direction::Down));
        Scope up(resolve, method);
        ASSERT_EQ(EntryResult::Applied, up.moveStaff(up.cursorToken(), Direction::Up));
        EXPECT_EQ(start, input.segment());
        EXPECT_EQ(track_idx_t(0), input.track());
        EXPECT_TRUE(input.noteEntryMode());
        EXPECT_EQ(before, piano->undoStack()->currentIndex());
    }
}

TEST_F(LeasedRhythmicEntry, NativeGapRetimeDotsTheSelectedEntryAndShortensTheFollowingNote)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    for (const int pitch : {60, 64}) {
        Scope add(resolve);
        const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{pitch, 75}}, CursorMove::ToEnd };
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(), request));
    }
    auto* a = toChord(slot());
    auto* next = score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest);
    ASSERT_TRUE(next && next->element(0) && next->element(0)->isChord());
    score->select(a->notes().front(), SelectType::SINGLE);
    input.setSegment(next); // After note entry, the cursor can already be on the next entry.
    input.setLastSegment(a->segment());
    auto duration = a->durationType();
    duration.setDots(1);
    const auto before = score->undoStack()->currentIndex();
    ASSERT_EQ(EntryResult::Applied, reprise::retimeSelectedEntryWithNativeGap(*a, *undo, duration));
    EXPECT_EQ(Fraction(3, 8), a->ticks());
    EXPECT_EQ(60, a->notes().front()->pitch());
    auto* remaining = score->tick2segment(Fraction(3, 8), false, SegmentType::ChordRest);
    ASSERT_TRUE(remaining && remaining->element(0) && remaining->element(0)->isChord());
    EXPECT_EQ(Fraction(1, 8), toChord(remaining->element(0))->ticks());
    EXPECT_EQ(64, toChord(remaining->element(0))->notes().front()->pitch());
    EXPECT_EQ(before + 1, score->undoStack()->currentIndex());
    undo->undo(nullptr);
    EXPECT_EQ(Fraction(1, 4), toChord(slot())->ticks());
    auto* restored = score->tick2segment(Fraction(1, 4), false, SegmentType::ChordRest);
    ASSERT_TRUE(restored && restored->element(0) && restored->element(0)->isChord());
    EXPECT_EQ(Fraction(1, 4), toChord(restored->element(0))->ticks());
}

TEST_F(LeasedRhythmicEntry, NativeGapRetimeTargetsClickedChordAndShortensOrOverwritesFollowingNotes)
{
    using Scope = reprise::RhythmicInputScope;
    class ScoreSource final : public mu::notation::IGetScore {
    public:
        Score* score() const override { return current; }
        muse::async::Notification scoreInited() const override { return {}; }
        Score* current = nullptr;
    };
    ScoreSource source;
    source.current = score.get();
    auto undo = std::make_shared<mu::notation::NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
    auto& input = score->inputState();
    ASSERT_TRUE(slot() && slot()->isRest());
    input.setSegment(toChordRest(slot())->segment());
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    const auto resolve = [&]() {
        return Target { score.get(), input.tick(), input.track(), score->undoStack()->editRevision(), undo, input.cursorRevision() };
    };
    {
        Scope add(resolve);
        const Scope::Request request { Scope::EntryKind::Chord, 1, 4, 0, {{60, 75}, {67, 75}}, CursorMove::ToEnd };
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(), request));
    }
    for (const int pitch : {64, 65}) {
        Scope add(resolve);
        const Scope::Request request { Scope::EntryKind::SingleNote, 1, 4, 0, {{pitch, 75}}, CursorMove::ToEnd };
        ASSERT_EQ(EntryResult::Applied, add.requestEntry(add.cursorToken(), request));
    }

    auto* chord = toChord(slot());
    const auto at = [&](Fraction tick) -> ChordRest* {
        auto* segment = score->tick2segment(tick, false, SegmentType::ChordRest);
        return segment && segment->element(0) ? toChordRest(segment->element(0)) : nullptr;
    };
    auto* following = at({1, 4});
    auto* untouched = at({1, 2});
    ASSERT_TRUE(following && following->isChord() && untouched && untouched->isChord());
    const auto before = score->undoStack()->currentIndex();
    for (const auto& value : { Fraction(1, 8), Fraction(3, 8), Fraction(1, 2) }) {
        score->select(toChord(following)->upNote(), SelectType::SINGLE);
        input.setSegment(following->segment());
        ASSERT_EQ(EntryResult::Applied, reprise::retimePointerNoteWithNativeGap(*chord->upNote(), *undo, TDuration(value)));
        EXPECT_EQ(value, chord->ticks());
        ASSERT_EQ(2u, chord->notes().size());
        EXPECT_EQ(60, chord->downNote()->pitch());
        EXPECT_EQ(67, chord->upNote()->pitch());
        EXPECT_EQ(untouched, at({1, 2}));
        if (value == Fraction(1, 8)) {
            ASSERT_TRUE(at({1, 8}) && at({1, 8})->isRest());
            EXPECT_EQ(following, at({1, 4}));
        } else {
            EXPECT_EQ(nullptr, at({1, 4}));
            if (value == Fraction(3, 8)) {
                auto* tail = at({3, 8});
                ASSERT_TRUE(tail && tail->isChord());
                EXPECT_EQ(Fraction(1, 8), tail->ticks());
                EXPECT_EQ(64, toChord(tail)->upNote()->pitch());
            }
        }
        EXPECT_EQ(before + 1, score->undoStack()->currentIndex());
        undo->undo(nullptr);
        EXPECT_EQ(before, score->undoStack()->currentIndex());
        EXPECT_EQ(Fraction(1, 4), chord->ticks());
        following = at({1, 4});
        ASSERT_TRUE(following && following->isChord());
        EXPECT_EQ(Fraction(1, 4), following->ticks());
        EXPECT_EQ(64, toChord(following)->upNote()->pitch());
    }
}
