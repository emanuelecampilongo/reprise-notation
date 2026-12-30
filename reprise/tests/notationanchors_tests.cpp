// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>

#include <QFile>
#include <QJSEngine>
#include <QMouseEvent>
#include <QPointer>
#include <QTemporaryDir>

#include "engraving/dom/articulation.h"
#include "engraving/editing/editdata.h"
#include "engraving/editing/transaction/transaction.h"
#include "pointertoolrouter.h"
#include "scopedbundlesettings.h"
#include "scopedkeyevent.h"
#include "scriptedpointertool.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/articulation.h"
#include "engraving/dom/dynamic.h"
#include "engraving/dom/factory.h"
#include "chordmarkings.h"
#include "engraving/dom/hairpin.h"
#include "engraving/dom/glissando.h"
#include "engraving/dom/ottava.h"
#include "engraving/dom/trill.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/inputposition.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/noteval.h"
#include "engraving/dom/page.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/system.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/internal/notationundostack.h"
#include "notation/internal/notation.h"
#include "global/modularity/ioc.h"
#include "notation/internal/notationnoteinput.h"
#include "preparedurationtransition.h"
#include "notation/tests/mocks/notationconfigurationmock.h"
#include "notation/tests/mocks/notationelementsmock.h"
#include "notation/tests/mocks/notationinteractionmock.h"
#include "notation/tests/mocks/notationmock.h"
#include "notation/tests/mocks/notationselectionmock.h"
#include "notation/tests/mocks/notationselectionrangemock.h"
#include "notationscene/qml/MuseScore/NotationScene/tests/mocks/controlledviewmock.h"
#include "notationanchors.h"
#include "project/tests/mocks/projectsessionmock.h"
#include "staffnotationedits.h"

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

TEST_F(NotationAnchorsTests, NextRhythmReturnsOnlyTheImmediateValidEntryInTheSameTrack)
{
    const auto anchor = hit(start, 80);
    ASSERT_TRUE(anchor);
    const auto next = anchors.nextRhythm(*anchor, false);
    ASSERT_TRUE(next);
    EXPECT_EQ(anchors.resolveRhythm(*next), end->chord());
    EXPECT_TRUE(anchors.relation(*anchor, *next)->sameTrack);
    anchors.clear();
    EXPECT_FALSE(anchors.nextRhythm(*anchor, false));
}

TEST_F(NotationAnchorsTests, CapturedMeasureEditPortIsReleaseScopedAndUsesNativeUndo)
{
    auto project = std::make_shared<NiceMock<mu::project::ProjectSessionMock>>();
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    ON_CALL(*project, currentNotation()).WillByDefault(Return(notation));
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, element()).WillByDefault(Return(start));
    auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->system() && first->system()->staff(0) && score->staff(0));
    const auto staffBox = first->system()->staff(0)->bbox().translated(first->system()->canvasPos());
    const auto* at = first->first(SegmentType::ChordRest);
    ASSERT_TRUE(at);

    GestureHost host(view, config, project);
    host.open(notation);
    EXPECT_EQ(host.capturedMeasureEdits(false), nullptr);
    ASSERT_TRUE(host.captureStaffMeasureRhythm(at->canvasPos().x() * 2.0, staffBox.center().y() * 2.0));
    EXPECT_EQ(host.capturedMeasureEdits(false), nullptr);
    host.setReleasePhase();
    EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{start}, SelectType::REPLACE, 0))
    .WillOnce(Return(muse::make_ret(muse::Ret::Code::Ok)));
    QPointer<StaffNotationEdits> edit = qobject_cast<StaffNotationEdits*>(host.capturedMeasureEdits(false));
    ASSERT_TRUE(edit);
    EXPECT_EQ(host.capturedMeasureEdits(false), nullptr);
    const auto before = score->staff(0)->clef(first->tick());
    const auto replacement = before == ClefType::F ? ClefType::G : ClefType::F;
    const auto code = replacement == ClefType::F ? QStringLiteral("F") : QStringLiteral("G");
    EXPECT_EQ(edit->changeSelectedClef(code), QStringLiteral("applied"));
    EXPECT_EQ(score->staff(0)->clef(first->tick()), replacement);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    host.clear();
    EXPECT_TRUE(edit.isNull());
    EXPECT_EQ(host.capturedMeasureEdits(false), nullptr);
    undo->undo(nullptr);
    EXPECT_EQ(score->staff(0)->clef(first->tick()), before);
}
TEST_F(NotationAnchorsTests, MeasureSurfaceRoundsEarlierPartialSelectionButNeverUsesFirstClickSelection)
{
    auto* a = score->firstMeasure();
    auto* b = a && a->nextMeasure() ? a->nextMeasure()->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && a->system() && a->system()->staff(0));
    auto* first = a->first(SegmentType::ChordRest);
    auto* last = b->first(SegmentType::ChordRest);
    ASSERT_TRUE(first && last && last->next(SegmentType::ChordRest));
    auto* exclusiveEnd = last->next(SegmentType::ChordRest);
    ASSERT_LT(exclusiveEnd->tick(), b->endTick());
    const auto staff = a->system()->staff(0)->bbox().translated(a->system()->canvasPos());
    const qreal x = first->canvasPos().x() * 2.0;
    const qreal y = staff.center().y() * 2.0;

    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*selection, isRange()).WillByDefault([&]() { return score->selection().isRange(); });
    ON_CALL(*range, measureBaseRange()).WillByDefault([&]() {
        INotationSelectionRange::MeasureBaseRange result;
        score->selection().measureBaseRange(&result.startMeasureBase, &result.endMeasureBase);
        return result;
    });
    ON_CALL(*range, startTick()).WillByDefault([&]() { return score->selection().tickStart(); });
    ON_CALL(*range, endTick()).WillByDefault([&]() { return score->selection().tickEnd(); });
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(0));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(1));
    ON_CALL(*range, containsPoint(::testing::_)).WillByDefault(Return(true));
    ON_CALL(*interaction, select(::testing::_, ::testing::_, ::testing::_))
    .WillByDefault([&](const std::vector<EngravingItem*>& items, SelectType type, staff_idx_t selectedStaff) {
        score->select(items.front(), type, selectedStaff);
        return muse::make_ret(muse::Ret::Code::Ok);
    });

    GestureHost host(view, config);
    score->selection().setRange(first, exclusiveEnd, 0, 1);
    score->selection().updateSelectedElements();
    const auto revision = score->undoStack()->editRevision();
    host.open(notation);
    host.prepareMeasureSurfacePress(false, false);
    ASSERT_TRUE(host.rememberMeasureSurfaceSelectionAt(x, y));
    EXPECT_EQ(score->selection().tickEnd(), exclusiveEnd->tick());
    host.clear();
    score->select(start, SelectType::SINGLE, 0); // Ordinary first click is delegated.

    host.open(notation);
    host.prepareMeasureSurfacePress(true, false); // Optional redundant Qt ordinary press.
    ASSERT_TRUE(host.rememberMeasureSurfaceSelectionAt(x, y));
    host.open(notation);
    host.prepareMeasureSurfacePress(true, true);
    host.setReleasePhase();
    ASSERT_TRUE(host.selectMeasureSurfaceAt(x, y, x, y, true, true));
    EXPECT_EQ(score->selection().tickStart(), a->tick());
    EXPECT_EQ(score->selection().tickEnd(), b->endTick());
    EXPECT_EQ(score->selection().staffEnd(), 1u);

    // An ordinary first click may select a full measure, but only the old
    // snapshot is relevant. This sequence must not use that new selection.
    score->select(start, SelectType::SINGLE, 0);
    host.open(notation);
    host.prepareMeasureSurfacePress(false, false);
    ASSERT_TRUE(host.rememberMeasureSurfaceSelectionAt(x, y));
    score->select(a, SelectType::SINGLE, 0);
    host.open(notation);
    host.prepareMeasureSurfacePress(true, true);
    host.setReleasePhase();
    ASSERT_TRUE(host.selectMeasureSurfaceAt(x, y, x, y, true, true));
    EXPECT_EQ(score->selection().tickEnd(), a->endTick());
    EXPECT_EQ(score->undoStack()->editRevision(), revision);
}

TEST_F(NotationAnchorsTests, MeasureSurfaceStacksWithNoOldSelectionOrWhenClickIsOutsideIt)
{
    score.reset(ScoreRW::readScore(muse::String(u"copypastesymbollist_data/copypastesymbollist-range-01.mscx")));
    ASSERT_TRUE(score && score->nstaves() > 1);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* a = score->firstMeasure();
    ASSERT_TRUE(a && a->system() && a->system()->staff(0) && a->first(SegmentType::ChordRest));
    const auto staff = a->system()->staff(0)->bbox().translated(a->system()->canvasPos());
    const qreal x = a->first(SegmentType::ChordRest)->canvasPos().x() * 2.0;
    const qreal y = staff.center().y() * 2.0;
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*selection, isRange()).WillByDefault([&]() { return score->selection().isRange(); });
    INotationSelectionRange::MeasureBaseRange measureExtent;
    measureExtent.startMeasureBase = a;
    measureExtent.endMeasureBase = a;
    ON_CALL(*range, measureBaseRange()).WillByDefault(Return(measureExtent));
    ON_CALL(*range, startTick()).WillByDefault(Return(a->tick()));
    ON_CALL(*range, endTick()).WillByDefault(Return(a->endTick()));
    ON_CALL(*range, startStaffIndex()).WillByDefault(Return(0));
    ON_CALL(*range, endStaffIndex()).WillByDefault(Return(1));
    ON_CALL(*interaction, select(::testing::_, ::testing::_, ::testing::_))
    .WillByDefault([&](const std::vector<EngravingItem*>& items, SelectType type, staff_idx_t selectedStaff) {
        score->select(items.front(), type, selectedStaff);
        return muse::make_ret(muse::Ret::Code::Ok);
    });

    GestureHost host(view, config);
    auto* b = a->nextMeasure();
    ASSERT_TRUE(b && b->system() && b->system()->staff(0) && b->first(SegmentType::ChordRest));
    const auto bStaff = b->system()->staff(0)->bbox().translated(b->system()->canvasPos());
    const qreal bx = b->first(SegmentType::ChordRest)->canvasPos().x() * 2.0;
    const qreal by = bStaff.center().y() * 2.0;
    const auto revision = score->undoStack()->editRevision();
    for (const bool hadRange : {false, true}) {
        for (const bool stack : {false, true}) {
            if (hadRange) score->select(a, SelectType::SINGLE, 0);
            else score->deselectAll();
            // The previous range covers only A; B is outside it.
            ON_CALL(*range, containsPoint(::testing::_)).WillByDefault(Return(false));
            auto* target = hadRange ? b : a;
            const qreal tx = hadRange ? bx : x;
            const qreal ty = hadRange ? by : y;
            host.open(notation);
            host.prepareMeasureSurfacePress(false, false);
            ASSERT_TRUE(host.rememberMeasureSurfaceSelectionAt(tx, ty));
            score->select(target, SelectType::SINGLE, 0); // First click delegates.
            host.open(notation);
            host.prepareMeasureSurfacePress(true, true);
            host.setReleasePhase();
            ASSERT_TRUE(host.selectMeasureSurfaceAt(tx, ty, tx, ty, true, stack));
            EXPECT_EQ(score->selection().tickStart(), target->tick());
            EXPECT_EQ(score->selection().tickEnd(), target->endTick());
            EXPECT_EQ(score->selection().staffEnd(), stack ? score->nstaves() : 1u);
            EXPECT_EQ(score->undoStack()->editRevision(), revision);
        }
    }

    // Existing behaviour: an already-selected whole bar can also become a stack.
    ON_CALL(*range, containsPoint(::testing::_)).WillByDefault(Return(true));
    score->select(a, SelectType::SINGLE, 0);
    host.open(notation);
    host.prepareMeasureSurfacePress(false, false);
    ASSERT_TRUE(host.rememberMeasureSurfaceSelectionAt(x, y));
    host.open(notation);
    host.prepareMeasureSurfacePress(true, true);
    host.setReleasePhase();
    ASSERT_TRUE(host.selectMeasureSurfaceAt(x, y, x, y, true, true));
    EXPECT_EQ(score->selection().tickStart(), a->tick());
    EXPECT_EQ(score->selection().tickEnd(), a->endTick());
    EXPECT_EQ(score->selection().staffEnd(), score->nstaves());
    EXPECT_EQ(score->undoStack()->editRevision(), revision);
}

