// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>

#include "engraving/dom/chord.h"
#include "engraving/dom/input.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/editing/editclef.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/expression.h"
#include "engraving/dom/tempotext.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/dom/key.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/rest.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/timesig.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/internal/notationundostack.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationselectionrangemock.h"
#include "project/tests/mocks/projectsessionmock.h"
#include "staffnotationedits.h"
#include "durationreflow.h"
#include "boundedstaffcopy.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/tie.h"
#include "boundedkeyedit.h"
#include "typedtempo.h"
#include "engraving/dom/factory.h"
#include "repeatendingedits.h"
#include "engraving/dom/volta.h"
#include "engraving/dom/spannermap.h"
#include "engraving/dom/repeatlist.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/marker.h"
#include "repeatnavigation.h"

using namespace mu::engraving;
using namespace mu::notation;
using ::testing::NiceMock;
using ::testing::Return;

namespace reprise {
namespace {
class ScoreSource final : public IGetScore
{
public:
    Score* score() const override { return value; }
    muse::async::Notification scoreInited() const override { return {}; }
    Score* value = nullptr;
};

class StaffNotationEditsTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        score.reset(ScoreRW::readScore(muse::String(u"slur_data/addSlurs.mscx")));
        ASSERT_TRUE(score);
        auto* chord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(0));
        ASSERT_TRUE(chord);
        auto* note = chord->upNote();
        ASSERT_TRUE(note);
        source.value = score.get();
        undo = std::make_shared<NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
        ON_CALL(*project, currentNotation()).WillByDefault(Return(notation));
        ON_CALL(*notation, interaction()).WillByDefault(Return(interaction));
        ON_CALL(*notation, elements()).WillByDefault(Return(elements));
        ON_CALL(*notation, undoStack()).WillByDefault(Return(undo));
        ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
        ON_CALL(*selection, element()).WillByDefault(Return(note));
        ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    }

    std::unique_ptr<MasterScore> score;
    ScoreSource source;
    std::shared_ptr<NotationUndoStack> undo;
    std::shared_ptr<NiceMock<mu::project::ProjectSessionMock> > project =
        std::make_shared<NiceMock<mu::project::ProjectSessionMock> >();
    std::shared_ptr<NiceMock<NotationMock> > notation = std::make_shared<NiceMock<NotationMock> >();
    std::shared_ptr<NiceMock<NotationElementsMock> > elements = std::make_shared<NiceMock<NotationElementsMock> >();
    std::shared_ptr<NiceMock<NotationInteractionMock> > interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
    std::shared_ptr<NiceMock<NotationSelectionMock> > selection = std::make_shared<NiceMock<NotationSelectionMock> >();
};

TEST_F(StaffNotationEditsTests, FilteredPassageCopiesMatchingMarksInOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b);
    auto* start = a->first(SegmentType::ChordRest);
    auto* end = b->first(SegmentType::ChordRest);
    ASSERT_TRUE(start && end && start->element(0) && start->element(0)->isChord()
                && end->element(0) && end->element(0)->isChord());
    auto* from = toChord(start->element(0));
    auto* dest = toChord(end->element(0));
    const auto duration = dest->ticks();
    const auto pitch = dest->upNote()->pitch();
    const auto marks = dest->articulations().size();
    const CopyArea src{a->tick(), a->ticks(), 0, 1};
    const CopyArea dst{b->tick(), b->ticks(), 0, 1};
    ASSERT_TRUE(measureBoundariesMatch(*score, src, dst));
    EXPECT_FALSE(measureBoundariesMatch(*score, src, src));
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture markings"));
    auto* mark = Factory::createArticulation(score->dummy());
    mark->setSymId(SymId::articStaccatoAbove);
    mark->setOwnershipParent(from);
    mark->setTrack(from->track());
    score->undoAddElement(mark);
    auto* dynamic = Factory::createDynamic(score->dummy());
    dynamic->setOwnershipParent(start);
    dynamic->setTrack(from->track());
    dynamic->setDynamicType(DynamicType::F);
    score->undoAddElement(dynamic);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();

    EXPECT_EQ(copyAreaMarkings(*score, *undo, src, src, true, true), 0u);
    EXPECT_EQ(copyAreaMarkings(*score, *undo, src, dst, false, false), 0u);
    ASSERT_EQ(copyAreaMarkings(*score, *undo, src, dst, true, true), 2u);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    EXPECT_EQ(dest->articulations().size(), marks + 1);
    EXPECT_EQ(dest->ticks(), duration);
    EXPECT_EQ(dest->upNote()->pitch(), pitch);
    EXPECT_EQ(copyAreaMarkings(*score, *undo, src, dst, true, true), 0u);
    undo->undo(nullptr);
    EXPECT_EQ(dest->articulations().size(), marks);
    EXPECT_FALSE(end->findAnnotation(ElementType::DYNAMIC, dest->track(), dest->track()));
}

