// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include "engraving/dom/masterscore.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/editing/transaction/undostack.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/internal/pendinggraceentry.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace {
class PendingGraceEntryTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        score.reset(ScoreRW::readScore(u"durationtype_data/empty.mscx"));
        ASSERT_TRUE(score);
        auto& cursor = score->inputState();
        cursor.setTrack(0);
        cursor.setSegment(score->firstMeasure()->first(SegmentType::ChordRest));
        cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
        cursor.setNoteEntryMode(true);
        cursor.setDuration(TDuration(DurationType::V_EIGHTH));
        ASSERT_TRUE(slot() && slot()->isRest());
        options->noteType = NoteType::APPOGGIATURA;
        options->enabled = true;
        ASSERT_TRUE(grace.setOptions(options));
    }

    ChordRest* slot()
    {
        auto* segment = score->tick2segment(Fraction(0, 1), false, SegmentType::ChordRest);
        return segment ? segment->cr(0) : nullptr;
    }

    std::optional<Position> position(int step)
    {
        mu::engraving::NoteInputParams params;
        params.step = step;
        return PendingGraceEntry::keyboardPosition(*score, params);
    }

    std::unique_ptr<MasterScore> score;
    std::shared_ptr<GraceEntryOptions> options = std::make_shared<GraceEntryOptions>();
    PendingGraceEntry grace;
};

TEST_F(PendingGraceEntryTests, QueuesWithoutCursorOrUndoThenAttachesInOrderToNewPrincipal)
{
    auto* original = slot();
    const auto revision = score->inputState().cursorRevision();
    const auto selection = score->selection().elements();
    const auto undoIndex = score->undoStack()->currentIndex();
    const auto firstPosition = position(35);
    const auto secondPosition = position(37);
    ASSERT_TRUE(firstPosition && secondPosition);
    const auto first = grace.prepare(*score, *firstPosition);
    const auto second = grace.prepare(*score, *secondPosition);
    ASSERT_TRUE(first && second);
    ASSERT_NE(first->value.pitch, second->value.pitch);
    EXPECT_EQ(grace.stage(*score, *first), PendingGraceEntry::Stage::Queued);
    EXPECT_EQ(grace.stage(*score, *second), PendingGraceEntry::Stage::Queued);
    EXPECT_EQ(slot(), original);
    EXPECT_EQ(score->inputState().cursorRevision(), revision);
    EXPECT_EQ(score->selection().elements(), selection);
    EXPECT_EQ(score->undoStack()->currentIndex(), undoIndex);

    options->enabled = false;
    EXPECT_FALSE(grace.enabled());
    const auto pending = grace.pendingFor(*score, firstPosition);
    ASSERT_TRUE(pending);
    size_t attached = 0;
    score->transactionManager()->transaction(muse::TranslatableString("engraving", "Test grace insertion"), [&](Transaction&) {
        score->setNoteRest(original->segment(), 0, NoteVal(67), Fraction(1, 4), DirectionV::AUTO);
        attached = grace.attachQueued(*score, *pending);
    });
    ASSERT_EQ(attached, 2u);
    ASSERT_TRUE(slot() && slot()->isChord());
    const auto* principal = toChord(slot());
    EXPECT_EQ(principal->upNote()->pitch(), 67);
    EXPECT_EQ(principal->durationType(), TDuration(DurationType::V_QUARTER));
    ASSERT_EQ(principal->graceNotes().size(), 2u);
    EXPECT_EQ(principal->graceNotes()[0]->upNote()->pitch(), first->value.pitch);
    EXPECT_EQ(principal->graceNotes()[1]->upNote()->pitch(), second->value.pitch);
    EXPECT_EQ(principal->graceNotes()[0]->durationType(), TDuration(DurationType::V_EIGHTH));
    EXPECT_EQ(score->undoStack()->currentIndex(), undoIndex + 1);
    score->undoRedo(true, nullptr);
    EXPECT_EQ(slot(), original);
    EXPECT_EQ(score->undoStack()->currentIndex(), undoIndex);
}

TEST_F(PendingGraceEntryTests, DoesNotReuseQueueAfterReturningToTheSamePositionOrLosingOwner)
{
    const auto where = position(35);
    ASSERT_TRUE(where);
    const auto event = grace.prepare(*score, *where);
    ASSERT_TRUE(event);
    EXPECT_EQ(grace.stage(*score, *event), PendingGraceEntry::Stage::Queued);
    auto& cursor = score->inputState();
    cursor.setSegment(nullptr);
    cursor.setSegment(where->segment);
    EXPECT_FALSE(grace.pendingFor(*score, where));

    const auto fresh = grace.prepare(*score, *where);
    ASSERT_TRUE(fresh);
    EXPECT_EQ(grace.stage(*score, *fresh), PendingGraceEntry::Stage::Queued);
    options.reset();
    EXPECT_FALSE(grace.enabled());
    EXPECT_FALSE(grace.pendingFor(*score, where));
    EXPECT_TRUE(slot()->isRest());
}
}