TEST_F(NotationAnchorsTests, RememberedMeasureRestoreCanPreserveExactlyTheOriginalStaffSpan)
{
    score.reset(ScoreRW::readScore(muse::String(u"barline_data/barline03.mscx")));
    ASSERT_TRUE(score && score->nstaves() >= 4);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    auto* a = score->firstMeasure();
    auto* b = a ? a->nextMeasure() : nullptr;
    auto* after = b ? b->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && after && a->system());
    const auto* at = a->first(SegmentType::ChordRest);
    auto* endSegment = after->first(SegmentType::ChordRest);
    ASSERT_TRUE(at && endSegment && a->system()->staff(1));
    const auto bounds = a->system()->staff(1)->bbox().translated(a->system()->canvasPos());
    const qreal x = at->canvasPos().x() * 2.0;
    const qreal y = bounds.center().y() * 2.0;
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*selection, isRange()).WillByDefault([&]() { return score->selection().isRange(); });
    ON_CALL(*range, measureBaseRange()).WillByDefault([&]() {
        INotationSelectionRange::MeasureBaseRange result;
        score->selection().measureBaseRange(&result.startMeasureBase, &result.endMeasureBase);
        return result;
    });
    ON_CALL(*range, startTick()).WillByDefault([&]() { return score->selection().tickStart(); });
    ON_CALL(*range, endTick()).WillByDefault([&]() { return score->selection().tickEnd(); });
    ON_CALL(*range, startStaffIndex()).WillByDefault([&]() { return score->selection().staffStart(); });
    ON_CALL(*range, endStaffIndex()).WillByDefault([&]() { return score->selection().staffEnd(); });
    ON_CALL(*interaction, select(::testing::_, ::testing::_, ::testing::_))
    .WillByDefault([&](const std::vector<EngravingItem*>& items, SelectType type, staff_idx_t selectedStaff) {
        score->select(items.front(), type, selectedStaff);
        return muse::make_ret(muse::Ret::Code::Ok);
    });

    GestureHost host(view, config);
    auto* clicked = at->element(1 * VOICES);
    ASSERT_TRUE(clicked && clicked->isChordRest());
    const auto exercise = [&](staff_idx_t firstStaff, staff_idx_t endStaff, bool preserve) {
        score->selection().setRange(const_cast<Segment*>(at), endSegment, firstStaff, endStaff);
        score->selection().updateSelectedElements();
        host.open(notation);
        host.prepareMeasureIntervalPress(false);
        if (preserve) {
            ASSERT_TRUE(host.rememberCompleteMeasureSpanAt(x, y));
        } else {
            ASSERT_TRUE(host.rememberSelectedMeasureIntervalAt(x, y));
        }
        host.clear();
        // Native ordinary click on the bar surface creates a new single-staff
        // range; the adjacent press must retain the original staff span.
        if (preserve) {
            score->select(a, SelectType::SINGLE, 1);
            host.open(notation);
            host.prepareMeasureIntervalPress(true);
            ASSERT_TRUE(host.rememberCompleteMeasureSpanAt(x, y));
            host.clear();
        } else {
            score->select(clicked, SelectType::SINGLE, 1);
        }
        host.open(notation);
        ASSERT_TRUE(host.captureStaffMeasureRhythm(x, y));
        host.setReleasePhase();
        if (preserve) {
            ASSERT_TRUE(host.selectRememberedMeasureIntervalWithStaffExtent());
        } else {
            ASSERT_TRUE(host.selectRememberedMeasureInterval());
        }
        EXPECT_EQ(score->selection().tickStart(), a->tick());
        EXPECT_EQ(score->selection().tickEnd(), b->endTick());
        EXPECT_EQ(score->selection().staffStart(), preserve ? firstStaff : 1);
        EXPECT_EQ(score->selection().staffEnd(), preserve ? endStaff : 2);
        EXPECT_FALSE(host.selectRememberedMeasureIntervalWithStaffExtent());
        EXPECT_EQ(undo->currentStateIndex(), 0u);
        host.clear();
    };
    exercise(0, score->nstaves(), true);
    exercise(1, 3, true); // Do not widen a partial staff selection.
    exercise(0, score->nstaves(), false); // Existing caller remains staff-local.

    // No preexisting range: a native click on empty measure space makes a
    // one-bar selection, but an adjacent ordinary press is not a new range.
    score->select(clicked, SelectType::SINGLE, 1);
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    EXPECT_FALSE(host.rememberCompleteMeasureSpanAt(x, y));
    host.clear();
    score->select(a, SelectType::SINGLE, 1);
    ASSERT_TRUE(score->selection().isRange());
    host.open(notation);
    host.prepareMeasureIntervalPress(true);
    EXPECT_FALSE(host.rememberCompleteMeasureSpanAt(x, y));
    host.clear();

    // A deliberately selected complete single bar on all staves is distinct.
    host.discardRememberedMeasureInterval();
    score->selection().setRange(const_cast<Segment*>(at), b->first(SegmentType::ChordRest), 0, score->nstaves());
    score->selection().updateSelectedElements();
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    ASSERT_TRUE(host.rememberCompleteMeasureSpanAt(x, y));
    host.clear();
    score->select(a, SelectType::SINGLE, 1);
    host.open(notation);
    host.prepareMeasureIntervalPress(true);
    ASSERT_TRUE(host.rememberCompleteMeasureSpanAt(x, y));
    host.clear();
    host.open(notation);
    ASSERT_TRUE(host.captureStaffMeasureRhythm(x, y));
    host.setReleasePhase();
    ASSERT_TRUE(host.selectRememberedMeasureIntervalWithStaffExtent());
    EXPECT_EQ(score->selection().tickStart(), a->tick());
    EXPECT_EQ(score->selection().tickEnd(), a->endTick());
    EXPECT_EQ(score->selection().staffStart(), 0u);
    EXPECT_EQ(score->selection().staffEnd(), score->nstaves());
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}
TEST_F(NotationAnchorsTests, RememberedMeasureExtentSurvivesFirstNativeClickAndRestoresOnSecondRelease)
{
    auto* a = score->firstMeasure();
    auto* second = a ? a->nextMeasure() : nullptr;
    auto* b = second ? second->nextMeasure() : nullptr;
    ASSERT_TRUE(a && b && a->system());
    const auto* system = a->system();
    ASSERT_TRUE(system->staff(0));
    const auto staff = system->staff(0)->bbox().translated(system->canvasPos());
    const auto* at = a->first(SegmentType::ChordRest);
    const auto* partialEnd = b->first(SegmentType::ChordRest);
    ASSERT_TRUE(at && partialEnd);
    auto* inner = partialEnd->next(SegmentType::ChordRest);
    ASSERT_TRUE(inner);
    auto range = std::make_shared<NiceMock<NotationSelectionRangeMock>>();
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, range()).WillByDefault(Return(range));
    ON_CALL(*selection, isRange()).WillByDefault([&]() { return score->selection().isRange(); });
    ON_CALL(*range, measureBaseRange()).WillByDefault([&]() {
        INotationSelectionRange::MeasureBaseRange result;
        score->selection().measureBaseRange(&result.startMeasureBase, &result.endMeasureBase);
        return result;
    });
    ON_CALL(*range, startTick()).WillByDefault([&]() { return score->selection().tickStart(); });
    ON_CALL(*range, endTick()).WillByDefault([&]() { return score->selection().tickEnd(); });
    ON_CALL(*range, startStaffIndex()).WillByDefault([&]() { return score->selection().staffStart(); });
    ON_CALL(*range, endStaffIndex()).WillByDefault([&]() { return score->selection().staffEnd(); });
    auto* startSegment = a->first(SegmentType::ChordRest);
    ASSERT_TRUE(startSegment && inner->tick() < b->endTick());
    score->selection().setRange(startSegment, inner, 0, 1);
    score->selection().updateSelectedElements();

    GestureHost host(view, config);
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    ASSERT_TRUE(host.rememberSelectedMeasureIntervalAt(at->canvasPos().x() * 2.0, staff.center().y() * 2.0));
    host.clear(); // The first click is not captured.
    score->select(start, SelectType::SINGLE, 0);
    ASSERT_FALSE(score->selection().isRange());

    // Qt Quick also sends an ordinary press immediately before the double event.
    host.open(notation);
    host.prepareMeasureIntervalPress(true);
    ASSERT_TRUE(host.rememberSelectedMeasureInterval());
    host.clear();

    host.open(notation);
    ASSERT_TRUE(host.captureStaffMeasureRhythm(at->canvasPos().x() * 2.0, staff.center().y() * 2.0));
    host.setReleasePhase();
    EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{a}, SelectType::SINGLE, 0))
    .WillOnce([&]() { score->select(a, SelectType::SINGLE, 0); return muse::make_ret(muse::Ret::Code::Ok); });
    EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{b}, SelectType::RANGE, 0))
    .WillOnce([&]() { score->select(b, SelectType::RANGE, 0); return muse::make_ret(muse::Ret::Code::Ok); });
    EXPECT_TRUE(host.selectRememberedMeasureInterval());
    EXPECT_FALSE(host.selectRememberedMeasureInterval()); // Single use.
    EXPECT_EQ(score->selection().tickStart(), a->tick());
    EXPECT_EQ(score->selection().tickEnd(), b->endTick());
    EXPECT_EQ(undo->currentStateIndex(), 0u);

    // A chain of more than two ordinary presses cannot revive an old range.
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    ASSERT_TRUE(host.rememberSelectedMeasureInterval());
    score->select(start, SelectType::SINGLE, 0);
    host.open(notation);
    host.prepareMeasureIntervalPress(true);
    ASSERT_TRUE(host.rememberSelectedMeasureInterval());
    host.open(notation);
    host.prepareMeasureIntervalPress(true);
    EXPECT_FALSE(host.rememberSelectedMeasureInterval());

    score->selection().setRange(startSegment, inner, 0, 1);
    score->selection().updateSelectedElements();
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    ASSERT_TRUE(host.rememberSelectedMeasureInterval());
    score->select(start, SelectType::SINGLE, 0);
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    EXPECT_FALSE(host.rememberSelectedMeasureInterval()); // Too far/slow.

    // A click in the next measure must not project the earlier range, even
    // for a caller using the position-independent compatibility method.
    const auto* outside = b->nextMeasure();
    ASSERT_TRUE(outside && outside->first(SegmentType::ChordRest) && outside->system() && outside->system()->staff(0));
    const auto* outsideEntry = outside->first(SegmentType::ChordRest);
    const auto outsideStaffBox = outside->system()->staff(0)->bbox().translated(outside->system()->canvasPos());
    const qreal x = outsideEntry->canvasPos().x() * 2.0;
    const qreal y = outsideStaffBox.center().y() * 2.0;
    score->selection().setRange(startSegment, inner, 0, 1);
    score->selection().updateSelectedElements();
    const auto originalStart = score->selection().tickStart();
    const auto originalEnd = score->selection().tickEnd();
    host.open(notation);
    host.prepareMeasureIntervalPress(false);
    EXPECT_FALSE(host.rememberSelectedMeasureIntervalAt(x, y));
    EXPECT_TRUE(score->selection().isRange());
    EXPECT_EQ(score->selection().tickStart(), originalStart);
    EXPECT_EQ(score->selection().tickEnd(), originalEnd);

    EXPECT_CALL(*interaction, select(::testing::_, ::testing::_, ::testing::_)).Times(0);
    ASSERT_TRUE(host.rememberSelectedMeasureInterval());
    ASSERT_TRUE(host.captureStaffMeasureRhythm(x, y));
    host.setReleasePhase();
    EXPECT_FALSE(host.selectRememberedMeasureInterval());
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(NotationAnchorsTests, StationaryCapturedChordMemberRemovalIsExactAndUndoable)
{
    auto* chord = start->chord();
    ASSERT_EQ(chord->notes().size(), 1u);
    auto* extra = Factory::createNote(chord);
    extra->setTrack(chord->track());
    extra->setNval(NoteVal(67), chord->tick());
    undo->transaction(muse::TranslatableString("undoableAction", "Fixture chord"), [&](Transaction&) {
        score->undoAddElement(extra);
    });
    ASSERT_EQ(chord->notes().size(), 2u);
    ASSERT_EQ(chord->findNote(67), extra);
    score->doLayout();
    auto& cursor = score->inputState();
    cursor.setNoteEntryMode(true);
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    cursor.setTrack(chord->track());
    cursor.moveInputPos(chord);
    cursor.setDuration(chord->durationType());
    cursor.setRest(false);
    cursor.setAccidentalType(AccidentalType::NONE);
    ON_CALL(*notation, isMaster()).WillByDefault(Return(true));
    const auto before = undo->currentStateIndex();
    const auto memberPitch = extra->pitch();
    const auto survivorPitch = start->pitch();
    const auto duration = chord->durationType();
    const auto endPitch = end->pitch();

    Note* hitNote = nullptr;
    ON_CALL(*interaction, hitElements(::testing::_, ::testing::_)).WillByDefault([&](const muse::PointF&, float) {
        return hitNote ? std::vector<EngravingItem*>{hitNote} : std::vector<EngravingItem*>{};
    });
    GestureHost host(view, config);
    const auto point = [](const Note* target) {
        const auto center = target->canvasBoundingRect().center();
        return QPointF(center.x() * 2.0, center.y() * 2.0);
    };
    const auto begin = [&](Note* target) {
        hitNote = target;
        host.open(notation);
        const auto p = point(target);
        QMouseEvent press(QEvent::MouseButtonPress, p, p, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        return host.beginVerticalNoteDrag(press.position().x(), press.position().y());
    };
    const auto finish = [&](Note* target) {
        hitNote = target;
        host.setReleasePhase();
        const auto p = point(target);
        QMouseEvent release(QEvent::MouseButtonRelease, p, p, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        return host.commitCapturedChordNoteRemoval(release.position().x(), release.position().y());
    };
    ASSERT_TRUE(begin(extra));
    EXPECT_FALSE(finish(end)); // Releasing on an adjacent entry must not delete either.
    EXPECT_FALSE(finish(extra)); // The captured operation is single-use, even on a refusal.
    ASSERT_TRUE(begin(end));
    EXPECT_FALSE(finish(end)); // Never delete the only note at an onset.
    ASSERT_TRUE(begin(extra));
    cursor.setTrack(chord->track() + 1);
    EXPECT_FALSE(finish(extra));
    cursor.setTrack(chord->track());
    ASSERT_TRUE(begin(extra));
    cursor.setNoteEntryMethod(NoteEntryMethod::REPITCH);
    EXPECT_FALSE(finish(extra));
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    ASSERT_TRUE(begin(extra));
    cursor.setDuration(TDuration(DurationType::V_WHOLE));
    EXPECT_FALSE(finish(extra));
    cursor.setDuration(duration);
    ASSERT_TRUE(begin(extra));
    cursor.setAccidentalType(AccidentalType::SHARP);
    EXPECT_FALSE(finish(extra));
    cursor.setAccidentalType(AccidentalType::NONE);
    EXPECT_EQ(undo->currentStateIndex(), before);
    ASSERT_EQ(chord->notes().size(), 2u);
    EXPECT_EQ(end->pitch(), endPitch);

    // The existing moved-gesture port still dispatches the native vertical drag
    // for the original captured head rather than the stationary removal port.
    bool dragging = false;
    ON_CALL(*interaction, isDragStarted()).WillByDefault([&]() { return dragging; });
    EXPECT_CALL(*interaction, startDrag(std::vector<EngravingItem*>{extra}, ::testing::_, ::testing::_))
    .WillOnce([&](const auto&, const auto&, const auto&) { dragging = true; });
    EXPECT_CALL(*interaction, drag(::testing::_, ::testing::_, DragMode::OnlyY));
    EXPECT_CALL(*interaction, endDrag()).WillOnce([&]() { dragging = false; });
    ASSERT_TRUE(begin(extra));
    host.setReleasePhase();
    const auto displaced = point(extra) + QPointF(0, extra->spatium() * 2.0);
    EXPECT_TRUE(host.commitVerticalNoteDrag(displaced.x(), displaced.y(), false));
    EXPECT_EQ(chord->notes().size(), 2u);
    EXPECT_EQ(undo->currentStateIndex(), before);

    score->select(extra, SelectType::SINGLE, chord->staffIdx());
    ASSERT_TRUE(begin(extra));
    ASSERT_TRUE(finish(extra));
    ASSERT_EQ(chord->notes().size(), 1u);
    EXPECT_EQ(chord->upNote(), start);
    EXPECT_EQ(start->pitch(), survivorPitch);
    EXPECT_EQ(chord->durationType(), duration);
    EXPECT_EQ(end->pitch(), endPitch);
    EXPECT_EQ(undo->currentStateIndex(), before + 1);
    EXPECT_FALSE(finish(start));
    ASSERT_TRUE(begin(start));
    EXPECT_FALSE(finish(start));
    EXPECT_EQ(undo->currentStateIndex(), before + 1);
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), before);
    ASSERT_EQ(chord->notes().size(), 2u);
    EXPECT_EQ(chord->findNote(memberPitch), extra);
    EXPECT_EQ(chord->durationType(), duration);
}