TEST_F(StaffNotationEditsTests, DurationReflowPreviewIsReadOnlyAndSplitIsOneUndo)
{
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* second = first->nextMeasure();
    const auto position = first->tick() + Fraction(3, 4);

    const auto* slot = first->findSegment(SegmentType::ChordRest, position);
    auto* item = slot ? slot->element(0) : nullptr;
    ASSERT_TRUE(item && item->isChord());
    auto* original = toChord(item);
    const auto revision = undo->currentStateIndex();
    EXPECT_TRUE(durationReflowPreview(original, 1, 3, 0).isEmpty());
    EXPECT_TRUE(durationReflowPreview(original, 1, 4, 0).isEmpty());
    const auto preview = durationReflowPreview(original, 1, 2, 0);
    ASSERT_EQ(preview.value("measures").toInt(), 2);
    EXPECT_EQ(preview.value("split").toInt(), 1);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_FALSE(original->upNote()->tieFor());
    EXPECT_EQ(applyDurationReflow(notation, original, 1, 2, 0), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(original->upNote()->tieFor() && original->upNote()->tieFor()->endNote());
    EXPECT_EQ(original->upNote()->tieFor()->endNote()->tick(), second->tick());

    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(original->ticks(), Fraction(1, 4));
    EXPECT_FALSE(original->upNote()->tieFor());
    ASSERT_TRUE(second->first(SegmentType::ChordRest)->element(0));
    EXPECT_TRUE(toChordRest(second->first(SegmentType::ChordRest)->element(0))->isFullMeasureRest());
}

TEST_F(StaffNotationEditsTests, InsertBeforeShiftPreservesTheExistingNoteAndIsOneUndo)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* second = first->nextMeasure();
    const auto tick = first->tick() + Fraction(3, 4);
    auto* precedingSegment = first->findSegment(SegmentType::ChordRest, first->tick());
    ASSERT_TRUE(precedingSegment && precedingSegment->element(0));
    auto* preceding = precedingSegment->element(0);
    auto* origin = first->findSegment(SegmentType::ChordRest, tick);
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isChord());
    auto* original = toChord(origin->element(0));
    auto* originalNote = original->upNote();
    const auto originalPitch = originalNote->pitch();
    auto* secondStart = second->findSegment(SegmentType::ChordRest, second->tick());
    ASSERT_TRUE(secondStart && secondStart->element(0) && secondStart->element(0)->isRest());
    auto* originalRest = secondStart->element(0);
    auto& input = score->inputState();
    input.setTrack(0);
    input.setNoteEntryMode(true);
    input.setSegment(origin);
    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    const auto revision = undo->currentStateIndex();
    const std::vector<Pitch> notes{{67, 82}};
    const auto expected = capture();
    const auto preview = previewRhythmicInsertBefore(expected, capture, 4, 0, notes);
    ASSERT_EQ(preview.value("measures").toInt(), 2);
    EXPECT_EQ(preview.value("moved").toInt(), 1);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(secondStart->element(0), originalRest);
    EXPECT_TRUE(previewRhythmicInsertBefore(expected, capture, 1, 0, notes).isEmpty());

    input.setSegment(secondStart);
    input.setSegment(origin);
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 4, 0, notes), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);

    const auto fresh = capture();
    EXPECT_EQ(applyRhythmicInsertBefore(fresh, capture, 4, 0, {{67, 82}, {67, 85}}), EntryResult::Invalid);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    int reads = 0;
    const auto revokesWhilePreparing = [&]() -> Target { return reads++ == 0 ? fresh : Target{}; };
    EXPECT_EQ(applyRhythmicInsertBefore(fresh, revokesWhilePreparing, 4, 0, notes), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(origin->element(0), original);
    ASSERT_EQ(applyRhythmicInsertBefore(fresh, capture, 4, 0, notes), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(origin->element(0) && origin->element(0)->isChord());
    EXPECT_EQ(toChord(origin->element(0))->upNote()->pitch(), 67);
    EXPECT_EQ(toChord(origin->element(0))->ticks(), Fraction(1, 4));
    EXPECT_EQ(secondStart->element(0), original);
    EXPECT_EQ(original->upNote(), originalNote);
    EXPECT_EQ(originalNote->pitch(), originalPitch);
    EXPECT_EQ(original->ticks(), Fraction(1, 4));
    EXPECT_EQ(first->first(SegmentType::ChordRest)->element(0), preceding);
    EXPECT_EQ(score->inputState().tick(), second->tick());
    EXPECT_EQ(first->ticks(), Fraction(1, 1));
    EXPECT_EQ(second->ticks(), Fraction(1, 1));
    const auto* inserted = origin->element(0);
    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(secondStart->element(0), originalRest);
    undo->undoRedoToIndex(revision + 1, &ed);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(secondStart->element(0), original);

    score->inputState().setNoteEntryMode(true);
    score->inputState().setTrack(0);
    score->inputState().setSegment(origin);
    const auto occupied = capture();
    EXPECT_TRUE(previewRhythmicInsertBefore(occupied, capture, 4, 0, notes).isEmpty());
    EXPECT_EQ(applyRhythmicInsertBefore(occupied, capture, 4, 0, notes), EntryResult::Unsupported);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(secondStart->element(0), original);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
}

TEST_F(StaffNotationEditsTests, InsertBeforeCascadesThroughOccupiedMeasureOnlyWithTerminalRest)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && first->nextMeasure()->nextMeasure());
    auto* second = first->nextMeasure();
    auto* third = second->nextMeasure();
    auto* origin = first->findSegment(SegmentType::ChordRest, first->tick() + Fraction(3, 4));
    auto* secondStart = second->findSegment(SegmentType::ChordRest, second->tick());
    auto* thirdStart = third->findSegment(SegmentType::ChordRest, third->tick());
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isChord());
    ASSERT_TRUE(secondStart && secondStart->element(0) && secondStart->element(0)->isRest());
    ASSERT_TRUE(thirdStart && thirdStart->element(0) && thirdStart->element(0)->isRest());
    auto* original = toChord(origin->element(0));
    auto* finalRest = thirdStart->element(0);
    score->inputState().setTrack(0);
    score->inputState().setNoteEntryMode(true);
    score->inputState().setSegment(secondStart);

    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    ASSERT_EQ(replacePlainRest(capture(), capture, TDuration(Fraction(1, 1)), {{71, 0}}), EntryResult::Applied);
    ASSERT_TRUE(secondStart->element(0) && secondStart->element(0)->isChord());
    auto* steady = toChord(secondStart->element(0));
    score->inputState().setSegment(origin);

    const auto cascade = RhythmicInsertSpill::ThroughOccupiedMeasures;
    finalRest->setVisible(false);
    EXPECT_TRUE(previewRhythmicInsertBefore(capture(), capture, 2, 0, {{67, 82}}, cascade).isEmpty());
    finalRest->setVisible(true);
    const auto expected = capture();
    const auto revision = undo->currentStateIndex();
    const std::vector<Pitch> notes{{67, 82}};
    EXPECT_TRUE(previewRhythmicInsertBefore(expected, capture, 4, 0, notes).isEmpty());
    const auto preview = previewRhythmicInsertBefore(expected, capture, 2, 0, notes, cascade);
    ASSERT_EQ(preview.value("measures").toInt(), 3);
    EXPECT_EQ(preview.value("moved").toInt(), 2);
    EXPECT_EQ(preview.value("split").toInt(), 2);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(secondStart->element(0), steady);
    EXPECT_EQ(thirdStart->element(0), finalRest);

    score->inputState().setSegment(secondStart);
    score->inputState().setSegment(origin);
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 2, 0, notes, cascade), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    ASSERT_EQ(applyRhythmicInsertBefore(capture(), capture, 2, 0, notes, cascade), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    auto* inserted = toChord(origin->element(0));
    EXPECT_EQ(inserted->upNote()->pitch(), 67);
    EXPECT_EQ(inserted->ticks(), Fraction(1, 4));
    ASSERT_TRUE(inserted->upNote()->tieFor() && inserted->upNote()->tieFor()->endNote());
    EXPECT_EQ(inserted->upNote()->tieFor()->endNote()->tick(), second->tick());
    EXPECT_EQ(original->tick(), second->tick() + Fraction(1, 4));
    EXPECT_EQ(original->ticks(), Fraction(1, 4));
    EXPECT_EQ(steady->tick(), second->tick() + Fraction(1, 2));
    EXPECT_EQ(steady->ticks(), Fraction(1, 2));
    ASSERT_TRUE(steady->upNote()->tieFor() && steady->upNote()->tieFor()->endNote());
    EXPECT_EQ(steady->upNote()->tieFor()->endNote()->tick(), third->tick());
    EXPECT_EQ(third->ticks(), Fraction(1, 1));

    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(secondStart->element(0), steady);
    EXPECT_EQ(steady->ticks(), Fraction(1, 1));
    EXPECT_FALSE(steady->upNote()->tieFor());
    EXPECT_EQ(thirdStart->element(0), finalRest);
    undo->undoRedoToIndex(revision + 1, &ed);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(original->tick(), second->tick() + Fraction(1, 4));
}

TEST_F(StaffNotationEditsTests, InsertBeforeTruncatesOnlyTheConfirmedVoiceAtTheBarline)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* second = first->nextMeasure();
    auto* origin = first->findSegment(SegmentType::ChordRest, first->tick());
    auto* tail = first->findSegment(SegmentType::ChordRest, first->tick() + Fraction(3, 4));
    auto* next = second->findSegment(SegmentType::ChordRest, second->tick());
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isRest());
    ASSERT_TRUE(tail && tail->element(0) && tail->element(0)->isChord());
    ASSERT_TRUE(next && next->element(0) && next->element(0)->isRest());
    auto* originalRest = toRest(origin->element(0));
    auto* oldLast = toChord(tail->element(0));
    auto* nextRest = next->element(0);

    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture second voice"));
    auto* voiceTwo = Factory::createChord(origin);
    voiceTwo->setTrack(1);
    voiceTwo->setDurationType(TDuration(Fraction(1, 1)));
    voiceTwo->setTicks(Fraction(1, 1));
    auto* secondVoiceNote = Factory::createNote(voiceTwo);
    voiceTwo->add(secondVoiceNote);
    secondVoiceNote->setNval(NoteVal(76), first->tick());
    score->undoAddCR(voiceTwo, first, first->tick());
    undo->commitChanges();
    ASSERT_EQ(origin->element(1), voiceTwo);

    score->inputState().setTrack(0);
    score->inputState().setNoteEntryMode(true);
    score->inputState().setSegment(origin);
    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    const auto truncate = RhythmicInsertSpill::TruncateAtMeasureEnd;
    const auto expected = capture();
    const auto revision = undo->currentStateIndex();
    const std::vector<Pitch> notes{{67, 82}};
    oldLast->setVisible(false);
    EXPECT_TRUE(previewRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate).isEmpty());
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate), EntryResult::Unsupported);
    EXPECT_EQ(tail->element(0), oldLast);
    oldLast->setVisible(true);

    const auto preview = previewRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate);
    ASSERT_EQ(preview.value("measures").toInt(), 1);
    EXPECT_EQ(preview.value("moved").toInt(), 1);
    EXPECT_EQ(preview.value("removed").toInt(), 1);
    EXPECT_EQ(preview.value("shortened").toInt(), 1);
    EXPECT_EQ(preview.value("split").toInt(), 0);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(origin->element(0), originalRest);
    EXPECT_EQ(tail->element(0), oldLast);

    score->inputState().setSegment(tail);
    score->inputState().setSegment(origin);
    EXPECT_EQ(applyRhythmicInsertBefore(expected, capture, 2, 0, notes, truncate), EntryResult::Stale);
    EXPECT_EQ(undo->currentStateIndex(), revision);

    ASSERT_EQ(applyRhythmicInsertBefore(capture(), capture, 2, 0, notes, truncate), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(origin->element(0) && origin->element(0)->isChord());
    const auto* inserted = toChord(origin->element(0));
    EXPECT_EQ(inserted->upNote()->pitch(), 67);
    EXPECT_EQ(inserted->ticks(), Fraction(1, 2));
    EXPECT_EQ(originalRest->tick(), first->tick() + Fraction(1, 2));
    EXPECT_EQ(originalRest->ticks(), Fraction(1, 2));
    EXPECT_EQ(tail->element(0), nullptr);
    EXPECT_EQ(next->element(0), nextRest);
    EXPECT_EQ(origin->element(1), voiceTwo);
    EXPECT_EQ(voiceTwo->ticks(), Fraction(1, 1));
    EXPECT_EQ(voiceTwo->upNote(), secondVoiceNote);
    EXPECT_EQ(secondVoiceNote->pitch(), 76);
    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), originalRest);
    EXPECT_EQ(originalRest->ticks(), Fraction(3, 4));
    EXPECT_EQ(tail->element(0), oldLast);
    EXPECT_EQ(origin->element(1), voiceTwo);
    undo->undoRedoToIndex(revision + 1, &ed);
    EXPECT_EQ(origin->element(0), inserted);
    EXPECT_EQ(tail->element(0), nullptr);
}

