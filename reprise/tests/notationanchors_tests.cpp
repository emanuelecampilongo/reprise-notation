// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>

#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/segment.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/internal/notationundostack.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notationscene/qml/MuseScore/NotationScene/tests/mocks/controlledviewmock.h"
#include "notationanchors.h"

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

class NotationAnchorsTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        score.reset(ScoreRW::readScore(muse::String(u"slur_data/addSlurs.mscx")));
        ASSERT_TRUE(score);
        auto* segment = score->firstMeasure()->first(SegmentType::ChordRest);
        ASSERT_TRUE(segment);
        ASSERT_TRUE(segment->next(SegmentType::ChordRest));
        start = toChord(segment->element(0))->upNote();
        end = toChord(segment->next(SegmentType::ChordRest)->element(0))->upNote();
        source.value = score.get();
        undo = std::make_shared<NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());

        ON_CALL(*notation, interaction()).WillByDefault(Return(interaction));
        ON_CALL(*notation, elements()).WillByDefault(Return(elements));
        ON_CALL(*notation, undoStack()).WillByDefault(Return(undo));
        ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
        ON_CALL(view, notationInteraction()).WillByDefault(Return(interaction));
        ON_CALL(view, currentScaling()).WillByDefault(Return(2.0));
        ON_CALL(config, selectionProximity()).WillByDefault(Return(8));
        ON_CALL(view, toLogical(::testing::A<const QPointF&>())).WillByDefault([](const QPointF& point) {
            return muse::PointF(point.x() * 0.5, point.y() * 0.5);
        });
        anchors.begin(notation);
    }

    std::optional<NotationAnchors::ChordAnchor> hit(Note* note, double x)
    {
        EXPECT_CALL(*interaction, hitElements(muse::PointF(x * 0.5, 40), 2.0f))
        .WillOnce(Return(std::vector<EngravingItem*> { note }));
        return anchors.hitChord(QPointF(x, 80));
    }

    std::unique_ptr<MasterScore> score;
    Note* start = nullptr;
    Note* end = nullptr;
    ScoreSource source;
    std::shared_ptr<NotationUndoStack> undo;
    std::shared_ptr<NiceMock<NotationMock> > notation = std::make_shared<NiceMock<NotationMock> >();
    std::shared_ptr<NiceMock<NotationInteractionMock> > interaction = std::make_shared<NiceMock<NotationInteractionMock> >();
    std::shared_ptr<NiceMock<NotationElementsMock> > elements = std::make_shared<NiceMock<NotationElementsMock> >();
    NiceMock<ControlledViewMock> view;
    NiceMock<NotationConfigurationMock> config;
    NotationAnchors anchors { view, config };
};

TEST_F(NotationAnchorsTests, NativeSlurProducesOneUndoStepAndInvalidatesAnchors)
{
    const auto from = hit(start, 100);
    const auto to = hit(end, 200);
    ASSERT_TRUE(from && to);
    EXPECT_EQ(from->position(), start->canvasPos());
    EXPECT_FALSE(anchors.addSlur(*to, *from));
    EXPECT_FALSE(undo->canUndo());

    ASSERT_TRUE(anchors.addSlur(*from, *to));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    EXPECT_FALSE(anchors.isValid(*from));
    EXPECT_EQ(score->spanner().size(), 1u);
    undo->undo(nullptr);
    EXPECT_EQ(score->spanner().size(), 0u);
    undo->redo(nullptr);
    EXPECT_EQ(score->spanner().size(), 1u);
    EXPECT_FALSE(anchors.isValid(*from));
}

TEST_F(NotationAnchorsTests, ClearingOrChangingViewContextRejectsOldAnchors)
{
    const auto from = hit(start, 100);
    ASSERT_TRUE(from);
    EXPECT_TRUE(anchors.isValid(*from));
    ON_CALL(view, notationInteraction()).WillByDefault(Return(INotationInteractionPtr()));
    EXPECT_FALSE(anchors.isValid(*from));
    anchors.clear();
    EXPECT_FALSE(anchors.isValid(*from));
    EXPECT_FALSE(undo->canUndo());
}
}
}