static void checkChordRetime(bool dotted)
{
    const auto score = std::unique_ptr<MasterScore>(ScoreRW::readScore(
        muse::String::fromUtf8(dotted ? engraving_tests_DATA_ROOT "/../../../reprise/tests/fixtures/dotted-chord.mscx"
                                     : engraving_tests_DATA_ROOT "/../../../reprise/tests/fixtures/audition-multitrack.mscx"), true));
    ASSERT_TRUE(score && score->nstaves() == (dotted ? 2 : 6));
    auto* first = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(first && first->element(0) && first->element(0)->isChord()
        && first->element(1) && first->element(VOICES));
    auto* chord = toChord(first->element(0));
    auto* otherVoice = toChordRest(first->element(1));
    auto* otherStaff = toChordRest(first->element(VOICES));
    auto* following = first->next(SegmentType::ChordRest)->cr(0);
    ASSERT_TRUE(following && following->isChord());
    const auto originalOnset = chord->tick();
    const auto originalDuration = chord->durationType();
    const auto originalFollowing = following->tick();
    const auto otherVoiceDuration = otherVoice->durationType();
    const auto otherStaffDuration = otherStaff->durationType();
    const auto followingPitch = toChord(following)->upNote()->pitch();
    struct ScopedNotationConfiguration {
        const std::string module = "reprise-native-retime-test";
        bool ownsExport = false;
        ScopedNotationConfiguration()
        {
            auto* ioc = muse::modularity::globalIoc();
            if (!ioc->resolve<INotationConfiguration>(module)) {
                ioc->registerExport<INotationConfiguration>(module, std::make_shared<NiceMock<NotationConfigurationMock>>());
                ownsExport = true;
            }
        }
        ~ScopedNotationConfiguration()
        {
            if (ownsExport) muse::modularity::globalIoc()->unregister<INotationConfiguration>(module);
        }
    } configuration;
    auto notation = std::make_shared<Notation>(nullptr, score->iocContext(), score.get());
    const auto undo = notation->undoStack();
    ASSERT_TRUE(undo && notation->interaction());
    auto* low = chord->downNote();
    auto* high = chord->upNote();
    if (dotted) {
        ASSERT_EQ(originalDuration.fraction(), Fraction(3, 8));
        ASSERT_EQ(originalFollowing, Fraction(3, 8));
        ASSERT_EQ(low->pitch(), 60);
        ASSERT_EQ(high->pitch(), 67);
    } else {
        high = Factory::createNote(chord);
        high->setTrack(chord->track());
        high->setNval(NoteVal(low->pitch() + 2), chord->tick());
        undo->transaction(muse::TranslatableString("undoableAction", "Fixture displaced second"), [&](Transaction&) {
            score->undoAddElement(high);
        });
    }
    score->doLayout();
    ASSERT_EQ(chord->notes().size(), 2u);
    ASSERT_NE(low->line(), high->line());
    if (!dotted) {
        ASSERT_GT(std::abs(low->canvasBoundingRect().center().x() - high->canvasBoundingRect().center().x()), chord->spatium() * 0.1);
    }
    const int lowPitch = low->pitch(), highPitch = high->pitch();
    const int lowTpc = low->tpc(), highTpc = high->tpc();
    const auto before = undo->currentStateIndex();
    NiceMock<ControlledViewMock> view;
    NiceMock<NotationConfigurationMock> config;
    ON_CALL(view, notationInteraction()).WillByDefault(Return(notation->interaction()));
    ON_CALL(view, currentScaling()).WillByDefault(Return(2.0));
    ON_CALL(view, toLogical(::testing::A<const QPointF&>())).WillByDefault([](const QPointF& p) {
        return muse::PointF(p.x() * 0.5, p.y() * 0.5);
    });
    GestureHost host(view, config);
    auto& cursor = score->inputState();
    for (auto* note : { low, high }) {
        // Put the caret on a later note to expose accidental re-targeting.
        score->select(toChord(following)->upNote(), SelectType::SINGLE, following->staffIdx());
        cursor.setNoteEntryMode(true);
        cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
        cursor.setDuration(TDuration(DurationType::V_EIGHTH));
        cursor.setRest(false);
        cursor.setAccidentalType(AccidentalType::NONE);
        const auto printedHead = note->canvasBoundingRect().center();
        const auto actualHits = notation->interaction()->hitElements(printedHead, 0.5f);
        ASSERT_EQ(NotationAnchors::findExactNotehead(*score, printedHead, actualHits, cursor.voice()), note);
        // Even when a native hit list omits the note, the real layout gives the
        // same exact printed head and onset rather than an insertion segment.
        ASSERT_EQ(NotationAnchors::findExactNotehead(*score, printedHead, {}, cursor.voice()), note);
        const QPointF screen(printedHead.x() * 2.0, printedHead.y() * 2.0);
        QMouseEvent press(QEvent::MouseButtonPress, screen, screen, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QMouseEvent release(QEvent::MouseButtonRelease, screen, screen, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        host.open(notation);
        ASSERT_TRUE(host.beginVerticalNoteDrag(press.position().x(), press.position().y()));
        host.setReleasePhase();
        ASSERT_TRUE(host.commitVerticalNoteDrag(release.position().x(), release.position().y(), true));
        EXPECT_EQ(chord->tick(), originalOnset);
        EXPECT_EQ(chord->durationType(), TDuration(DurationType::V_EIGHTH));
        ASSERT_EQ(chord->notes().size(), 2u);
        EXPECT_EQ(low->pitch(), lowPitch);
        EXPECT_EQ(high->pitch(), highPitch);
        EXPECT_EQ(low->tpc(), lowTpc);
        EXPECT_EQ(high->tpc(), highTpc);
        Fraction restTick = originalOnset + Fraction(1, 8);
        while (restTick < originalFollowing) {
            auto* segment = score->tick2segment(restTick, false, SegmentType::ChordRest);
            ASSERT_TRUE(segment && segment->element(0) && segment->element(0)->isRest());
            ASSERT_GT(segment->cr(0)->ticks(), Fraction(0, 1));
            restTick += segment->cr(0)->ticks();
        }
        EXPECT_EQ(restTick, originalFollowing);
        if (dotted) {
            EXPECT_EQ(following->ticks(), Fraction(1, 2));
            const auto* last = score->tick2segment(Fraction(7, 8), false, SegmentType::ChordRest);
            ASSERT_TRUE(last && last->element(0) && last->element(0)->isChord());
            EXPECT_EQ(toChord(last->element(0))->upNote()->pitch(), 65);
            EXPECT_EQ(toChord(last->element(0))->ticks(), Fraction(1, 8));
        }
        EXPECT_EQ(following->tick(), originalFollowing);
        EXPECT_EQ(toChord(following)->upNote()->pitch(), followingPitch);
        EXPECT_EQ(otherVoice->durationType(), otherVoiceDuration);
        EXPECT_EQ(otherStaff->durationType(), otherStaffDuration);
        EXPECT_EQ(otherVoice->tick(), originalOnset);
        EXPECT_EQ(otherStaff->tick(), originalOnset);
        EXPECT_EQ(cursor.track(), chord->track());
        EXPECT_EQ(cursor.segment(), chord->segment());
        EXPECT_EQ(cursor.accidentalType(), AccidentalType::NONE);
        EXPECT_EQ(undo->currentStateIndex(), before + 1);
        undo->undo(nullptr);
        score->doLayout();
        EXPECT_EQ(chord->durationType(), originalDuration);
        EXPECT_EQ(undo->currentStateIndex(), before);
        EXPECT_FALSE(score->tick2segment(originalOnset + Fraction(1, 8), false, SegmentType::ChordRest));
    }
    // Outside printed heads the edit hook admits no capture: an ordinary new
    // pitch at another staff height still belongs to native note entry.
    cursor.setNoteEntryMode(true);
    cursor.setNoteEntryMethod(NoteEntryMethod::BY_NOTE_NAME);
    cursor.setTrack(chord->track());
    cursor.setSegment(chord->segment());
    cursor.setDuration(originalDuration);
    if (dotted) {
        cursor.setDuration(TDuration(DurationType::V_EIGHTH));
        const auto middle = (low->canvasBoundingRect().center() + high->canvasBoundingRect().center()) * 0.5;
        EXPECT_EQ(NotationAnchors::findExactNotehead(*score, middle, notation->interaction()->hitElements(middle, 0.5f),
                                                     cursor.voice()), nullptr);
        host.open(notation);
        EXPECT_FALSE(host.beginVerticalNoteDrag(middle.x() * 2.0, middle.y() * 2.0));
        EXPECT_EQ(undo->currentStateIndex(), before);
    }
    const auto point = muse::PointF(chord->segment()->canvasPos().x(), high->canvasBoundingRect().center().y() - chord->spatium() * 2.0);
    EXPECT_EQ(NotationAnchors::findExactNotehead(*score, point, notation->interaction()->hitElements(point, 0.5f), cursor.voice()), nullptr);
    host.open(notation);
    EXPECT_FALSE(host.beginVerticalNoteDrag(point.x() * 2.0, point.y() * 2.0));
    EXPECT_EQ(undo->currentStateIndex(), before);
}

TEST(ExactHeadDurationTests, DisplacedSecondsRetimeWholeChordAtCapturedOnset)
{
    checkChordRetime(false);
}

TEST(ExactHeadDurationTests, DottedQuarterToEighthPreservesHalfAndEighthOnsets)
{
    checkChordRetime(true);
}

TEST_F(NotationAnchorsTests, DurationHandoffSwitchesInputMethodWithoutEditingSelectedNote)
{
    ASSERT_TRUE(start && end);
    auto& cursor = score->inputState();
    cursor.setTrack(start->track());
    cursor.moveInputPos(start->chord());
    cursor.setNoteEntryMethod(NoteEntryMethod::REPITCH);
    cursor.setNoteEntryMode(true);
    cursor.setDuration(TDuration(DurationType::V_EIGHTH));
    cursor.setDots(1);
    cursor.setRest(true);
    score->select(start, SelectType::SINGLE, start->staffIdx());
    NotationNoteInput input(&source, interaction.get(), undo, {});
    const auto initialSegment = cursor.segment();
    const auto initialTrack = cursor.track();
    const auto initialDuration = cursor.duration();
    const auto selected = score->selection().elements();
    const auto written = start->chord()->durationType();
    const int pitch = start->pitch();
    const auto undoIndex = undo->currentStateIndex();
    const auto editRevision = score->undoStack()->editRevision();
    const auto quarter = preparedDurationFromId(QStringLiteral("quarter"));
    ASSERT_TRUE(quarter);
    EXPECT_FALSE(preparedDurationFromId(QStringLiteral("unknown")));
    EXPECT_TRUE(prepareDurationAfterMethodSwitch(input, NoteEntryMethod::REPITCH, *quarter, false));
    EXPECT_EQ(cursor.noteEntryMethod(), NoteEntryMethod::REPITCH);
    EXPECT_EQ(cursor.duration(), initialDuration);
    EXPECT_TRUE(prepareDurationAfterMethodSwitch(input, NoteEntryMethod::REPITCH, *quarter, true));
    EXPECT_EQ(cursor.noteEntryMethod(), NoteEntryMethod::BY_NOTE_NAME);
    EXPECT_EQ(cursor.duration(), TDuration(DurationType::V_QUARTER));
    EXPECT_FALSE(cursor.rest());
    EXPECT_EQ(cursor.segment(), initialSegment);
    EXPECT_EQ(cursor.track(), initialTrack);
    EXPECT_EQ(score->selection().elements(), selected);
    EXPECT_EQ(start->chord()->durationType(), written);
    EXPECT_EQ(start->pitch(), pitch);
    EXPECT_EQ(undo->currentStateIndex(), undoIndex);
    EXPECT_EQ(score->undoStack()->editRevision(), editRevision);
    EXPECT_FALSE(prepareDurationAfterMethodSwitch(input, NoteEntryMethod::REPITCH, *quarter, true));
    // Toolbar's whole-note command uses the same native state-only transition.
    cursor.setNoteEntryMethod(NoteEntryMethod::REPITCH);
    const auto whole = preparedDurationFromId(QStringLiteral("whole"));
    ASSERT_TRUE(whole);
    EXPECT_TRUE(prepareDurationAfterMethodSwitch(input, NoteEntryMethod::REPITCH, *whole, true));
    EXPECT_EQ(cursor.duration(), TDuration(DurationType::V_WHOLE));
    EXPECT_EQ(start->chord()->durationType(), written);
    EXPECT_EQ(undo->currentStateIndex(), undoIndex);
}

TEST_F(NotationAnchorsTests, ColumnHitUsesPrintedHeadAndBoundedTolerance)
{
    ASSERT_TRUE(start && end && score->firstMeasure()->system());
    const auto staff = score->firstMeasure()->system()->staff(0)->bbox().translated(score->firstMeasure()->system()->canvasPos());
    const double x1 = start->canvasBoundingRect().center().x();
    const double x2 = end->canvasBoundingRect().center().x();
    ASSERT_GT(x2, x1);
    const double offset = std::min(start->spatium() * 0.6, (x2 - x1) * 0.2);
    ASSERT_GT(offset, 0.0);
    for (const auto* note : {start, end}) {
        for (const double dx : {-offset, 0.0, offset}) {
            const QPointF at((note->canvasBoundingRect().center().x() + dx) * 2.0, staff.center().y() * 2.0);
            const auto anchor = anchors.hitChordAtInputColumn(at, 0, 1.5);
            ASSERT_TRUE(anchor);
            EXPECT_EQ(anchors.resolveRhythm(*anchor), note->chord());
            const auto preview = NotationAnchors::findChordAtInputColumn(*score, muse::PointF(at.x() * 0.5, at.y() * 0.5), 0, 1.5);
            ASSERT_TRUE(preview);
            EXPECT_EQ(preview->chord, anchors.resolveRhythm(*anchor));
            EXPECT_DOUBLE_EQ(preview->centerX, note->canvasBoundingRect().center().x());
        }
    }
    for (const double x : {(x1 + x2) * 0.5 - offset * 0.1, (x1 + x2) * 0.5, (x1 + x2) * 0.5 + offset * 0.1}) {
        const auto preview = NotationAnchors::findChordAtInputColumn(*score, muse::PointF(x, staff.center().y()), 0, 1.5);
        const auto press = anchors.hitChordAtInputColumn(QPointF(x * 2.0, staff.center().y() * 2.0), 0, 1.5);
        ASSERT_EQ(bool(preview), bool(press));
        if (preview) {
            EXPECT_EQ(preview->chord, anchors.resolveRhythm(*press));
            EXPECT_TRUE(preview->centerX == x1 || preview->centerX == x2);
        }
    }
    EXPECT_FALSE(NotationAnchors::findChordAtInputColumn(*score, muse::PointF(-100000, -100000), 0, 1.5));
    EXPECT_FALSE(anchors.hitChordAtInputColumn(QPointF(-100000, -100000), 0, 1.5));
    EXPECT_FALSE(anchors.hitChordAtInputColumn(QPointF(x1 * 2.0, staff.center().y() * 2.0), 0, 100.0));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

TEST_F(NotationAnchorsTests, PointerStaffPreviewUsesNearestStaffAndNativePitchGeometry)
{
    // Piano grand staff plus four independent instruments; preview never
    // changes the cursor, score, duration or undo state.
    const auto multitrack = std::unique_ptr<MasterScore>(ScoreRW::readScore(
        muse::String::fromUtf8(engraving_tests_DATA_ROOT "/../../../reprise/tests/fixtures/audition-multitrack.mscx"), true));
    ASSERT_TRUE(multitrack && multitrack->nstaves() == 6);
    auto* measure = multitrack->firstMeasure();
    ASSERT_TRUE(measure && measure->system());
    const auto* system = measure->system();
    auto* segment = measure->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    auto& cursor = multitrack->inputState();
    cursor.setTrack(0);
    cursor.moveInputPos(segment);
    cursor.setNoteEntryMode(true);
    const auto originalTrack = cursor.track();
    const auto originalSegment = cursor.segment();
    const auto originalDuration = cursor.duration();
    const auto originalRevision = multitrack->undoStack()->editRevision();
    for (staff_idx_t i = 0; i < multitrack->nstaves(); ++i) {
        const auto staff = system->staff(i)->bbox().translated(system->canvasPos());
        for (const double y : {staff.center().y(), staff.top() - staff.height() * 0.2,
                               staff.bottom() + staff.height() * 0.2}) {
            const muse::PointF point(segment->canvasPos().x(), y);
            staff_idx_t hit = muse::nidx;
            ASSERT_TRUE(multitrack->pos2measure(point, &hit, nullptr, nullptr, nullptr));
            Position resolved;
            ASSERT_TRUE(inputPositionAtPointer(*multitrack, &resolved, point, 0));
            EXPECT_EQ(resolved.staffIdx, hit);
            const auto* entry = segment->element(hit * VOICES);
            if (entry && entry->isChord()) {
                const auto* chord = toChord(entry);
                const auto* note = chord->upNote();
                const auto preview = NotationAnchors::findChordAtInputColumn(*multitrack,
                    muse::PointF(note->canvasBoundingRect().center().x(), y), 0, 2.25);
                ASSERT_TRUE(preview);
                EXPECT_EQ(preview->chord, chord);
                EXPECT_DOUBLE_EQ(preview->centerX, note->canvasBoundingRect().center().x());
            }
            EXPECT_EQ(cursor.track(), originalTrack);
            EXPECT_EQ(cursor.segment(), originalSegment);
            EXPECT_EQ(cursor.duration(), originalDuration);
            EXPECT_EQ(multitrack->undoStack()->editRevision(), originalRevision);
            // Native entry with the selected target staff must snap to the
            // same line and segment, even when the preview is off the staff.
            cursor.setTrack(hit * VOICES);
            if (auto* entry = resolved.segment->element(hit * VOICES)) {
                ASSERT_TRUE(entry->isChordRest());
                cursor.moveInputPos(toChordRest(entry));
            }
            Position native;
            ASSERT_TRUE(multitrack->getPosition(&native, point, 0));
            EXPECT_EQ(native.staffIdx, resolved.staffIdx);
            EXPECT_EQ(native.line, resolved.line);
            EXPECT_EQ(native.pos.y(), resolved.pos.y());
            cursor.setTrack(originalTrack);
            if (originalSegment && originalSegment->element(originalTrack)) {
                cursor.moveInputPos(originalSegment);
            }
        }
    }
}

TEST_F(NotationAnchorsTests, ScrubUsesNativeOnsetHitAndRevokesItWhenTheViewChanges)
{
    const auto* first = score->firstMeasure();
    ASSERT_TRUE(first && first->system());
    const auto* system = first->system();
    const auto* systemStaff = system->staff(0);
    ASSERT_TRUE(systemStaff);
    const auto rect = systemStaff->bbox().translated(system->canvasPos());
    const auto* s1 = first->first(SegmentType::ChordRest);
    const auto* s2 = s1 ? s1->next(SegmentType::ChordRest) : nullptr;
    ASSERT_TRUE(s1 && s2);
    const auto at = [&](const Segment& segment) {
        return QPointF(segment.canvasPos().x() * 2.0, rect.center().y() * 2.0);
    };
    const auto anchor1 = anchors.hitOnset(at(*s1));
    const auto anchor2 = anchors.hitOnset(at(*s2));
    ASSERT_TRUE(anchor1 && anchor2);
    EXPECT_EQ(anchor1->staff(), staff_idx_t(0));
    EXPECT_EQ(anchor1->tick(), s1->tick());
    EXPECT_EQ(anchors.resolveOnset(*anchor1), s1);
    EXPECT_EQ(anchors.resolveOnset(*anchor2), s2);
    EXPECT_FALSE(anchors.hitOnset(QPointF(-100000, -100000)));
    EXPECT_TRUE(score->selection().isNone());

    ON_CALL(view, notationInteraction()).WillByDefault(Return(nullptr));
    EXPECT_FALSE(anchors.resolveOnset(*anchor1));
    ON_CALL(view, notationInteraction()).WillByDefault(Return(interaction));
    anchors.clear();
    anchors.begin(notation);
    EXPECT_FALSE(anchors.resolveOnset(*anchor1));
    EXPECT_EQ(undo->currentStateIndex(), 0u);
}

class QtScopedToolFixture final : public PointerTool
{
public:
    QtScopedToolFixture(QJSEngine& engine, QJSValue callbacks, GestureHost& host, const INotationPtr& notation,
                        const QString& option = {})
        : m_callbacks(std::move(callbacks)), m_host(host), m_notation(notation), m_option(option)
    {
        QJSEngine::setObjectOwnership(&host, QJSEngine::CppOwnership);
        m_api = engine.newQObject(&host);
    }

    bool begin(const QMouseEvent& event) override
    {
        m_host.open(m_notation);
        return pointerCallback(QStringLiteral("begin"), event).toBool();
    }

    void move(const QMouseEvent& event) override { pointerCallback(QStringLiteral("move"), event); }
    void finish(const QMouseEvent& event) override
    {
        m_host.setReleasePhase();
        pointerCallback(QStringLiteral("finish"), event);
        m_host.clear();
    }
    void cancel() override { m_host.clear(); }
    void resetInputState() override { m_callbacks.property(QStringLiteral("inputReset")).call(); }

    bool key(const QKeyEvent& event) override
    {
        const auto key = normalizeScopedKeyEvent(event);
        return key && m_callbacks.property(QStringLiteral("key")).call(
            { key->phase, key->key, key->plain, key->keypad, key->repeat, m_api }).toBool();
    }

private:
    QJSValue pointerCallback(const QString& name, const QMouseEvent& event)
    {
        const QString modifier = event.modifiers() == Qt::ShiftModifier ? QStringLiteral("shift") : QStringLiteral("plain");
        const auto value = m_callbacks.property(name).call({m_api, event.position().x(), event.position().y(),
                                                            event.type() == QEvent::MouseButtonDblClick, m_option, modifier});
        EXPECT_FALSE(value.isError()) << value.toString().toStdString();
        return value;
    }

    QJSValue m_callbacks;
    QJSValue m_api;
    GestureHost& m_host;
    INotationPtr m_notation;
    QString m_option;
};

TEST_F(NotationAnchorsTests, SmartShapeQtExactExistingShapeWinsOverOverlappingNoteWithoutUndo)
{
    // Use real shape containment and real notation writes, with a controlled
    // visual stack returned by the mock notation interaction.
    const auto from = hit(start, 100);
    const auto to = hit(end, 200);
    ASSERT_TRUE(from && to);
    ASSERT_TRUE(anchors.addSpan(NotationAnchors::SpanKind::Crescendo, *from, *to));
    ASSERT_EQ(score->spanner().size(), 1u);
    auto* hairpin = toHairpin(score->spanner().cbegin()->second);
    ASSERT_TRUE(hairpin);
    std::unique_ptr<LineSegment> shapeProxy(hairpin->createLineSegment());
    ASSERT_TRUE(shapeProxy && shapeProxy->isHairpinSegment());
    const auto logicalClick = start->canvasPos();
    const QPointF viewClick(logicalClick.x() * 2.0, logicalClick.y() * 2.0);
    const auto localClick = logicalClick - shapeProxy->canvasPos();
    shapeProxy->setbbox(muse::RectF(localClick.x() - 1, localClick.y() - 1, 2, 2));
    const auto before = undo->currentStateIndex();

    QJSEngine engine;
    auto registry = engine.newObject();
    engine.globalObject().setProperty(QStringLiteral("modules"), registry);
    ASSERT_FALSE(engine.evaluate(QStringLiteral("function require(key) { return modules[key]; }")).isError());
    const auto load = [&](const QString& name) -> QJSValue {
        QFile file(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/") + name);
        if (!file.open(QIODevice::ReadOnly)) return {};
        return engine.evaluate(QStringLiteral("(function(){let exports = {};\n") + QString::fromUtf8(file.readAll())
                               + QStringLiteral("\nreturn exports;})()"), file.fileName());
    };
    const auto catalog = load(QStringLiteral("catalog.js"));
    ASSERT_TRUE(catalog.isObject() && !catalog.isError());
    registry.setProperty(QStringLiteral("./catalog.js"), catalog);
    const auto gesture = load(QStringLiteral("gesture.js"));
    ASSERT_TRUE(gesture.property(QStringLiteral("begin")).isCallable()) << gesture.toString().toStdString();

    GestureHost host(view, config);
    PointerToolRouter router;
    router.setTool(std::make_shared<QtScopedToolFixture>(engine, gesture, host, notation, QStringLiteral("slur")));
    const auto click = [&](QEvent::Type phase, Qt::MouseButtons buttons) {
        QMouseEvent event(phase, viewClick, viewClick, Qt::LeftButton, buttons, Qt::NoModifier);
        return router.handleEvent(event, true);
    };

    // A precise click on an existing shape must reach native routing, both
    // alone and when a note is underneath it. No broad rhythm hit is queried.
    EXPECT_CALL(*interaction, hitElements(logicalClick, 4.5f)).Times(0);
    EXPECT_CALL(*interaction, hitElements(logicalClick, 1.5f))
    .WillOnce(Return(std::vector<EngravingItem*> { shapeProxy.get() }))
    .WillOnce(Return(std::vector<EngravingItem*> { start, shapeProxy.get() }));
    for (const bool withNativeFirstClick : {false, true}) {
        if (withNativeFirstClick) {
            // An already selected, movable mark lets its ordinary press and
            // release through. The full sequence must preserve that routing.
            shapeProxy->setSelected(true);
            ASSERT_TRUE(shapeProxy->isMovable());
            EXPECT_CALL(*interaction, hitElement(logicalClick, 1.5f)).WillOnce(Return(shapeProxy.get()));
            EXPECT_FALSE(click(QEvent::MouseButtonPress, Qt::LeftButton));
            EXPECT_FALSE(click(QEvent::MouseButtonRelease, Qt::NoButton));
        }
        EXPECT_FALSE(click(QEvent::MouseButtonDblClick, Qt::LeftButton));
        EXPECT_FALSE(click(QEvent::MouseButtonRelease, Qt::NoButton));
        EXPECT_EQ(undo->currentStateIndex(), before);
        EXPECT_EQ(score->spanner().size(), 1u);
    }
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(interaction.get()));

    // The existing shape can also appear in the small proximity hit list
    // without covering the point. Normal note insertion must still work.
    shapeProxy->setbbox(muse::RectF(localClick.x() + 0.1, localClick.y() - 1, 2, 2));
    EXPECT_CALL(*interaction, hitElements(logicalClick, 1.5f))
    .WillOnce(Return(std::vector<EngravingItem*> { shapeProxy.get() }));
    EXPECT_CALL(*interaction, hitElements(logicalClick, 4.5f))
    .WillOnce(Return(std::vector<EngravingItem*> { start, shapeProxy.get() }));
    ASSERT_TRUE(click(QEvent::MouseButtonDblClick, Qt::LeftButton));
    EXPECT_TRUE(click(QEvent::MouseButtonRelease, Qt::NoButton));
    EXPECT_EQ(undo->currentStateIndex(), before + 1);
    EXPECT_EQ(score->spanner().size(), 2u);
    undo->undo(nullptr);
    EXPECT_EQ(score->spanner().size(), 1u);
    EXPECT_EQ(score->spanner().cbegin()->second, hairpin);
}

TEST_F(NotationAnchorsTests, ScopedMetaToolsQtHoldAndClickUsesConfiguredArticulationAndNativeUndo)
{
    QJSEngine engine;
    auto registry = engine.newObject();
    engine.globalObject().setProperty(QStringLiteral("modules"), registry);
    ASSERT_FALSE(engine.evaluate(QStringLiteral("function require(key) { return modules[key]; }")).isError());
    const auto load = [&](const QString& name) -> QJSValue {
        QFile file(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../metatools/") + name);
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        const auto body = QString::fromUtf8(file.readAll());
        return engine.evaluate(QStringLiteral("(function(){let exports = {};\n") + body
                               + QStringLiteral("\nreturn exports;})()"), file.fileName());
    };
    for (const auto& module : { QStringLiteral("./policy.js"), QStringLiteral("./gesture.js") }) {
        const auto exports = load(module.mid(2));
        ASSERT_TRUE(exports.isObject() && !exports.isError()) << module.toStdString()
            << ':' << exports.property(QStringLiteral("lineNumber")).toInt() << ": " << exports.toString().toStdString();
        registry.setProperty(module, exports);
    }
    const auto articulations = load(QStringLiteral("articulations.js"));
    const auto expressions = load(QStringLiteral("expressions.js"));
    ASSERT_TRUE(articulations.property(QStringLiteral("key")).isCallable());
    ASSERT_TRUE(expressions.property(QStringLiteral("key")).isCallable());

    QTemporaryDir settings;
    ASSERT_TRUE(settings.isValid());
    const auto path = settings.filePath(QStringLiteral("metatools.ini"));
    ScopedBundleSettings store(path);
    ASSERT_TRUE(store.compareAndSet(store.read().value(QStringLiteral("revision")).toString(),
                                    { { QStringLiteral("A:U"), QStringLiteral("S") },
                                      { QStringLiteral("finaleBehaviors"), QVariantMap{
                                          { QStringLiteral("filteredMarkSelection"), false } } } }));
    GestureHost host(view, config);
    // This test checks the original per-click native Undo path with the
    // rectangle preference off; multi-note completion has separate tests.
    host.configureStorage(path, path);

    PointerToolRouter router;
    const auto key = [&](QEvent::Type phase) {
        QKeyEvent event(phase, Qt::Key_U, Qt::NoModifier, QStringLiteral("u"));
        return router.handleEvent(event, true);
    };
    const auto click = [&](QEvent::Type phase, Qt::MouseButtons buttons) {
        QMouseEvent event(phase, QPointF(100, 80), QPointF(100, 80), Qt::LeftButton, buttons, Qt::NoModifier);
        return router.handleEvent(event, true);
    };
    const auto toolFor = [&](const QJSValue& callbacks) {
        return std::make_shared<QtScopedToolFixture>(engine, callbacks, host, notation);
    };

    // Native routing when the assigned key is outside the active context.
    router.setTool(toolFor(expressions));
    EXPECT_FALSE(key(QEvent::ShortcutOverride));
    EXPECT_FALSE(key(QEvent::KeyPress));
    EXPECT_FALSE(click(QEvent::MouseButtonPress, Qt::LeftButton));
    EXPECT_FALSE(click(QEvent::MouseButtonRelease, Qt::NoButton));
    EXPECT_FALSE(key(QEvent::KeyRelease));

    Note* destination = nullptr;
    EXPECT_CALL(*interaction, hitElement(muse::PointF(50, 40), 2.0f)).WillOnce(Return(start));
    EXPECT_CALL(*interaction, select(std::vector<EngravingItem*> { start }, SelectType::REPLACE, start->staffIdx()))
    .WillOnce([&](const std::vector<EngravingItem*>& targets, SelectType, staff_idx_t) {
        destination = toNote(targets.front());
        return muse::make_ok();
    });
    // Geometry and selection are mocked; the score mutation still travels
    // through the engraving Note's own palette/drop and native Undo path.
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, Qt::KeyboardModifiers(Qt::NoModifier)))
    .WillOnce([&](EngravingItem* marking, Qt::KeyboardModifiers) {
        if (!destination || !marking->isArticulation()) {
            return false;
        }
        EXPECT_EQ(toArticulation(marking)->symId(), SymId::articStaccatoAbove);
        EditData drop;
        drop.dropElement = marking;
        drop.track = destination->track();
        if (!destination->acceptDrop(drop)) {
            return false;
        }
        drop.dropElement = marking->clone();
        undo->transaction(muse::TranslatableString("undoableAction", "Fixture palette drop"), [&](Transaction& tx) {
            destination->drop(tx, drop);
        });
        return true;
    });

    const auto marks = start->chord()->articulations().size();
    router.setTool(toolFor(articulations));
    ASSERT_TRUE(key(QEvent::ShortcutOverride));
    ASSERT_TRUE(key(QEvent::KeyPress));
    ASSERT_TRUE(click(QEvent::MouseButtonPress, Qt::LeftButton));
    ASSERT_TRUE(click(QEvent::MouseButtonRelease, Qt::NoButton));
    ASSERT_TRUE(key(QEvent::KeyRelease));
    ASSERT_EQ(start->chord()->articulations().size(), marks + 1);
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    // Once the key is released, unassigned clicks remain native.
    EXPECT_FALSE(click(QEvent::MouseButtonPress, Qt::LeftButton));
    undo->undo(nullptr);
    EXPECT_EQ(start->chord()->articulations().size(), marks);

    ASSERT_TRUE(key(QEvent::KeyPress));
    router.setTool(nullptr);
    EXPECT_FALSE(click(QEvent::MouseButtonPress, Qt::LeftButton));
    EXPECT_FALSE(key(QEvent::KeyRelease));
    EXPECT_EQ(start->chord()->articulations().size(), marks);
}

TEST_F(NotationAnchorsTests, ScopedMetaToolsQtShiftClicksAccumulateOnlyExistingMarks)
{
    QJSEngine engine;
    auto registry = engine.newObject();
    engine.globalObject().setProperty(QStringLiteral("modules"), registry);
    ASSERT_FALSE(engine.evaluate(QStringLiteral("function require(key) { return modules[key]; }")).isError());
    const auto load = [&](const QString& name) -> QJSValue {
        QFile file(QStringLiteral(reprise_bridge_tests_DATA_ROOT "/../metatools/") + name);
        if (!file.open(QIODevice::ReadOnly)) return {};
        return engine.evaluate(QStringLiteral("(function(){let exports = {};\n") + QString::fromUtf8(file.readAll())
                               + QStringLiteral("\nreturn exports;})()"), file.fileName());
    };
    for (const auto& module : { QStringLiteral("./policy.js"), QStringLiteral("./gesture.js") }) {
        const auto exports = load(module.mid(2));
        ASSERT_TRUE(exports.isObject() && !exports.isError()) << exports.toString().toStdString();
        registry.setProperty(module, exports);
    }
    const auto articulations = load(QStringLiteral("articulations.js"));
    ASSERT_TRUE(articulations.property(QStringLiteral("begin")).isCallable());
    ASSERT_TRUE(articulations.property(QStringLiteral("finish")).isCallable());

    const auto addMark = [&](Note* note, SymId id) {
        auto* mark = Factory::createArticulation(score->dummy());
        mark->setSymId(id);
        mark->setOwnershipParent(note->chord());
        mark->setTrack(note->track());
        score->undoAddElement(mark);
        return mark;
    };
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture markings"));
    auto* a = addMark(start, SymId::articStaccatoAbove);
    auto* b = addMark(end, SymId::articTenutoAbove);
    undo->commitChanges();
    score->deselectAll();
    ASSERT_TRUE(b->isMovable());
    const auto undoIndex = undo->currentStateIndex();
    const auto countA = start->chord()->articulations().size();
    const auto countB = end->chord()->articulations().size();
    const int pitchA = start->pitch();
    const int pitchB = end->pitch();

    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    std::vector<EngravingItem*> selected;
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(selected));
    ON_CALL(*selection, isRange()).WillByDefault(Return(false));
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, ::testing::_)).Times(0);
    EXPECT_CALL(*interaction, clearSelection()).Times(0);

    GestureHost host(view, config);
    PointerToolRouter router;
    router.setTool(std::make_shared<QtScopedToolFixture>(engine, articulations, host, notation));
    ASSERT_FALSE(score->pages().empty());
    const auto* page = score->pages().front();
    const auto point = page->pos() + page->ldata()->bbox().center();
    // Geometry is mocked; all four target classes lie within the laid-out page.
    const QPointF screen(point.x() * 2, point.y() * 2);
    const auto click = [&](EngravingItem* hit, Qt::KeyboardModifiers mods) {
        EXPECT_CALL(*interaction, hitElement(point, 1.5f)).Times(::testing::AtLeast(2)).WillRepeatedly(Return(hit));
        QMouseEvent press(QEvent::MouseButtonPress, screen, screen, Qt::LeftButton, Qt::LeftButton, mods);
        QMouseEvent release(QEvent::MouseButtonRelease, screen, screen, Qt::LeftButton, Qt::NoButton, mods);
        ASSERT_TRUE(router.handleEvent(press, true));
        EXPECT_TRUE(router.handleEvent(release, true));
    };

    const std::vector<EngravingItem*> both{a, b};
    {
        ::testing::InSequence order;
        const auto record = [&](const std::vector<EngravingItem*>& marks, SelectType, staff_idx_t staff) {
            selected = marks;
            score->deselectAll();
            score->select(marks, SelectType::ADD, staff);
            return muse::make_ok();
        };
        EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{a}, SelectType::REPLACE, a->staffIdx())).WillOnce(record);
        EXPECT_CALL(*interaction, select(both, SelectType::REPLACE, b->staffIdx())).Times(2).WillRepeatedly(record);
    }

    click(a, Qt::NoModifier);
    EXPECT_EQ(selected, (std::vector<EngravingItem*>{a}));
    click(b, Qt::ShiftModifier);
    EXPECT_EQ(selected, both);
    ASSERT_TRUE(b->selected());
    // An already-selected movable mark must not hand Shift+click back to the native drag path.
    click(b, Qt::ShiftModifier);
    EXPECT_EQ(selected, both);
    click(start, Qt::ShiftModifier);
    EXPECT_EQ(selected, both);
    click(nullptr, Qt::ShiftModifier);
    EXPECT_EQ(selected, both);
    EXPECT_EQ(start->chord()->articulations().size(), countA);
    EXPECT_EQ(end->chord()->articulations().size(), countB);
    EXPECT_EQ(start->pitch(), pitchA);
    EXPECT_EQ(end->pitch(), pitchB);
    EXPECT_EQ(undo->currentStateIndex(), undoIndex);
}