TEST_F(StaffNotationEditsTests, InsertBeforeTruncationShortensTheNewNoteWithoutTyingIt)
{
    using namespace leasedinput;
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure());
    auto* origin = first->findSegment(SegmentType::ChordRest, first->tick() + Fraction(3, 4));
    auto* afterward = first->nextMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(origin && origin->element(0) && origin->element(0)->isChord());
    ASSERT_TRUE(afterward && afterward->element(0) && afterward->element(0)->isRest());
    auto* original = origin->element(0);
    auto* nextRest = afterward->element(0);
    score->inputState().setTrack(0);
    score->inputState().setNoteEntryMode(true);
    score->inputState().setSegment(origin);
    const auto capture = [&]() -> Target {
        const auto& live = score->inputState();
        return { score.get(), live.tick(), live.track(), score->undoStack()->editRevision(), undo, live.cursorRevision() };
    };
    const auto truncate = RhythmicInsertSpill::TruncateAtMeasureEnd;
    const std::vector<Pitch> notes{{67, 82}};
    const auto preview = previewRhythmicInsertBefore(capture(), capture, 2, 0, notes, truncate);
    ASSERT_EQ(preview.value("removed").toInt(), 1);
    EXPECT_EQ(preview.value("shortened").toInt(), 1);
    EXPECT_EQ(preview.value("moved").toInt(), 0);
    const auto revision = undo->currentStateIndex();
    ASSERT_EQ(applyRhythmicInsertBefore(capture(), capture, 2, 0, notes, truncate), EntryResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    ASSERT_TRUE(origin->element(0) && origin->element(0)->isChord());
    const auto* inserted = toChord(origin->element(0));
    EXPECT_EQ(inserted->ticks(), Fraction(1, 4));
    EXPECT_EQ(inserted->upNote()->pitch(), 67);
    EXPECT_FALSE(inserted->upNote()->tieFor());
    EXPECT_EQ(afterward->element(0), nextRest);
    EXPECT_EQ(score->inputState().segment(), origin);
    EditData ed;
    undo->undoRedoToIndex(revision, &ed);
    EXPECT_EQ(origin->element(0), original);
    EXPECT_EQ(afterward->element(0), nextRest);
}

TEST_F(StaffNotationEditsTests, FullScoreRangeTransposesClosestAndRestoresBoundaryInOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* after = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && after);
    const auto start = b->tick();
    const auto end = after->tick();
    const auto* staff = score->staff(0);
    ASSERT_EQ(staff->concertKey(start), Key::C);
    auto* startSegment = b->first(SegmentType::ChordRest);
    auto* endSegment = after->first(SegmentType::ChordRest);
    ASSERT_TRUE(startSegment && endSegment);
    ASSERT_TRUE(startSegment->element(0) && endSegment->element(0));
    ASSERT_TRUE(startSegment->element(0)->isChord() && endSegment->element(0)->isChord());
    const auto* inside = toChord(startSegment->element(0))->upNote();
    const auto* outside = toChord(endSegment->element(0))->upNote();
    ASSERT_TRUE(inside && outside);
    const auto originalPitch = inside->pitch();
    const auto outsidePitch = outside->pitch();

    score->selection().setRange(startSegment, endSegment, 0, score->nstaves());
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(score->nstaves()));

    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(editor.keyMeasureCount(), 2);
    ASSERT_TRUE(editor.canTransposeSelectedKey());
    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::FOURTH_VOICE, false);
    EXPECT_FALSE(editor.canTransposeSelectedKey());
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("transpose-unavailable"));
    score->selectionFilter().setFiltered(VoicesSelectionFilterTypes::FOURTH_VOICE, true);

    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("stale"));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("applied"));
    EXPECT_EQ(inside->pitch(), originalPitch + 2);
    EXPECT_EQ(outside->pitch(), outsidePitch);
    EXPECT_EQ(staff->concertKey(start), Key::D);
    EXPECT_EQ(staff->concertKey(end), Key::C);
    EXPECT_EQ(score->selection().tickStart(), start);
    EXPECT_EQ(score->selection().tickEnd(), end);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(inside->pitch(), originalPitch);
    EXPECT_EQ(outside->pitch(), outsidePitch);
    EXPECT_EQ(staff->concertKey(start), Key::C);
}

TEST_F(StaffNotationEditsTests, AnchoredKeyTransposesOnlyUntilNextKeyAndPreservesSelection)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && c->nextMeasure());
    auto* staff = score->staff(0);
    const auto pitchAt = [](Measure* measure) -> Note* {
        auto* segment = measure->first(SegmentType::ChordRest);
        auto* item = segment ? segment->element(0) : nullptr;
        return item && item->isChord() ? toChord(item)->upNote() : nullptr;
    };
    auto* before = pitchAt(a);
    auto* inside = pitchAt(b);
    auto* after = pitchAt(c);
    ASSERT_TRUE(before && inside && after && staff);
    KeySigEvent boundary;
    boundary.setConcertKey(Key::G);
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture explicit key change"));
    auto* transaction = score->transactionManager()->currentTransaction();
    ASSERT_TRUE(transaction);
    EditKeySig::undoChangeKeySig(*transaction, score.get(), staff, c->tick(), boundary);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();
    const auto unchanged = before->pitch();
    const auto original = inside->pitch();
    const auto outside = after->pitch();
    const auto lastKey = staff->concertKey(c->tick());
    ASSERT_EQ(lastKey, Key::G);
    score->select(inside, SelectType::SINGLE, 0);
    ON_CALL(*selection, element()).WillByDefault(Return(inside));

    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_TRUE(editor.canTransposeSelectedKey());
    EXPECT_EQ(editor.changeSelectedConcertKey(2, true), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    EXPECT_EQ(inside->pitch(), original + 2);
    EXPECT_EQ(before->pitch(), unchanged);
    EXPECT_EQ(after->pitch(), outside);
    EXPECT_EQ(staff->concertKey(c->tick()), lastKey);
    EXPECT_EQ(score->selection().element(), inside);
    undo->undo(nullptr);
    EXPECT_EQ(inside->pitch(), original);
    EXPECT_EQ(staff->concertKey(b->tick()), Key::C);
}

TEST_F(StaffNotationEditsTests, RangeKeySignatureWithoutTransposePreservesNotePitches)
{
    auto* start = score->firstMeasure();
    auto* last = start ? start->nextMeasure() : nullptr;
    auto* after = last ? last->nextMeasure() : nullptr;
    ASSERT_TRUE(start && last && after);
    const auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    const auto original = note->pitch();
    const auto before = score->staff(0)->keySigEvent(after->tick());
    EXPECT_EQ(changeBoundedConcertKey(*undo, *score, start->tick(), after->tick(), Key::G, false), KeyRangeResult::Applied);
    EXPECT_EQ(note->pitch(), original);
    EXPECT_EQ(score->staff(0)->concertKey(start->tick()), Key::G);
    EXPECT_EQ(score->staff(0)->keySigEvent(after->tick()), before);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(note->pitch(), original);
    EXPECT_EQ(score->staff(0)->concertKey(start->tick()), Key::C);
}

TEST_F(StaffNotationEditsTests, NativeCodaRequiresUniqueMarkersAndKeepsMeasureAnchors)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d && !d->nextMeasure());
    const auto at = [](const Measure& measure, ElementType type) -> const EngravingItem* {
        for (const auto* element : measure.el()) {
            if (element && element->type() == type) {
                return element;
            }
        }
        return nullptr;
    };
    EXPECT_EQ(classifyNavigationMark(*c, QStringLiteral("jump"), QStringLiteral("ds-coda")),
              NavigationPlacement::InvalidReferences);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(insertNavigationMark(*a, *undo, QStringLiteral("marker"), QStringLiteral("segno")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*b, *undo, QStringLiteral("marker"), QStringLiteral("codasym")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*d, *undo, QStringLiteral("marker"), QStringLiteral("codab")), NavigationPlacement::Available);
    const auto* segno = at(*a, ElementType::MARKER);
    const auto* toCoda = at(*b, ElementType::MARKER);
    const auto* coda = at(*d, ElementType::MARKER);
    ASSERT_TRUE(segno && toCoda && coda);
    EXPECT_EQ(toMarker(segno)->label(), muse::String(u"segno"));
    EXPECT_EQ(toMarker(toCoda)->label(), muse::String(u"coda"));
    EXPECT_EQ(toMarker(coda)->label(), muse::String(u"codab"));
    EXPECT_TRUE(toMarker(toCoda)->isRightMarker());
    EXPECT_FALSE(toMarker(coda)->isRightMarker());
    EXPECT_EQ(classifyNavigationMark(*a, QStringLiteral("marker"), QStringLiteral("coda")),
              NavigationPlacement::DuplicateLabel);
    EXPECT_EQ(undo->currentStateIndex(), 3u);
    ASSERT_EQ(insertNavigationMark(*c, *undo, QStringLiteral("jump"), QStringLiteral("ds-coda")), NavigationPlacement::Available);
    const auto* jump = at(*c, ElementType::JUMP);
    ASSERT_TRUE(jump);
    EXPECT_EQ(toJump(jump)->jumpType(), JumpType::DS_AL_CODA);
    EXPECT_EQ(toJump(jump)->jumpTo(), toMarker(segno)->label());
    EXPECT_EQ(toJump(jump)->playUntil(), toMarker(toCoda)->label());
    EXPECT_EQ(toJump(jump)->continueAt(), toMarker(coda)->label());
    EXPECT_EQ(classifyNavigationMark(*d, QStringLiteral("jump"), QStringLiteral("dc")),
              NavigationPlacement::OtherJump);
    EXPECT_EQ(undo->currentStateIndex(), 4u);

    // Independent stock repeat-engine assertion, not a visual/GUI test.
    score->setExpandRepeats(true);
    std::vector<int> played;
    for (const auto* repeat : score->repeatList()) {
        for (const auto* m = score->tick2measure(Fraction::fromTicks(repeat->tick)); m; m = m->nextMeasure()) {
            played.push_back(m->measureNumber() + 1);
            if (m->endTick().ticks() >= repeat->endTick()) {
                break;
            }
        }
    }
    EXPECT_EQ(played, (std::vector<int>{1, 2, 3, 1, 2, 4}));

    undo->undo(nullptr);
    EXPECT_FALSE(at(*c, ElementType::JUMP));
    EXPECT_EQ(at(*a, ElementType::MARKER), segno);
    EXPECT_EQ(at(*b, ElementType::MARKER), toCoda);
    EXPECT_EQ(at(*d, ElementType::MARKER), coda);
}

