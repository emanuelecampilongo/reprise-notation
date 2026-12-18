// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>

#include "boundedmeteredit.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/internal/notationundostack.h"

using namespace mu::engraving;
using namespace mu::notation;

namespace reprise {
namespace {
class ScoreSource final : public IGetScore
{
public:
    Score* score() const override { return value.get(); }
    muse::async::Notification scoreInited() const override { return {}; }
    std::unique_ptr<MasterScore> value;
};

class BoundedMeterEditTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        source.value.reset(ScoreRW::readScore(muse::String(u"slur_data/addSlurs.mscx")));
        ASSERT_TRUE(source.value);
        undo = std::make_unique<NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
        first = source.value->firstMeasure();
        ASSERT_TRUE(first);
        second = first->nextMeasure();
        ASSERT_TRUE(second);
        third = second->nextMeasure();
        ASSERT_TRUE(third);
    }

    ScoreSource source;
    std::unique_ptr<NotationUndoStack> undo;
    Measure* first = nullptr;
    Measure* second = nullptr;
    Measure* third = nullptr;
};

TEST_F(BoundedMeterEditTests, NativeRebarOfOneMeasurePreservesFollowingAndUndoesOnce)
{
    auto* score = source.value.get();
    const auto start = second->tick();
    const auto boundary = third->tick();
    const auto end = score->endTick();
    const auto initial = second->timesig();
    const auto following = third->timesig();
    const auto revision = undo->currentStateIndex();
    auto meter = Factory::makeTimeSig(score->dummy());
    meter->setSig(Fraction(3, 4));
    EXPECT_EQ(applyBoundedMeter(*undo, *second, *second, *meter), MeterEditResult::IncompleteNewMeasure);
    EXPECT_EQ(undo->currentStateIndex(), revision);

    meter->setSig(Fraction(2, 4));
    ASSERT_EQ(applyBoundedMeter(*undo, *second, *second, *meter), MeterEditResult::Applied);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    auto* changed = score->tick2measure(start);
    ASSERT_TRUE(changed);
    EXPECT_TRUE(changed->timesig().identical(Fraction(2, 4)));
    EXPECT_TRUE(changed->nextMeasure()->timesig().identical(Fraction(2, 4)));
    EXPECT_EQ(score->tick2measure(boundary), third);
    EXPECT_EQ(third->timesig(), following);
    EXPECT_EQ(score->endTick(), end);
    undo->undo(nullptr);
    EXPECT_EQ(score->tick2measure(start)->timesig(), initial);
    EXPECT_EQ(score->endTick(), end);
}

TEST_F(BoundedMeterEditTests, RejectsPickupBeforeChangingScore)
{
    auto* score = source.value.get();
    first->setTicks(Fraction(1, 4)); // create irregular measure geometry for preflight
    const auto revision = undo->currentStateIndex();
    auto meter = Factory::makeTimeSig(score->dummy());
    meter->setSig(Fraction(2, 4));
    EXPECT_EQ(applyBoundedMeter(*undo, *first, *first, *meter), MeterEditResult::PickupOrIrregularMeasure);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(first->ticks(), Fraction(1, 4));
}

TEST_F(BoundedMeterEditTests, RejectsExistingInternalSignatureBeforeChangingScore)
{
    auto* score = source.value.get();
    const auto internalTick = second->tick();
    auto internal = Factory::makeTimeSig(score->dummy());
    internal->setSig(second->timesig(), TimeSigType::FOUR_FOUR);
    undo->transaction(muse::TranslatableString("undoableAction", "Set time signature"), [&](Transaction& tx) {
        EditTimeSig::addTimeSig(tx, score, second, 0, Factory::copyTimeSig(*internal), false);
    });
    second = score->tick2measure(internalTick);
    ASSERT_TRUE(second && second->first(SegmentType::TimeSig));
    const auto revision = undo->currentStateIndex();
    auto meter = Factory::makeTimeSig(score->dummy());
    meter->setSig(Fraction(2, 4));
    EXPECT_EQ(applyBoundedMeter(*undo, *first, *second, *meter), MeterEditResult::ExistingInternalChange);
    EXPECT_EQ(undo->currentStateIndex(), revision);
}
}
}