TEST_F(NotationAnchorsTests, LinkedPartMarkSelectionUsesTheActiveScoreAndNativeUndo)
{
    // Build the same linked master/excerpt configuration that exists in a
    // normal project once the user has opened the Parts dialog.
    auto* a = Factory::createArticulation(score->dummy());
    a->setSymId(SymId::articStaccatoAbove);
    a->setOwnershipParent(start->chord());
    a->setTrack(start->track());
    auto* d = Factory::createDynamic(score->dummy());
    d->setDynamicType(DynamicType::F);
    d->setOwnershipParent(start->chord()->segment());
    d->setTrack(start->track());
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture markings"));
    score->undoAddElement(a);
    score->undoAddElement(d);
    undo->commitChanges();
    score->deselectAll();
    score->doLayout();

    auto excerpt = std::make_unique<Excerpt>(score.get());
    auto* partScore = score->createScore();
    ASSERT_NE(partScore, nullptr);
    excerpt->setExcerptScore(partScore);
    excerpt->setParts({score->parts().front()});
    excerpt->setName(u"Linked instrument");
    Excerpt::createExcerpt(excerpt.get());
    score->excerpts().push_back(excerpt.release());
    score->setExcerptsChanged(true);
    ASSERT_FALSE(partScore->isMaster());
    ASSERT_FALSE(score->excerpts().empty());
    partScore->deselectAll();
    partScore->doLayout();

    auto* partSegment = partScore->tick2segment(start->chord()->tick(), false, SegmentType::ChordRest);
    ASSERT_NE(partSegment, nullptr);
    ASSERT_NE(partSegment->element(start->track()), nullptr);
    auto* partChord = toChord(partSegment->element(start->track()));
    ASSERT_TRUE(partChord);
    ASSERT_FALSE(partChord->articulations().empty());
    auto* partA = partChord->articulations().front();
    auto* partD = partSegment->findAnnotation(ElementType::DYNAMIC, start->track(), start->track());
    ASSERT_TRUE(partD);
    ASSERT_NE(partA, a);
    ASSERT_NE(partD, d);

    const auto revision = undo->currentStateIndex();
    for (auto* active : {static_cast<Score*>(score.get()), partScore}) {
        source.value = active;
        ON_CALL(*elements, msScore()).WillByDefault(Return(active));
        auto* localA = active == score.get() ? a : partA;
        auto* localD = active == score.get() ? static_cast<EngravingItem*>(d) : partD;
        for (const auto& pair : {std::pair<EngravingItem*, QString>{localA, QStringLiteral("articulation")},
                                 std::pair<EngravingItem*, QString>{localD, QStringLiteral("dynamic")}}) {
            auto* mark = pair.first;
            ASSERT_EQ(mark->score(), active);
            const auto box = mark->canvasBoundingRect();
            const auto x1 = (box.left() - 0.25) * 2.0;
            const auto y1 = (box.top() - 0.25) * 2.0;
            const auto x2 = (box.right() + 0.25) * 2.0;
            const auto y2 = (box.bottom() + 0.25) * 2.0;
            GestureHost host(view, config);
            host.open(notation);
            ASSERT_TRUE(host.beginMarkMarquee(x1, y1, {pair.second}, false));
            host.setReleasePhase();
            EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{mark}, SelectType::REPLACE, 0))
            .WillOnce(Return(muse::make_ok()));
            EXPECT_EQ(host.selectMarkMarquee(x2, y2, false, false, false), QStringLiteral("marks"));
        }
        // Selected marks must not be modified by selecting in either view.
        EXPECT_EQ(undo->currentStateIndex(), revision);
    }
    // Exercise the held-key release port used by the MetaTool: the ordinary
    // palette drop must change the linked chord in both views, with one Undo.
    auto* partEndSegment = partScore->tick2segment(end->chord()->tick(), false, SegmentType::ChordRest);
    ASSERT_TRUE(partEndSegment && partEndSegment->element(end->track()));
    ASSERT_TRUE(partEndSegment->element(end->track())->isChord());
    auto* partEnd = toChord(partEndSegment->element(end->track()))->upNote();
    ASSERT_NE(partEnd, nullptr);
    const auto masterMarks = end->chord()->articulations().size();
    const auto partMarks = partEnd->chord()->articulations().size();
    const auto masterPitch = end->pitch();
    const auto partPitch = partEnd->pitch();
    const auto masterTicks = end->chord()->ticks();
    const auto partTicks = partEnd->chord()->ticks();
    for (auto* active : {static_cast<Score*>(score.get()), partScore}) {
        source.value = active;
        ON_CALL(*elements, msScore()).WillByDefault(Return(active));
        auto* target = active == score.get() ? end : partEnd;
        const auto logical = target->canvasBoundingRect().center();
        const auto x = logical.x() * 2.0;
        const auto y = logical.y() * 2.0;
        EXPECT_CALL(*interaction, hitElement(logical, 1.5f)).WillOnce(Return(target));
        EXPECT_CALL(*interaction, hitElement(logical, 2.0f)).WillOnce(Return(target));
        EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{target}, SelectType::REPLACE, target->staffIdx()))
        .WillOnce(Return(muse::make_ok()));
        EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, Qt::KeyboardModifiers(Qt::NoModifier)))
        .WillOnce([&](EngravingItem* marking, Qt::KeyboardModifiers) {
            if (!marking || !marking->isArticulation()) return false;
            EditData drop;
            drop.dropElement = marking;
            drop.track = target->track();
            if (!target->acceptDrop(drop)) return false;
            drop.dropElement = marking->clone();
            undo->transaction(muse::TranslatableString("undoableAction", "Fixture MetaTool drop"), [&](Transaction& tx) {
                target->drop(tx, drop);
            });
            return true;
        });
        GestureHost host(view, config);
        host.open(notation);
        ASSERT_TRUE(host.beginMarkMarquee(x, y, {QStringLiteral("articulation")}, false));
        host.setReleasePhase();
        ASSERT_TRUE(host.applyMarkAt(x, y, QStringLiteral("articulation"), QStringLiteral("articStaccatoAbove")));
        EXPECT_EQ(undo->currentStateIndex(), revision + 1);
        EXPECT_EQ(end->chord()->articulations().size(), masterMarks + 1);
        EXPECT_EQ(partEnd->chord()->articulations().size(), partMarks + 1);
        EXPECT_EQ(end->pitch(), masterPitch);
        EXPECT_EQ(partEnd->pitch(), partPitch);
        EXPECT_EQ(end->chord()->ticks(), masterTicks);
        EXPECT_EQ(partEnd->chord()->ticks(), partTicks);
        undo->undo(nullptr);
        EXPECT_EQ(undo->currentStateIndex(), revision);
        EXPECT_EQ(end->chord()->articulations().size(), masterMarks);
        EXPECT_EQ(partEnd->chord()->articulations().size(), partMarks);
    }
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(interaction.get()));
    // The held-key rectangle path selects the two entries, adds the mark
    // through the native palette operation, and records a single linked edit.
    auto* thirdSegment = end->chord()->segment()->next(SegmentType::ChordRest);
    ASSERT_TRUE(thirdSegment && thirdSegment->element(end->track()));
    ASSERT_TRUE(thirdSegment->element(end->track())->isChord());
    auto* third = toChord(thirdSegment->element(end->track()))->upNote();
    auto* partThirdSegment = partScore->tick2segment(third->chord()->tick(), false, SegmentType::ChordRest);
    ASSERT_TRUE(partThirdSegment && partThirdSegment->element(third->track()));
    ASSERT_TRUE(partThirdSegment->element(third->track())->isChord());
    auto* partThird = toChord(partThirdSegment->element(third->track()))->upNote();
    ASSERT_TRUE(third && partThird);
    const auto thirdCount = third->chord()->articulations().size();
    const auto partThirdCount = partThird->chord()->articulations().size();

    source.value = partScore;
    ON_CALL(*elements, msScore()).WillByDefault(Return(partScore));
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    std::vector<EngravingItem*> selected;
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(selected));
    ON_CALL(*selection, isRange()).WillByDefault(Return(false));
    EXPECT_CALL(*interaction, hitElement(::testing::_, 1.5f)).WillOnce(Return(nullptr));
    EXPECT_CALL(*interaction, select(::testing::_, SelectType::REPLACE, 0))
    .Times(3).WillRepeatedly([&](const std::vector<EngravingItem*>& targets, SelectType, staff_idx_t) {
        selected = targets;
        return muse::make_ok();
    });
    EXPECT_CALL(*interaction, applyPaletteElement(::testing::_, Qt::KeyboardModifiers(Qt::NoModifier)))
    .WillOnce([&](EngravingItem* marking, Qt::KeyboardModifiers) {
        EXPECT_THAT(selected, ::testing::UnorderedElementsAre(partEnd, partThird));
        undo->transaction(muse::TranslatableString("undoableAction", "Fixture MetaTool group"), [&](Transaction& tx) {
            for (auto* item : selected) {
                ASSERT_TRUE(item->isNote());
                EditData drop;
                drop.dropElement = marking;
                drop.track = item->track();
                ASSERT_TRUE(item->acceptDrop(drop));
                drop.dropElement = marking->clone();
                item->drop(tx, drop);
            }
        });
        return true;
    });
    const auto box1 = partEnd->canvasBoundingRect();
    const auto box2 = partThird->canvasBoundingRect();
    const auto left = (std::min(box1.left(), box2.left()) - 0.1) * 2.0;
    const auto top = (std::min(box1.top(), box2.top()) - 0.1) * 2.0;
    const auto right = (std::max(box1.right(), box2.right()) + 0.1) * 2.0;
    const auto bottom = (std::max(box1.bottom(), box2.bottom()) + 0.1) * 2.0;
    {
        GestureHost host(view, config);
        host.open(notation);
        ASSERT_TRUE(host.beginMarkMarquee(left, top, {QStringLiteral("articulation")}, false));
        host.setReleasePhase();
        ASSERT_EQ(host.selectMarkMarquee(right, bottom, true, true, false), QStringLiteral("entries"));
        EXPECT_THAT(selected, ::testing::UnorderedElementsAre(partEnd, partThird));
        ASSERT_TRUE(host.applyMarqueeMark(QStringLiteral("articulation"), QStringLiteral("articStaccatoAbove"), false));
    }
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    EXPECT_EQ(end->chord()->articulations().size(), masterMarks + 1);
    EXPECT_EQ(partEnd->chord()->articulations().size(), partMarks + 1);
    EXPECT_EQ(third->chord()->articulations().size(), thirdCount + 1);
    EXPECT_EQ(partThird->chord()->articulations().size(), partThirdCount + 1);
    undo->undo(nullptr);
    EXPECT_EQ(undo->currentStateIndex(), revision);
    EXPECT_EQ(end->chord()->articulations().size(), masterMarks);
    EXPECT_EQ(partEnd->chord()->articulations().size(), partMarks);
    EXPECT_EQ(third->chord()->articulations().size(), thirdCount);
    EXPECT_EQ(partThird->chord()->articulations().size(), partThirdCount);
    source.value = score.get();
    ON_CALL(*elements, msScore()).WillByDefault(Return(score.get()));
    EXPECT_EQ(start->chord()->articulations().front(), a);
    EXPECT_EQ(partChord->articulations().front(), partA);
    EXPECT_EQ(start->chord()->segment()->findAnnotation(ElementType::DYNAMIC, start->track(), start->track()), d);
    EXPECT_EQ(partSegment->findAnnotation(ElementType::DYNAMIC, start->track(), start->track()), partD);
}