TEST_F(StaffNotationEditsTests, DoubleCodaUsesVariationAsPlayUntilAndRegularCodaAsContinuation)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* d = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && d && !d->nextMeasure());
    const QString marker = QStringLiteral("marker");
    const QString jump = QStringLiteral("jump");
    const QString preset = QStringLiteral("dss-dblcoda");
    EXPECT_EQ(classifyNavigationMark(*c, jump, preset), NavigationPlacement::InvalidReferences);
    ASSERT_EQ(insertNavigationMark(*a, *undo, marker, QStringLiteral("varsegno")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*d, *undo, marker, QStringLiteral("varcoda")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*b, *undo, marker, QStringLiteral("codab")), NavigationPlacement::Available);
    EXPECT_EQ(classifyNavigationMark(*c, jump, preset), NavigationPlacement::InvalidReferences);
    EXPECT_EQ(undo->currentStateIndex(), 3u);
    undo->undo(nullptr);
    undo->undo(nullptr);
    ASSERT_EQ(insertNavigationMark(*b, *undo, marker, QStringLiteral("varcoda")), NavigationPlacement::Available);
    ASSERT_EQ(insertNavigationMark(*d, *undo, marker, QStringLiteral("codab")), NavigationPlacement::Available);
    EXPECT_EQ(classifyNavigationMark(*a, marker, QStringLiteral("varcoda")), NavigationPlacement::DuplicateLabel);
    EXPECT_EQ(classifyNavigationMark(*c, jump, QStringLiteral("dc-dblcoda")), NavigationPlacement::Available);
    EXPECT_EQ(classifyNavigationMark(*c, jump, QStringLiteral("ds-dblcoda")), NavigationPlacement::InvalidReferences);
    EXPECT_EQ(classifyNavigationMark(*c, jump, QStringLiteral("dss-fine")), NavigationPlacement::InvalidReferences);
    ASSERT_EQ(insertNavigationMark(*c, *undo, jump, preset), NavigationPlacement::Available);
    EXPECT_EQ(undo->currentStateIndex(), 4u);
    score->setExpandRepeats(true);
    std::vector<int> played;
    for (const auto* repeat : score->repeatList()) {
        for (const auto* m = score->tick2measure(Fraction::fromTicks(repeat->tick)); m; m = m->nextMeasure()) {
            played.push_back(m->measureNumber() + 1);
            if (m->endTick().ticks() >= repeat->endTick()) {
                break;
            }
        }
    }
    EXPECT_EQ(played, (std::vector<int>{1, 2, 3, 1, 2, 4}));
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), 3u);
    EXPECT_EQ(classifyNavigationMark(*c, jump, preset), NavigationPlacement::Available);
}

TEST_F(StaffNotationEditsTests, LegacyCodaMarkerVariantsUseTheNativeLabelAndRejectDuplicateDestinations)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b);
    const QString marker = QStringLiteral("marker");
    for (const auto& id : {QStringLiteral("dacoda"), QStringLiteral("dadblcoda")}) {
        ASSERT_EQ(insertNavigationMark(*a, *undo, marker, id), NavigationPlacement::Available);
        EXPECT_EQ(classifyNavigationMark(*b, marker, QStringLiteral("coda")), NavigationPlacement::DuplicateLabel);
        EXPECT_EQ(undo->currentStateIndex(), 1u);
        undo->undo(nullptr);
        EXPECT_EQ(classifyNavigationMark(*b, marker, QStringLiteral("coda")), NavigationPlacement::Available);
    }
}

TEST_F(StaffNotationEditsTests, CompleteMeasureSpanAcceptsOneBarButRejectsPartialOrStaleSelection)
{
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first);
    const auto start = first->tick();
    const auto end = first->endTick();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits oldScope(project, StaffSelectionScope::MeasureInterval);
    EXPECT_FALSE(oldScope.available());
    StaffNotationEdits wholeBar(project, StaffSelectionScope::CompleteMeasureSpan);
    ASSERT_TRUE(wholeBar.available());
    EXPECT_EQ(wholeBar.meterMeasureCount(), 1);
    EXPECT_EQ(wholeBar.selectedVoltaPlacement(), QStringLiteral("available"));

    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    StaffNotationEdits partial(project, StaffSelectionScope::CompleteMeasureSpan);
    EXPECT_FALSE(partial.available());
    EXPECT_FALSE(wholeBar.insertSelectedVolta({ 3 }, true, QStringLiteral("3.")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);

    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ASSERT_TRUE(wholeBar.insertSelectedVolta({ 3 }, true, QStringLiteral("3.")));
    bool foundEnding = false;
    for (const auto& entry : score->spannerMap().map()) {
        if (entry.second && entry.second->isVolta()) {
            const auto* ending = toVolta(entry.second);
            EXPECT_EQ(ending->tick(), start);
            EXPECT_EQ(ending->tick2(), end);
            EXPECT_EQ(ending->endings(), (std::vector<int>{ 3 }));
            foundEnding = true;
        }
    }
    EXPECT_TRUE(foundEnding);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(wholeBar.insertSelectedVolta({ 2 }, true, QStringLiteral("2.")));
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}