TEST_F(NotationAnchorsTests, DeleteFromRangeProjectsToRequestedMarksBeforeNativeEdit)
{
    auto project = std::make_shared<NiceMock<mu::project::ProjectSessionMock>>();
    auto selection = std::make_shared<NiceMock<NotationSelectionMock>>();
    ON_CALL(*project, currentNotation()).WillByDefault(Return(notation));
    ON_CALL(*interaction, selection()).WillByDefault(Return(selection));
    auto* chord = start->chord();
    auto* mark = Factory::createArticulation(score->dummy());
    mark->setSymId(SymId::articStaccatoAbove);
    mark->setOwnershipParent(chord);
    mark->setTrack(chord->track());
    auto* dynamic = Factory::createDynamic(score->dummy());
    dynamic->setDynamicType(DynamicType::F);
    dynamic->setOwnershipParent(chord->segment());
    dynamic->setTrack(chord->track());
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture markings"));
    score->undoAddElement(mark);
    score->undoAddElement(dynamic);
    undo->commitChanges();

    std::vector<EngravingItem*> selected{start, mark, dynamic};
    bool range = true;
    ON_CALL(*selection, elements()).WillByDefault(::testing::ReturnRef(selected));
    ON_CALL(*selection, isRange()).WillByDefault([&] { return range; });
    EXPECT_CALL(*interaction, select(std::vector<EngravingItem*>{mark}, SelectType::REPLACE, 0))
    .WillOnce([&](const std::vector<EngravingItem*>& marks, SelectType, staff_idx_t) {
        selected = marks;
        range = false;
        score->deselectAll();
        score->select(marks, SelectType::ADD, 0);
        return muse::make_ok();
    });
    EXPECT_CALL(*interaction, deleteSelection()).WillOnce([&] {
        undo->prepareChanges(muse::TranslatableString("undoableAction", "Delete"));
        score->cmdDeleteSelection();
        undo->commitChanges();
    });
    EXPECT_CALL(*interaction, clearSelection());
    const auto marksCount = chord->articulations().size();
    GestureHost host(view, config, project);
    host.deleteFilteredSelection({QStringLiteral("articulation")}); // No mutation without an admitted key event.
    ASSERT_EQ(chord->articulations().size(), marksCount);
    host.setDeleteKeyCommit(true);
    host.deleteFilteredSelection({QStringLiteral("articulation")});
    EXPECT_EQ(chord->articulations().size(), marksCount - 1);
    EXPECT_EQ(chord->upNote(), start);
    EXPECT_EQ(chord->segment()->findAnnotation(ElementType::DYNAMIC, chord->track(), chord->track()), dynamic);
    undo->undo(nullptr);
    EXPECT_EQ(chord->articulations().size(), marksCount);
}

TEST_F(NotationAnchorsTests, FilteredCopyPreservesChordRhythmAndRestoresMarksInOneUndo)
{
    auto* from = start->chord();
    auto* to = end->chord();
    const auto ticks = to->ticks();
    const auto onset = to->tick();
    const auto pitch = end->pitch();
    const auto marks = to->articulations().size();
    auto addDynamic = [&](Chord* at, DynamicType kind) {
        auto* dynamic = Factory::createDynamic(score->dummy());
        dynamic->setOwnershipParent(at->segment());
        dynamic->setTrack(at->track());
        dynamic->setDynamicType(kind);
        score->undoAddElement(dynamic);
        return dynamic;
    };
    undo->prepareChanges(muse::TranslatableString("undoableAction", "Fixture markings"));
    auto* mark = Factory::createArticulation(score->dummy());
    mark->setSymId(SymId::articStaccatoAbove);
    mark->setOwnershipParent(from);
    mark->setTrack(from->track());
    score->undoAddElement(mark);
    addDynamic(from, DynamicType::F);
    auto* previous = addDynamic(to, DynamicType::P);
    undo->commitChanges();
    const auto revision = undo->currentStateIndex();

    EXPECT_EQ(copyChordMarkings(*from, *from, *undo, MarkFamilies::Both), 0u);
    EXPECT_EQ(copyChordMarkings(*from, *to, *undo, MarkFamilies::Articulations), 1u);
    EXPECT_EQ(to->articulations().size(), marks + 1);
    EXPECT_EQ(previous->dynamicType(), DynamicType::P);
    EXPECT_EQ(copyChordMarkings(*from, *to, *undo, MarkFamilies::Articulations), 0u);
    undo->undo(nullptr);
    EXPECT_EQ(to->articulations().size(), marks);

    ASSERT_EQ(copyChordMarkings(*from, *to, *undo, MarkFamilies::Both), 2u);
    EXPECT_EQ(undo->currentStateIndex(), revision + 1);
    EXPECT_EQ(to->articulations().size(), marks + 1);
    const auto* dynamic = to->segment()->findAnnotation(ElementType::DYNAMIC, to->track(), to->track());
    ASSERT_TRUE(dynamic);
    EXPECT_EQ(toDynamic(dynamic)->dynamicType(), DynamicType::F);
    EXPECT_EQ(to->ticks(), ticks);
    EXPECT_EQ(to->tick(), onset);
    EXPECT_EQ(end->pitch(), pitch);
    undo->undo(nullptr);
    EXPECT_EQ(to->articulations().size(), marks);
    EXPECT_EQ(to->segment()->findAnnotation(ElementType::DYNAMIC, to->track(), to->track()), previous);
}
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