TEST_F(StaffNotationEditsTests, InsertVoltaUsesExactWholeMeasureRangeAndNativeUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    const auto start = a->tick();
    const auto end = after->tick();
    const bool repeatStart = a->repeatStart();
    const bool repeatEnd = b->repeatEnd();
    const int repeatCount = b->repeatCount();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(editor.selectedVoltaPlacement(), QStringLiteral("available"));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1, 1 }, true, QStringLiteral("1.")));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1.5 }, true, QStringLiteral("1.")));
    EXPECT_FALSE(editor.insertSelectedVolta({ 100 }, true, QStringLiteral("100.")));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1 }, true, QStringLiteral("<b>1.</b>")));
    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    EXPECT_EQ(editor.selectedVoltaPlacement(), QStringLiteral("stale"));
    EXPECT_FALSE(editor.insertSelectedVolta({ 1 }, true, QStringLiteral("1.")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ON_CALL(*range, endTick()).WillByDefault(Return(end));

    ASSERT_TRUE(editor.insertSelectedVolta({ 1, 2 }, true, QStringLiteral("1., 2.")));
    const auto findVolta = [&]() -> const Volta* {
        for (const auto& entry : score->spannerMap().map()) {
            if (entry.second && entry.second->isVolta()) {
                return toVolta(entry.second);
            }
        }
        return nullptr;
    };
    const auto* ending = findVolta();
    ASSERT_TRUE(ending);
    EXPECT_EQ(ending->tick(), start);
    EXPECT_EQ(ending->tick2(), end);
    EXPECT_EQ(ending->endings(), (std::vector<int>{ 1, 2 }));
    EXPECT_EQ(ending->endHookType(), HookType::NONE);
    EXPECT_EQ(ending->text(), muse::String(u"1., 2."));
    EXPECT_EQ(a->repeatStart(), repeatStart);
    EXPECT_EQ(b->repeatEnd(), repeatEnd);
    EXPECT_EQ(b->repeatCount(), repeatCount);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    const StaffNotationEdits reopened(project, StaffSelectionScope::MeasureInterval);
    EXPECT_EQ(reopened.selectedVoltaPlacement(), QStringLiteral("overlap"));
    EXPECT_EQ(classifyVoltaPlacement(*after, *after), VoltaPlacement::Available);
    EXPECT_FALSE(insertVolta(*a, *b, *undo, { 3 }, EndingHook::Closed, muse::String(u"3.")));
    EXPECT_EQ(undo->currentStateIndex(), 1u);

    undo->undo(nullptr);
    EXPECT_FALSE(findVolta());
    ASSERT_TRUE(insertVolta(*a, *b, *undo, { 3 }, EndingHook::Closed, muse::String(u"3.")));
    ending = findVolta();
    ASSERT_TRUE(ending);
    EXPECT_EQ(ending->endHookType(), HookType::HOOK_90);
    EXPECT_EQ(ending->tick2(), end);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
}

TEST_F(StaffNotationEditsTests, SingleStaffClefRangeRestoresBothEdgesAndPreservesOtherStaff)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline01.mscx")));
    ASSERT_TRUE(score && score->nstaves() >= 2);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    auto* after = c ? c->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && after);
    const auto start = b->tick();
    const auto end = after->tick();
    auto* selectedStaff = score->staff(0);
    const auto* otherStaff = score->staff(1);
    const auto original = selectedStaff->clefType(start);
    const auto before = selectedStaff->clefType(a->tick());
    const auto following = selectedStaff->clefType(end);
    const auto other = otherStaff->clefType(start);
    ASSERT_EQ(original, ClefTypeList(ClefType::G));

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    StaffNotationEdits editor(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(editor.clefMeasureCount(), 2);

    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    EXPECT_EQ(editor.changeSelectedClef(QStringLiteral("F")), QStringLiteral("stale"));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    EXPECT_EQ(editor.changeSelectedClef(QStringLiteral("TAB")), QStringLiteral("unsupported"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(editor.changeSelectedClef(QStringLiteral("F")), QStringLiteral("applied"));
    EXPECT_EQ(selectedStaff->clefType(a->tick()), before);
    EXPECT_EQ(selectedStaff->clefType(start), ClefTypeList(ClefType::F));
    EXPECT_EQ(selectedStaff->clefType(c->tick()), ClefTypeList(ClefType::F));
    EXPECT_EQ(selectedStaff->clefType(end), following);
    EXPECT_EQ(otherStaff->clefType(start), other);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(selectedStaff->clefType(start), original);
    EXPECT_EQ(selectedStaff->clefType(end), following);

    undo->transaction(muse::TranslatableString("undoableAction", "Fixture boundary clef"), [&](Transaction& tx) {
        EditClef::undoChangeClef(tx, score.get(), selectedStaff, after, ClefType::C3);
    });
    ASSERT_EQ(selectedStaff->clefType(end), ClefTypeList(ClefType::C3));
    StaffNotationEdits explicitBoundary(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(explicitBoundary.changeSelectedClef(QStringLiteral("F")), QStringLiteral("applied"));
    EXPECT_EQ(selectedStaff->clefType(end), ClefTypeList(ClefType::C3));
    EXPECT_EQ(undo->currentStateIndex(), 2u);
    undo->undo(nullptr);
    EXPECT_EQ(selectedStaff->clefType(start), original);
    EXPECT_EQ(selectedStaff->clefType(end), ClefTypeList(ClefType::C3));
}

TEST_F(StaffNotationEditsTests, WholeMeasureRangeMeterRevalidatesAndUndoesOneNativeRewrite)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    const auto start = a->tick();
    const auto end = after->tick();
    const auto scoreEnd = score->endTick();
    const auto oldMeter = a->timesig();
    const auto following = after->timesig();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits generic(project);
    EXPECT_FALSE(generic.available()); // range capability is not added to old editors
    StaffNotationEdits edit(project, StaffSelectionScope::MeasureInterval);
    ASSERT_TRUE(edit.available());
    ASSERT_EQ(edit.meterMeasureCount(), 2);
    EXPECT_FALSE(edit.auditionSelectedOnset(false, 160));

    ON_CALL(*range, endTick()).WillByDefault(Return(end - Fraction(1, 8)));
    EXPECT_EQ(edit.meterMeasureCount(), 0);
    EXPECT_EQ(edit.changeSelectedMeter(2, 4), QStringLiteral("stale"));
    StaffNotationEdits partial(project, StaffSelectionScope::MeasureInterval);
    EXPECT_FALSE(partial.available());
    ON_CALL(*range, endTick()).WillByDefault(Return(end));

    EXPECT_EQ(edit.changeSelectedMeter(3, 4), QStringLiteral("incomplete"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(edit.changeSelectedMeter(2, 4), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_EQ(score->endTick(), scoreEnd);
    auto* changed = score->tick2measure(start);
    for (int i = 0; i < 4; ++i) {
        ASSERT_TRUE(changed);
        EXPECT_TRUE(changed->timesig().identical(Fraction(2, 4)));
        changed = changed->nextMeasure();
    }
    ASSERT_TRUE(changed);
    EXPECT_EQ(changed->tick(), end);
    EXPECT_EQ(changed->timesig(), following);

    undo->undo(nullptr);
    EXPECT_TRUE(score->tick2measure(start)->timesig().identical(oldMeter));
    EXPECT_EQ(score->tick2measure(end)->timesig(), following);
    EXPECT_EQ(score->endTick(), scoreEnd);
}

TEST_F(StaffNotationEditsTests, MeterAppearancePreservesBoundaryAndUndoesNativeGlyphChanges)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    const auto start = a->tick();
    const auto end = after->tick();
    const auto scoreEnd = score->endTick();
    auto* staff = score->staff(0);
    ASSERT_TRUE(staff->timeSig(start) && staff->timeSig(end));
    ASSERT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::NORMAL);
    ASSERT_TRUE(staff->timeSig(start)->sig().identical(Fraction(4, 4)));
    const auto originalFollowing = staff->timeSig(end)->timeSigType();

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(start));
    ON_CALL(*range, endTick()).WillByDefault(Return(end));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits common(project, StaffSelectionScope::MeasureInterval);
    EXPECT_EQ(common.changeSelectedMeterWithAppearance(3, 4, QStringLiteral("common")), QStringLiteral("invalid-signature"));
    EXPECT_EQ(common.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("unknown")), QStringLiteral("invalid-signature"));
    EXPECT_EQ(common.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("cut")), QStringLiteral("invalid-signature"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(common.changeSelectedMeterWithAppearance(4, 4, QStringLiteral("common")), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_TRUE(staff->timeSig(start) && staff->timeSig(end));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::FOUR_FOUR);
    EXPECT_EQ(staff->timeSig(end)->timeSigType(), originalFollowing);
    EXPECT_EQ(score->endTick(), scoreEnd);
    undo->undo(nullptr);
    ASSERT_TRUE(staff->timeSig(start));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::NORMAL);

    StaffNotationEdits cut(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(cut.changeSelectedMeterWithAppearance(2, 2, QStringLiteral("cut")), QStringLiteral("applied"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_TRUE(staff->timeSig(start) && staff->timeSig(end));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::ALLA_BREVE);
    EXPECT_TRUE(staff->timeSig(start)->sig().identical(Fraction(2, 2)));
    EXPECT_EQ(staff->timeSig(end)->timeSigType(), originalFollowing);
    EXPECT_EQ(score->endTick(), scoreEnd);
    undo->undo(nullptr);
    ASSERT_TRUE(staff->timeSig(start));
    EXPECT_EQ(staff->timeSig(start)->timeSigType(), TimeSigType::NORMAL);
    EXPECT_TRUE(staff->timeSig(start)->sig().identical(Fraction(4, 4)));
}

TEST_F(StaffNotationEditsTests, SingleSelectionCanApplySevenFourFromSelectedBarAndUndo)
{
    score.reset(ScoreRW::readScore(muse::String::fromUtf8(engraving_tests_DATA_ROOT
        "/../../../reprise/tests/fixtures/duration-reflow.mscx"), true));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    auto* second = first ? first->nextMeasure() : nullptr;
    ASSERT_TRUE(second && second->nextMeasure());
    const auto* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto* cr = segment->element(0);
    ASSERT_TRUE(cr && (cr->isChord() || cr->isRest()));
    auto* element = cr->isChord() ? static_cast<EngravingItem*>(toChord(cr)->upNote()) : cr;
    ASSERT_TRUE(element);
    ON_CALL(*selection, element()).WillByDefault(Return(element));
    const auto start = second->tick();
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    const auto original = score->staff(0)->timeSig(start)->sig();
    StaffNotationEdits edits(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(edits.meterMeasureCount(), 1);
    EXPECT_EQ(edits.changeSelectedMeter(7, 4), QStringLiteral("incomplete"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(edits.changeMeterFromSelection(7, 4, "numeric", {}, {}, {}), QStringLiteral("applied"));
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    EXPECT_TRUE(score->staff(0)->timeSig(start)->sig().identical(Fraction(7, 4)));
    EXPECT_TRUE(score->staff(0)->timeSig(first->tick())->sig().identical(original));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_TRUE(score->staff(0)->timeSig(start)->sig().identical(original));
}

TEST_F(StaffNotationEditsTests, ForwardMeterReportsNativeTupletBoundaryWithoutMutation)
{
    auto* second = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(second && second->nextMeasure());
    const auto* segment = second->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto* cr = segment->element(0);
    ASSERT_TRUE(cr && (cr->isChord() || cr->isRest()));
    auto* element = cr->isChord() ? static_cast<EngravingItem*>(toChord(cr)->upNote()) : cr;
    ASSERT_TRUE(element);
    ON_CALL(*selection, element()).WillByDefault(Return(element));
    const auto start = second->tick();
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    const auto original = score->staff(0)->timeSig(start)->sig();
    const auto end = score->endTick();
    auto* third = second->nextMeasure();
    const auto following = third->tick();
    const auto* rhythm = third->first(SegmentType::ChordRest);
    ASSERT_TRUE(rhythm && rhythm->element(0));
    auto* chord = toChordRest(rhythm->element(0));
    ASSERT_TRUE(chord->tuplet());
    StaffNotationEdits edits(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(edits.meterMeasureCount(), 1);
    EXPECT_EQ(edits.changeMeterFromSelection(7, 4, "numeric", {}, {}, {}), QStringLiteral("tuplet-boundary"));
    ASSERT_TRUE(score->staff(0)->timeSig(start));
    EXPECT_TRUE(score->staff(0)->timeSig(start)->sig().identical(original));
    EXPECT_EQ(score->endTick(), end);
    EXPECT_EQ(score->tick2measure(following), third);
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(StaffNotationEditsTests, CustomMeterPreservesEngravedTextAndBeamGroupsAndUndoesOnce)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after);
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(a->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(after->tick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    const auto start = a->tick();
    const auto boundary = after->tick();
    ASSERT_TRUE(score->staff(0)->timeSig(boundary));
    const auto following = *score->staff(0)->timeSig(boundary);
    const auto details = QVariantList{QVariantMap{{"position", 8}, {"action", 1}}};
    StaffNotationEdits edits(project, StaffSelectionScope::MeasureInterval);
    ASSERT_EQ(edits.meterMeasureCount(), 2);
    EXPECT_EQ(edits.changeMeterFromSelection(7, 4, "numeric", {}, {}, {}), QStringLiteral("invalid-target"));
    EXPECT_EQ(edits.changeSelectedMeterWithDetails(4, 4, "numeric", "2+2", "4",
              {QVariantMap{{"position", 32}, {"action", 1}}}), QStringLiteral("invalid-signature"));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_EQ(edits.changeSelectedMeterWithDetails(4, 4, "numeric", "2+2", "4", details), QStringLiteral("applied"));
    const auto* installed = score->staff(0)->timeSig(start);
    ASSERT_TRUE(installed);
    EXPECT_EQ(installed->numeratorString().toQString(), QStringLiteral("2+2"));
    EXPECT_EQ(installed->denominatorString().toQString(), QStringLiteral("4"));
    ASSERT_EQ(installed->groups().nodes().size(), 1u);
    EXPECT_EQ(installed->groups().nodes().front().pos, 8);
    EXPECT_EQ(installed->groups().nodes().front().action, 1);
    EXPECT_TRUE(*score->staff(0)->timeSig(boundary) == following);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_TRUE(score->staff(0)->timeSig(start)->numeratorString().empty());
}

TEST_F(StaffNotationEditsTests, NativeRepeatPairsOnOneSelectedMeasureUseOneUndo)
{
    auto* first = score->firstMeasure();
    auto* middle = first ? first->nextMeasure() : nullptr;
    ASSERT_TRUE(middle && middle->nextMeasure());
    ASSERT_TRUE(middle->endBarLine() && first->endBarLine());
    const auto* segment = middle->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto* chordRest = segment->element(0);
    ASSERT_TRUE(chordRest && (chordRest->isChord() || chordRest->isRest()));
    auto* target = chordRest->isChord() ? static_cast<EngravingItem*>(toChord(chordRest)->upNote())
                                      : chordRest;
    ASSERT_TRUE(target);
    ON_CALL(*selection, element()).WillByDefault(Return(target));
    StaffNotationEdits editor(project);
    EXPECT_FALSE(editor.canSetSelectedRepeatBoundaries(false, false, true));
    ASSERT_TRUE(editor.canSetSelectedRepeatBoundaries(true, true, false));
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(editor.setSelectedRepeatBoundaries(true, true, false));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ON_CALL(*selection, element()).WillByDefault(Return(target));
    ASSERT_FALSE(middle->repeatStart());
    ASSERT_FALSE(middle->repeatEnd());
    ASSERT_TRUE(editor.setSelectedRepeatBoundaries(true, true, false));
    EXPECT_TRUE(middle->repeatStart());
    EXPECT_TRUE(middle->repeatEnd());
    EXPECT_FALSE(first->repeatEnd());
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    StaffNotationEdits reopened(project);
    EXPECT_TRUE(reopened.setSelectedRepeatBoundaries(true, true, false));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(middle->repeatStart());
    EXPECT_FALSE(middle->repeatEnd());
}

TEST_F(StaffNotationEditsTests, RepeatSpanAtStartSetsOnlyOuterBoundariesInOneUndo)
{
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* c = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && c && b->endBarLine());
    ASSERT_FALSE(a->repeatStart());
    ASSERT_FALSE(a->repeatEnd());
    ASSERT_FALSE(b->repeatStart());
    ASSERT_FALSE(b->repeatEnd());
    const bool originallyStartsAtC = c->repeatStart();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock> >();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(a->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(b->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(1)));

    StaffNotationEdits edit(project, StaffSelectionScope::CompleteMeasureSpan);
    ASSERT_EQ(edit.selectedWholeMeasureNumbers().value(QStringLiteral("next")).toInt(), c->measureIndex() + 1);
    EXPECT_FALSE(edit.setSelectedRepeatSpanBoundaries(false, false, true));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(edit.setSelectedRepeatSpanBoundaries(true, true, false));
    EXPECT_TRUE(a->repeatStart());
    EXPECT_TRUE(b->repeatEnd());
    EXPECT_FALSE(a->repeatEnd());
    EXPECT_FALSE(b->repeatStart());
    EXPECT_EQ(c->repeatStart(), originallyStartsAtC);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(a->repeatStart());
    EXPECT_FALSE(b->repeatEnd());
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(StaffNotationEditsTests, JointRepeatBarlineSetsOnlyTwoAdjacentBoundaries)
{
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && first->endBarLine());
    auto* next = first->nextMeasure();
    ASSERT_FALSE(first->repeatEnd());
    ASSERT_FALSE(next->repeatStart());
    StaffNotationEdits editor(project);
    EXPECT_FALSE(editor.canSetSelectedRepeatBoundaries(true, false, false));
    EXPECT_FALSE(editor.setSelectedRepeatBoundariesWithCount(false, true, true, 1));
    EXPECT_FALSE(editor.setSelectedRepeatBoundariesWithCount(true, false, false, 4));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_EQ(editor.selectedRepeatPlayCount(), 0);
    ASSERT_TRUE(editor.setSelectedRepeatBoundariesWithCount(false, true, true, 4));
    EXPECT_EQ(first->repeatCount(), 4);
    StaffNotationEdits reopened(project);
    EXPECT_EQ(reopened.selectedRepeatPlayCount(), 4);
    EXPECT_TRUE(reopened.setSelectedRepeatBoundariesWithCount(false, true, true, 4));
    EXPECT_FALSE(first->repeatStart());
    EXPECT_TRUE(first->repeatEnd());
    EXPECT_TRUE(next->repeatStart());
    EXPECT_FALSE(next->repeatEnd());
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(first->repeatEnd());
    EXPECT_FALSE(next->repeatStart());
    EXPECT_EQ(first->repeatCount(), 2);
}

TEST_F(StaffNotationEditsTests, SelectedDynamicKeepsOriginalNoteSelectedAndUsesOneNativeUndo)
{
    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* chord = note->chord();
    const auto at = [&]() {
        return chord->segment()->findAnnotation(ElementType::DYNAMIC, chord->track(), chord->track());
    };
    ASSERT_FALSE(at());
    score->select(note);
    ASSERT_EQ(score->selection().element(), note);
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    EXPECT_CALL(*interaction, startEditText(::testing::_, ::testing::_)).Times(0);
    EXPECT_CALL(*interaction, select(::testing::_, ::testing::_, ::testing::_)).Times(0);
    StaffNotationEdits scoped(project);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("unrecognized")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_FALSE(at());
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("sfz")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_FALSE(at());
    EXPECT_EQ(score->selection().element(), note);
    ON_CALL(*selection, element()).WillByDefault(Return(note));

    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("sfz")));
    ASSERT_TRUE(at());
    EXPECT_EQ(score->selection().element(), note);
    EXPECT_EQ(toDynamic(at())->dynamicType(), DynamicType::SFZ);
    EXPECT_FALSE(toDynamic(at())->xmlText().empty());
    EXPECT_FALSE(toDynamic(at())->hasCustomText());
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("dynamic"), QStringLiteral("ff")));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_TRUE(at());
    EXPECT_EQ(toDynamic(at())->dynamicType(), DynamicType::SFZ);
    undo->undo(nullptr);
    EXPECT_FALSE(at());
}
TEST_F(StaffNotationEditsTests, EmptyMeasureBackgroundAppliesStaffMarkWithoutChangingRest)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && score->nstaves() >= 2);
    auto* segment = first->findSegment(SegmentType::ChordRest, first->tick());
    ASSERT_TRUE(segment);
    const auto track = track_idx_t(VOICES);
    auto* rest = segment->element(track);
    ASSERT_TRUE(rest && rest->isRest());
    const auto ticks = toRest(rest)->ticks();
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(first->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(first->nextMeasure()->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits multipleMeasures(project, StaffSelectionScope::AnnotationAnchor);
    EXPECT_TRUE(multipleMeasures.available());
    ON_CALL(*range, endTick()).WillByDefault(Return(first->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    StaffNotationEdits multipleStaves(project, StaffSelectionScope::AnnotationAnchor);
    EXPECT_TRUE(multipleStaves.available());
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    StaffNotationEdits singleMeasure(project, StaffSelectionScope::AnnotationAnchor);
    ASSERT_TRUE(singleMeasure.canApplySelectedMark());
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    const auto revision = undo->currentStateIndex();
    ASSERT_TRUE(singleMeasure.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    EXPECT_TRUE(segment->findAnnotation(ElementType::EXPRESSION, track, track));
    EXPECT_FALSE(segment->findAnnotation(ElementType::EXPRESSION, 0, 0));
    EXPECT_EQ(segment->element(track), rest);
    EXPECT_EQ(toRest(rest)->ticks(), ticks);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_FALSE(segment->findAnnotation(ElementType::EXPRESSION, track, track));
    EXPECT_EQ(segment->element(track), rest);
    EXPECT_EQ(toRest(rest)->ticks(), ticks);
}

TEST_F(StaffNotationEditsTests, ExpressionsInMeasureRangeApplyOncePerStaffAndUndoTogether)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->nextMeasure() && score->nstaves() >= 2);
    auto* start = first->findSegment(SegmentType::ChordRest, first->tick());
    auto* second = first->nextMeasure();
    auto* later = second->findSegment(SegmentType::ChordRest, second->tick());
    ASSERT_TRUE(start && later);
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(first->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(second->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(0)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits scoped(project, StaffSelectionScope::AnnotationAnchor);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    const auto rev = undo->currentStateIndex();
    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    EXPECT_TRUE(start->findAnnotation(ElementType::EXPRESSION, 0, 0));
    EXPECT_TRUE(start->findAnnotation(ElementType::EXPRESSION, VOICES, VOICES));
    EXPECT_FALSE(later->findAnnotation(ElementType::EXPRESSION, 0, 2 * VOICES - 1));
    EXPECT_EQ(undo->currentStateIndex(), rev + 1);
    StaffNotationEdits repeat(project, StaffSelectionScope::AnnotationAnchor);
    EXPECT_TRUE(repeat.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    EXPECT_EQ(undo->currentStateIndex(), rev + 1);
    undo->undo(nullptr);
    EXPECT_FALSE(start->findAnnotation(ElementType::EXPRESSION, 0, 2 * VOICES - 1));
}

TEST_F(StaffNotationEditsTests, FermataCanAttachToWholeMeasureRest)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    auto* segment = first ? first->findSegment(SegmentType::ChordRest, first->tick()) : nullptr;
    ASSERT_TRUE(segment);
    auto* rest = segment->element(VOICES);
    ASSERT_TRUE(rest && rest->isRest());
    const auto ticks = toRest(rest)->ticks();
    ON_CALL(*selection, element()).WillByDefault(Return(rest));
    const std::vector<EngravingItem*> selected{rest};
    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(selected));
    StaffNotationEdits scoped(project, StaffSelectionScope::MarkRange);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    const auto rev = undo->currentStateIndex();
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("articulation"), QStringLiteral("articStaccatoAbove")));
    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("fermata"), QStringLiteral("fermataAbove")));
    EXPECT_TRUE(segment->findAnnotation(ElementType::FERMATA, VOICES, VOICES));
    EXPECT_EQ(undo->currentStateIndex(), rev + 1);
    EXPECT_EQ(segment->element(VOICES), rest);
    EXPECT_EQ(toRest(rest)->ticks(), ticks);
    undo->undo(nullptr);
    EXPECT_FALSE(segment->findAnnotation(ElementType::FERMATA, VOICES, VOICES));
    EXPECT_EQ(segment->element(VOICES), rest);
}

TEST_F(StaffNotationEditsTests, InitialTempoFromEmptyStaffMeasureUpdatesScoreTempoAndUndoesOnce)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->tick().isZero() && score->nstaves() >= 2);
    auto* segment = first->findSegment(SegmentType::ChordRest, first->tick());
    ASSERT_TRUE(segment);
    auto* rest = segment->element(VOICES);
    ASSERT_TRUE(rest && rest->isRest());
    const auto oldTempo = score->tempo(first->tick());
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    ON_CALL(*selection, isRange()).WillByDefault(Return(true));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*range, startTick()).WillByDefault(Return(first->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(first->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(staff_idx_t(1)));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(staff_idx_t(2)));
    StaffNotationEdits scoped(project, StaffSelectionScope::AnnotationAnchor);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    const auto revision = undo->currentStateIndex();
    ASSERT_TRUE(scoped.insertSelectedTempo(QStringLiteral("quarter"), 144.0, QString(), QString()));
    auto* tempo = segment->findAnnotation(ElementType::TEMPO_TEXT, 0, score->nstaves() * VOICES - 1);
    ASSERT_TRUE(tempo);
    EXPECT_TRUE(tempo->systemFlag());
    EXPECT_NEAR(score->tempo(first->tick()).val, 2.4, 0.001);
    EXPECT_EQ(segment->element(VOICES), rest);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_NEAR(score->tempo(first->tick()).val, oldTempo.val, 0.001);
    EXPECT_EQ(segment->element(VOICES), rest);
}