TEST_F(NotationAnchorsTests, NativeCrescendoOnRhythmicAnchorsProducesOneUndoStep)
{
    EXPECT_CALL(*interaction, hitElements(muse::PointF(50, 40), 4.5f))
        .WillOnce(Return(std::vector<EngravingItem*> { start }));
    EXPECT_CALL(*interaction, hitElements(muse::PointF(100, 40), 7.0f))
        .WillOnce(Return(std::vector<EngravingItem*> { end }));
    const auto from = anchors.hitRhythm(QPointF(100, 80), 9, true);
    const auto to = anchors.hitRhythm(QPointF(200, 80), 14, true);
    ASSERT_TRUE(from && to);
    ASSERT_TRUE(anchors.addSpan(NotationAnchors::SpanKind::Crescendo, *from, *to));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_EQ(score->spanner().size(), 1u);
    const auto* span = score->spanner().cbegin()->second;
    ASSERT_TRUE(span->isHairpin());
    EXPECT_EQ(toHairpin(span)->hairpinType(), HairpinType::CRESC_HAIRPIN);
    EXPECT_EQ(span->tick(), start->tick());
    EXPECT_EQ(span->tick2(), end->tick());
    undo->undo(nullptr);
    EXPECT_EQ(score->spanner().size(), 0u);
}