TEST_F(StaffNotationEditsTests, FinalizedExpressionAndQuarterTempoApplyWithoutInteractivePalette)
{
    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* chord = note->chord();
    const auto at = [chord](ElementType type) {
        return chord->segment()->findAnnotation(type, chord->track(), chord->track());
    };
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    StaffNotationEdits scoped(project);
    ASSERT_TRUE(scoped.canApplySelectedMark());
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("<b>dolce</b>")));
    EXPECT_FALSE(scoped.applySelectedMark(QStringLiteral("quarterTempo"), QStringLiteral("2000")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);

    ASSERT_TRUE(scoped.applySelectedMark(QStringLiteral("expressionText"), QStringLiteral("cantabile")));
    auto* expression = at(ElementType::EXPRESSION);
    ASSERT_TRUE(expression);
    EXPECT_EQ(static_cast<Expression*>(expression)->xmlText(), muse::String(u"cantabile"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at(ElementType::EXPRESSION));

    StaffNotationEdits tempoEdits(project);
    ASSERT_TRUE(tempoEdits.applySelectedMark(QStringLiteral("quarterTempo"), QStringLiteral("144")));
    auto* tempo = toTempoText(at(ElementType::TEMPO_TEXT));
    ASSERT_TRUE(tempo);
    EXPECT_EQ(tempo->xmlText(), muse::String(u"<sym>metNoteQuarterUp</sym> = 144"));
    EXPECT_NEAR(tempo->tempo().val, 2.4, 1e-8);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at(ElementType::TEMPO_TEXT));
}

TEST_F(StaffNotationEditsTests, TempoRestorationUsesNativeTypesAndRejectsMarkup)
{
    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* chord = note->chord();
    const auto at = [chord]() {
        return toTempoText(chord->segment()->findAnnotation(ElementType::TEMPO_TEXT, chord->track(), chord->track()));
    };
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    StaffNotationEdits scoped(project);
    EXPECT_FALSE(scoped.insertSelectedTempoRestoration(QStringLiteral("initial"), QStringLiteral("<b>tempo</b>")));
    EXPECT_FALSE(scoped.insertSelectedTempoRestoration(QStringLiteral("invalid"), QStringLiteral("tempo primo")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(scoped.insertSelectedTempoRestoration(QStringLiteral("previous"), QStringLiteral("a tempo")));
    ASSERT_TRUE(at());
    EXPECT_TRUE(at()->isATempo() && at()->followText());
    EXPECT_EQ(at()->xmlText(), muse::String(u"a tempo"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at());

    StaffNotationEdits initial(project);
    ASSERT_TRUE(initial.insertSelectedTempoRestoration(QStringLiteral("initial"), QStringLiteral("tempo primo")));
    ASSERT_TRUE(at());
    EXPECT_TRUE(at()->isTempoPrimo() && at()->followText());
    EXPECT_EQ(at()->xmlText(), muse::String(u"tempo primo"));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_FALSE(at());
}

TEST_F(StaffNotationEditsTests, TypedTempoDescriptorsAndExactSelectedTempoEditPreserveUndo)
{
    const auto dotted = tempo::recipe(QStringLiteral("dotted-quarter"), 80.5, {}, {});
    ASSERT_TRUE(dotted);
    EXPECT_NEAR(dotted->playback, 2.0125, 1e-8);
    const auto relative = tempo::recipe(QStringLiteral("dotted-eighth"), 0.0, {}, QStringLiteral("quarter"));
    ASSERT_TRUE(relative);
    EXPECT_TRUE(relative->relative);
    EXPECT_NEAR(relative->playback, 4.0 / 3.0, 1e-8);
    const auto named = tempo::recipe({}, 52.5, QStringLiteral("Lento"), {});
    ASSERT_TRUE(named);
    EXPECT_EQ(named->printed, muse::String(u"Lento"));
    EXPECT_NEAR(named->playback, 0.875, 1e-8);
    EXPECT_FALSE(tempo::recipe(QStringLiteral("half"), 500.0, {}, {}));
    EXPECT_FALSE(tempo::recipe({}, 80, QStringLiteral("<b>Andante</b>"), {}));
    EXPECT_FALSE(tempo::recipe(QStringLiteral("quarter"), 80.0, {}, QStringLiteral("half")));

    auto* note = toNote(selection->element());
    ASSERT_TRUE(note);
    auto* tempoMark = Factory::createTempoText(score->dummy());
    tempoMark->setOwnershipParent(note->chord()->segment());
    tempoMark->setTrack(note->track());
    tempoMark->setXmlText(named->printed);
    tempoMark->setTempo(BeatsPerSecond(named->playback));
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture tempo"));
    score->undoAddElement(tempoMark);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();

    ON_CALL(*selection, element()).WillByDefault(Return(tempoMark));
    StaffNotationEdits editor(project);
    ASSERT_TRUE(editor.available());
    ASSERT_TRUE(editor.selectedTempoInfo().value("editable").toBool());
    EXPECT_NEAR(editor.selectedTempoInfo().value("bpm").toDouble(), 52.5, 1e-8);
    EXPECT_TRUE(editor.changeSelectedTempo(52.5));
    EXPECT_EQ(undo->currentStateIndex(), revision);
    ON_CALL(*selection, element()).WillByDefault(Return(note));
    EXPECT_FALSE(editor.changeSelectedTempo(90.0));
    ON_CALL(*selection, element()).WillByDefault(Return(tempoMark));
    ASSERT_TRUE(editor.changeSelectedTempo(90.0));
    EXPECT_EQ(tempoMark->xmlText(), muse::String(u"Lento"));
    EXPECT_NEAR(tempoMark->tempo().val, 1.5, 1e-8);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    undo->undo(nullptr);
    EXPECT_NEAR(tempoMark->tempo().val, 0.875, 1e-8);
    EXPECT_EQ(tempoMark->xmlText(), muse::String(u"Lento"));

    // A printed absolute metronome value keeps its beat symbol and is updated
    // together with native playback in the same undoable command.
    tempoMark->setXmlText(dotted->printed);
    tempoMark->setTempo(BeatsPerSecond(dotted->playback));
    StaffNotationEdits printedEditor(project);
    ASSERT_TRUE(printedEditor.selectedTempoInfo().value("editable").toBool());
    ASSERT_TRUE(printedEditor.changeSelectedTempo(88.5));
    EXPECT_NEAR(tempoMark->tempoBpm(), 88.5, 1e-8);
    EXPECT_NEAR(tempoMark->tempo().val, 2.2125, 1e-8);
    undo->undo(nullptr);
    EXPECT_EQ(tempoMark->xmlText(), dotted->printed);
    EXPECT_NEAR(tempoMark->tempo().val, 2.0125, 1e-8);
}
TEST_F(StaffNotationEditsTests, KeySignatureUsesConcertKeyOnBothStavesAndOneUndo)
{
    score.reset(ScoreRW::readScore(muse::String(u"keysig_data/concert-pitch.mscx")));
    ASSERT_TRUE(score);
    ASSERT_EQ(score->nstaves(), 2u);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    const auto* first = score->firstMeasure();
    auto* entry = first->first(SegmentType::ChordRest)->element(0);
    ASSERT_TRUE(entry);
    ON_CALL(*selection, element()).WillByDefault(Return(entry));
    const auto tick = first->tick();
    auto* firstStaff = score->staff(0);
    auto* secondStaff = score->staff(1);
    const auto beforeFirst = firstStaff->keySigEvent(tick).concertKey();
    const auto beforeSecond = secondStaff->keySigEvent(tick).concertKey();
    StaffNotationEdits edit(project);
    ASSERT_TRUE(edit.available());
    EXPECT_FALSE(edit.setScoreKeySignature(8));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(edit.setScoreKeySignature(2));
    EXPECT_EQ(firstStaff->keySigEvent(tick).concertKey(), Key::D);
    EXPECT_EQ(secondStaff->keySigEvent(tick).concertKey(), Key::D);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(firstStaff->keySigEvent(tick).concertKey(), beforeFirst);
    EXPECT_EQ(secondStaff->keySigEvent(tick).concertKey(), beforeSecond);
}

TEST_F(StaffNotationEditsTests, ExistingVoltaEditsPassesAndHookWithOneUndo)
{
    score.reset(ScoreRW::readScore(muse::String(u"partialtie_data/volta_coda.mscx")));
    ASSERT_TRUE(score);
    source.value = score.get();
    Volta* ending = nullptr;
    for (const auto& pair : score->spannerMap().map()) {
        if (pair.second->isVolta() && toVolta(pair.second)->endings() == std::vector<int>{ 1 }) {
            ending = toVolta(pair.second);
            break;
        }
    }
    ASSERT_TRUE(ending);
    const auto text = ending->text();
    const auto oldHook = ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>();
    ASSERT_EQ(oldHook, HookType::HOOK_90);
    EXPECT_FALSE(editRepeatEnding(*ending, *undo, { 2, 1 }, EndingHook::Open));
    EXPECT_FALSE(editRepeatEnding(*ending, *undo, { 1, 1 }, EndingHook::Open));
    EXPECT_FALSE(editRepeatEnding(*ending, *undo, {}, EndingHook::Open));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    ASSERT_TRUE(editRepeatEnding(*ending, *undo, { 1, 2 }, EndingHook::Open));
    EXPECT_EQ(ending->endings(), (std::vector<int>{ 1, 2 }));
    EXPECT_EQ(ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>(), HookType::NONE);
    EXPECT_EQ(ending->text(), text);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(ending->endings(), std::vector<int>{ 1 });
    EXPECT_EQ(ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>(), oldHook);
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    score->doLayout();
    ASSERT_FALSE(ending->segmentsEmpty());
    auto* segment = ending->frontSegment();
    ASSERT_TRUE(segment->isVoltaSegment());
    ON_CALL(*selection, element()).WillByDefault(Return(segment));
    ON_CALL(*interaction, isEditingElement()).WillByDefault(Return(true));
    ON_CALL(*interaction, isGripEditStarted()).WillByDefault(Return(true));
    {
        ON_CALL(*selection, isRange()).WillByDefault(Return(true));
        StaffNotationEdits range(project, true);
        EXPECT_FALSE(range.available());
        ON_CALL(*selection, isRange()).WillByDefault(Return(false));
    }
    {
        ON_CALL(*interaction, isDragStarted()).WillByDefault(Return(true));
        StaffNotationEdits dragging(project, true);
        EXPECT_FALSE(dragging.available());
        ON_CALL(*interaction, isDragStarted()).WillByDefault(Return(false));
    }
    StaffNotationEdits scoped(project, true);
    ASSERT_TRUE(scoped.available());
    const auto descriptor = scoped.repeatEndingState();
    EXPECT_EQ(descriptor.value(QStringLiteral("passes")).toList(), QVariantList{ 1 });
    EXPECT_EQ(descriptor.value(QStringLiteral("hook")).toString(), QStringLiteral("closed"));
    EXPECT_EQ(descriptor.value(QStringLiteral("label")).toString(), QStringLiteral("1."));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
    EXPECT_FALSE(scoped.setMeasureTimeSignature(2, 4));
    EXPECT_FALSE(scoped.setRepeatEnding(2, true, QStringLiteral("<2>")));
    ON_CALL(*selection, element()).WillByDefault(Return(nullptr));
    EXPECT_TRUE(scoped.repeatEndingState().isEmpty());
    EXPECT_FALSE(scoped.setRepeatEnding(2, true, QStringLiteral("2.")));
    ON_CALL(*selection, element()).WillByDefault(Return(segment));
    ON_CALL(*interaction, isTextEditingStarted()).WillByDefault(Return(true));
    EXPECT_FALSE(scoped.setRepeatEnding(2, true, QStringLiteral("2.")));
    ON_CALL(*interaction, isTextEditingStarted()).WillByDefault(Return(false));
    ASSERT_TRUE(scoped.setRepeatEnding(2, true, QStringLiteral("2.")));
    EXPECT_EQ(ending->endings(), std::vector<int>{ 2 });
    EXPECT_EQ(ending->text(), muse::String(u"2."));
    EXPECT_EQ(ending->getProperty(Pid::END_HOOK_TYPE).value<HookType>(), HookType::NONE);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(ending->text(), text);
    source.value = score.get();
}
TEST_F(StaffNotationEditsTests, ClefReplacesSelectedStaffAtOneUndoBoundary)
{
    auto* staff = score->staff(0);
    const auto tick = score->firstMeasure()->tick();
    const auto before = staff->clef(tick);
    const auto replacement = before == ClefType::F ? ClefType::G : ClefType::F;
    const auto code = replacement == ClefType::F ? QStringLiteral("F") : QStringLiteral("G");
    StaffNotationEdits edit(project);
    ASSERT_TRUE(edit.available());
    ASSERT_TRUE(edit.apply(QStringLiteral("clef"), code));
    EXPECT_EQ(staff->clef(tick), replacement);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(edit.available());
    undo->undo(nullptr);
    EXPECT_EQ(staff->clef(tick), before);
}

TEST_F(StaffNotationEditsTests, CancelIncompatibleOrForeignSelectionDoesNotWrite)
{
    { StaffNotationEdits cancelled(project); ASSERT_TRUE(cancelled.available()); }
    StaffNotationEdits edit(project);
    EXPECT_FALSE(edit.apply(QStringLiteral("clef"), QStringLiteral("PERC")));
    EXPECT_FALSE(edit.apply(QStringLiteral("meter"), QStringLiteral("F")));
    EXPECT_FALSE(edit.apply(QStringLiteral("clef"), QStringLiteral("invalid")));
    ON_CALL(*project, currentNotation()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(edit.apply(QStringLiteral("clef"), QStringLiteral("F")));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}
}
}