TEST_F(NotationAnchorsTests, NativeDiminuendoOnRhythmicAnchorsProducesOneUndoStep)
{
    EXPECT_CALL(*interaction, hitElements(muse::PointF(50, 40), 4.5f))
        .WillOnce(Return(std::vector<EngravingItem*> { start }));
    EXPECT_CALL(*interaction, hitElements(muse::PointF(100, 40), 7.0f))
        .WillOnce(Return(std::vector<EngravingItem*> { end }));
    const auto from = anchors.hitRhythm(QPointF(100, 80), 9, true);
    const auto to = anchors.hitRhythm(QPointF(200, 80), 14, true);
    ASSERT_TRUE(from && to);
    ASSERT_TRUE(anchors.addSpan(NotationAnchors::SpanKind::Diminuendo, *from, *to));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_EQ(score->spanner().size(), 1u);
    const auto* span = score->spanner().cbegin()->second;
    ASSERT_TRUE(span->isHairpin());
    EXPECT_EQ(toHairpin(span)->hairpinType(), HairpinType::DIM_HAIRPIN);
    EXPECT_EQ(span->tick(), start->tick());
    EXPECT_EQ(span->tick2(), end->tick());
    undo->undo(nullptr);
    EXPECT_EQ(score->spanner().size(), 0u);
}
TEST_F(NotationAnchorsTests, NativeOctaveAboveOnRhythmicAnchorsProducesOneUndoStep)
{
    EXPECT_CALL(*interaction, hitElements(muse::PointF(50, 40), 4.5f))
        .WillOnce(Return(std::vector<EngravingItem*> { start }));
    EXPECT_CALL(*interaction, hitElements(muse::PointF(100, 40), 7.0f))
        .WillOnce(Return(std::vector<EngravingItem*> { end }));
    const auto from = anchors.hitRhythm(QPointF(100, 80), 9, true);
    const auto to = anchors.hitRhythm(QPointF(200, 80), 14, true);
    ASSERT_TRUE(from && to);
    ASSERT_TRUE(anchors.addSpan(NotationAnchors::SpanKind::OctaveAbove, *from, *to));
    EXPECT_EQ(undo->currentStateIndex(), 1u);
    ASSERT_EQ(score->spanner().size(), 1u);
    const auto* span = score->spanner().cbegin()->second;
    ASSERT_TRUE(span->type() == ElementType::OTTAVA);
    EXPECT_EQ(toOttava(span)->ottavaType(), OttavaType::OTTAVA_8VA);
    EXPECT_EQ(span->tick(), start->tick());
    EXPECT_EQ(span->tick2(), end->tick());
    undo->undo(nullptr);
    EXPECT_EQ(score->spanner().size(), 0u);
}
TEST_F(NotationAnchorsTests, TypedHistoricalLineVariantsKeepNativeSubtypeEndpointsAndSingleUndo)
{
    using Kind = NotationAnchors::SpanKind;
    const auto checkSpan = [&](Kind kind, auto checkSubtype) {
        const auto initial = undo->currentStateIndex();
        // The real pointer gesture starts a new anchor lease for each drag.
        // An edit and Undo invalidate the old generation even at the same tick.
        anchors.begin(notation);
        const auto from = hit(start, 100);
        const auto to = hit(end, 200);
        ASSERT_TRUE(from && to);
        EXPECT_FALSE(anchors.addSpan(kind, *to, *from));
        EXPECT_EQ(initial, undo->currentStateIndex());
        ASSERT_TRUE(anchors.addSpan(kind, *from, *to));
        EXPECT_EQ(initial + 1, undo->currentStateIndex());
        const auto inspectSpan = [&]() {
            ASSERT_EQ(1u, score->spanner().size());
            const auto* span = score->spanner().cbegin()->second;
            EXPECT_EQ(start->tick(), span->tick());
            EXPECT_EQ(end->tick(), span->tick2());
            checkSubtype(span);
        };
        inspectSpan();
        EXPECT_FALSE(anchors.isValid(*from));
        undo->undo(nullptr);
        EXPECT_EQ(initial, undo->currentStateIndex());
        EXPECT_TRUE(score->spanner().empty());
        EXPECT_FALSE(anchors.isValid(*from));
        undo->redo(nullptr);
        EXPECT_EQ(initial + 1, undo->currentStateIndex());
        inspectSpan();
        undo->undo(nullptr);
        EXPECT_EQ(initial, undo->currentStateIndex());
        EXPECT_TRUE(score->spanner().empty());
    };
    for (const auto& value : { std::pair{Kind::OctaveBelow, OttavaType::OTTAVA_8VB},
                              std::pair{Kind::FifteenthAbove, OttavaType::OTTAVA_15MA},
                              std::pair{Kind::FifteenthBelow, OttavaType::OTTAVA_15MB},
                              std::pair{Kind::TwentySecondAbove, OttavaType::OTTAVA_22MA},
                              std::pair{Kind::TwentySecondBelow, OttavaType::OTTAVA_22MB} }) {
        SCOPED_TRACE(::testing::Message() << "Ottava subtype " << static_cast<int>(value.second));
        checkSpan(value.first, [&](const Spanner* span) {
            ASSERT_EQ(ElementType::OTTAVA, span->type());
            EXPECT_EQ(value.second, toOttava(span)->ottavaType());
        });
    }
    for (const auto& value : { std::pair{Kind::Trill, TrillType::TRILL_LINE},
                              std::pair{Kind::UpPrall, TrillType::UPPRALL_LINE},
                              std::pair{Kind::DownPrall, TrillType::DOWNPRALL_LINE},
                              std::pair{Kind::PrallPrall, TrillType::PRALLPRALL_LINE} }) {
        SCOPED_TRACE(::testing::Message() << "Trill subtype " << static_cast<int>(value.second));
        checkSpan(value.first, [&](const Spanner* span) {
            ASSERT_EQ(ElementType::TRILL, span->type());
            EXPECT_EQ(value.second, toTrill(span)->trillType());
        });
    }
    for (const auto& value : { std::pair{Kind::CrescendoLine, HairpinType::CRESC_LINE},
                              std::pair{Kind::DiminuendoLine, HairpinType::DIM_LINE} }) {
        SCOPED_TRACE(::testing::Message() << "Hairpin subtype " << static_cast<int>(value.second));
        checkSpan(value.first, [&](const Spanner* span) {
            ASSERT_EQ(ElementType::HAIRPIN, span->type());
            EXPECT_EQ(value.second, toHairpin(span)->hairpinType());
        });
    }
}
TEST_F(NotationAnchorsTests, ExplicitGlissandoVariantsSurviveStyleRefreshUndoAndSave)
{
    using Kind = NotationAnchors::SpanKind;
    for (const auto& value : { std::pair{Kind::Glissando, GlissandoType::STRAIGHT},
                              std::pair{Kind::WavyGlissando, GlissandoType::WAVY} }) {
        SCOPED_TRACE(::testing::Message() << "Glissando subtype " << static_cast<int>(value.second));
        const auto opposite = value.second == GlissandoType::STRAIGHT ? GlissandoType::WAVY : GlissandoType::STRAIGHT;
        score->style().set(Sid::glissandoType, opposite);
        anchors.begin(notation);
        const auto from = hit(start, 100);
        const auto to = hit(end, 200);
        ASSERT_TRUE(from && to);
        const auto initial = undo->currentStateIndex();
        ASSERT_TRUE(anchors.addSpan(value.first, *from, *to));
        EXPECT_EQ(initial + 1, undo->currentStateIndex());
        ASSERT_EQ(1u, start->spannerFor().size());
        auto* span = start->spannerFor().front();
        ASSERT_TRUE(span->isGlissando());
        auto* gliss = toGlissando(span);
        EXPECT_EQ(value.second, gliss->glissandoType());
        EXPECT_EQ(PropertyFlags::UNSTYLED, gliss->propertyFlags(Pid::GLISS_TYPE));
        EXPECT_EQ(start, gliss->startElement());
        EXPECT_EQ(end, gliss->endElement());
        gliss->styleChanged();
        EXPECT_EQ(value.second, gliss->glissandoType());
        QTemporaryDir directory;
        ASSERT_TRUE(directory.isValid());
        const auto filename = muse::String::fromQString(directory.filePath(QStringLiteral("glissando.mscx")));
        ASSERT_TRUE(ScoreRW::saveScore(score.get(), filename));
        const std::unique_ptr<MasterScore> reloaded(ScoreRW::readScore(filename, true));
        ASSERT_TRUE(reloaded);
        const auto* restoredStart = toChord(reloaded->firstMeasure()->first(SegmentType::ChordRest)->element(0))->upNote();
        ASSERT_EQ(1u, restoredStart->spannerFor().size());
        const auto* restored = restoredStart->spannerFor().front();
        ASSERT_TRUE(restored->isGlissando());
        EXPECT_EQ(value.second, toGlissando(restored)->glissandoType());
        EXPECT_EQ(PropertyFlags::UNSTYLED, restored->propertyFlags(Pid::GLISS_TYPE));
        undo->undo(nullptr);
        EXPECT_EQ(initial, undo->currentStateIndex());
        EXPECT_TRUE(start->spannerFor().empty());
        undo->redo(nullptr);
        ASSERT_EQ(1u, start->spannerFor().size());
        EXPECT_EQ(value.second, toGlissando(start->spannerFor().front())->glissandoType());
        undo->undo(nullptr);
        EXPECT_TRUE(start->spannerFor().empty());
    }
}

TEST_F(NotationAnchorsTests, OrdinaryRestIsOnlyReturnedWhenRequested)
{
    EngravingItem* rest = nullptr;
    for (auto* segment = score->firstMeasure()->first(SegmentType::ChordRest); segment; segment = segment->next1(SegmentType::ChordRest)) {
        auto* item = segment->element(0);
        if (item && item->isRest() && !item->isMMRest()) {
            rest = item;
            break;
        }
    }
    ASSERT_TRUE(rest);
    EXPECT_CALL(*interaction, hitElements(muse::PointF(50, 40), 4.5f))
        .Times(2).WillRepeatedly(Return(std::vector<EngravingItem*> { rest }));
    EXPECT_FALSE(anchors.hitRhythm(QPointF(100, 80), 9, false));
    const auto anchor = anchors.hitRhythm(QPointF(100, 80), 9, true);
    ASSERT_TRUE(anchor);
    EXPECT_TRUE(anchors.isValid(*anchor));
    EXPECT_EQ(anchor->position(), rest->canvasPos());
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
