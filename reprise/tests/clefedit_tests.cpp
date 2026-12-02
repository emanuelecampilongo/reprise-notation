// SPDX-License-Identifier: GPL-3.0-only

#include <gtest/gtest.h>
#include <QDir>
#include <QtGlobal>

#include "engraving/dom/masterscore.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/excerpt.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/timesig.h"
#include "engraving/editing/editclef.h"
#include "engraving/editing/editkeysig.h"
#include "engraving/editing/transaction/transaction.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/internal/notationundostack.h"
#include "translation.h"

#include "../runtime/modules/product/clefedit.h"
#include "../runtime/modules/product/keyedit.h"
#include "../runtime/modules/product/timeedit.h"

namespace reprise {
namespace {
using namespace mu::engraving;
using namespace mu::notation;

class ClefTestScore final : public IGetScore
{
public:
    Score* score() const override { return value.get(); }
    muse::async::Notification scoreInited() const override { return {}; }

    std::unique_ptr<MasterScore> value;
};

class RepriseClefTests : public ::testing::Test
{
protected:
    void SetUp() override
    {
        const QString fixtures = qEnvironmentVariable("REPRISE_CLEF_FIXTURES");
        if (!fixtures.isEmpty()) {
            ScoreRW::setRootPath(muse::String::fromQString(QDir(fixtures).absolutePath()));
        }
        source.value.reset(ScoreRW::readScore(muse::String(u"slur_data/addSlurs.mscx")));
        ASSERT_TRUE(source.value);
        undo = std::make_unique<NotationUndoStack>(&source, muse::async::Channel<muse::RectF>());
        staff = source.value->staff(0);
        first = source.value->firstMeasure();
        second = first->nextMeasure();
        third = second->nextMeasure();
        ASSERT_TRUE(third);
    }

    void insert(Measure* at, ClefType type)
    {
        undo->transaction(muse::TranslatableString("reprise", "Test clef"), [&](Transaction& tx) {
            EditClef::undoChangeClef(tx, source.value.get(), staff, at, type);
        });
    }

    ClefTestScore source;
    std::unique_ptr<NotationUndoStack> undo;
    Staff* staff = nullptr;
    Measure* first = nullptr;
    Measure* second = nullptr;
    Measure* third = nullptr;
};

TEST_F(RepriseClefTests, ReplacesInternalClefAndRestoresEffectiveClefWithOneUndo)
{
    insert(second, ClefType::F);
    ASSERT_EQ(staff->clef(third->tick()), ClefType::F);
    const auto oldIndex = undo->currentStateIndex();

    ASSERT_TRUE(applyClef(*undo, *staff, *first, second, ClefType::C3));
    EXPECT_EQ(undo->currentStateIndex(), oldIndex + 1);
    EXPECT_EQ(staff->clef(first->tick()), ClefType::C3);
    EXPECT_EQ(staff->clef(second->tick()), ClefType::C3);
    EXPECT_EQ(staff->clef(third->tick()), ClefType::F);
    undo->undo(nullptr);
    EXPECT_EQ(staff->clef(first->tick()), ClefType::G);
    EXPECT_EQ(staff->clef(second->tick()), ClefType::F);
    undo->redo(nullptr);
    EXPECT_EQ(staff->clef(second->tick()), ClefType::C3);
    EXPECT_EQ(staff->clef(third->tick()), ClefType::F);
}

TEST_F(RepriseClefTests, KeepsAnExplicitBoundary)
{
    insert(third, ClefType::F);
    ASSERT_TRUE(applyClef(*undo, *staff, *first, second, ClefType::C4));
    EXPECT_EQ(staff->clef(second->tick()), ClefType::C4);
    EXPECT_EQ(staff->clef(third->tick()), ClefType::F);
    EXPECT_EQ(staff->currentClefTick(third->tick()), third->tick());
}

TEST_F(RepriseClefTests, SingleMeasureStopsAtNextClef)
{
    insert(third, ClefType::F);
    ASSERT_TRUE(applyClef(*undo, *staff, *second, nullptr, ClefType::C3));
    EXPECT_EQ(staff->clef(first->tick()), ClefType::G);
    EXPECT_EQ(staff->clef(second->tick()), ClefType::C3);
    EXPECT_EQ(staff->clef(third->tick()), ClefType::F);
}

TEST_F(RepriseClefTests, LinkedPartKeepsItsBoundaryAndSharesUndo)
{
    auto* master = source.value.get();
    Score* partScore = master->createScore();
    ASSERT_TRUE(partScore);
    auto* excerpt = new Excerpt(master);
    excerpt->setExcerptScore(partScore);
    partScore->setExcerpt(excerpt);
    master->excerpts().push_back(excerpt);
    excerpt->setName(u"Reprise clef test");
    excerpt->setParts({ master->parts().at(0) });
    Excerpt::createExcerpt(excerpt);
    Staff* linked = partScore->staff(0);
    ASSERT_TRUE(linked);
    ASSERT_EQ(staff->staffList().size(), 2u);
    insert(third, ClefType::F);

    ASSERT_TRUE(applyClef(*undo, *staff, *first, second, ClefType::C4));
    EXPECT_EQ(linked->clef(second->tick()), ClefType::C4);
    EXPECT_EQ(linked->clef(third->tick()), ClefType::F);
    undo->undo(nullptr);
    EXPECT_EQ(linked->clef(second->tick()), ClefType::G);
    EXPECT_EQ(linked->clef(third->tick()), ClefType::F);
}

TEST_F(RepriseClefTests, RangeThroughFinalMeasureNeedsNoRestoration)
{
    Measure* last = source.value->lastMeasure();
    ASSERT_TRUE(applyClef(*undo, *staff, *second, last, ClefType::F));
    EXPECT_EQ(staff->clef(last->tick()), ClefType::F);
    EXPECT_LT(staff->currentClefTick(source.value->endTick()), source.value->endTick());
}

TEST_F(RepriseClefTests, TransposesOnlyTheBoundedKeyChangeAndSharesUndoWithStyleAndBarlines)
{
    auto* score = source.value.get();
    ASSERT_TRUE(second->firstChordRest(0)->isChord());
    ASSERT_TRUE(third->firstChordRest(0)->isChord());
    Note* inside = toChord(second->firstChordRest(0))->notes().front();
    Note* outside = toChord(third->firstChordRest(0))->notes().front();
    const int original = inside->pitch();
    const int outsidePitch = outside->pitch();
    const auto barline = first->endBarLineType();
    const auto naturals = score->style().styleI(Sid::keySigNaturals);
    const auto index = undo->currentStateIndex();
    KeySigEvent target;
    target.setConcertKey(Key::D);

    ASSERT_TRUE(applyKeySignature(*undo, *second, second, target, { true, true, true, true }));
    EXPECT_EQ(undo->currentStateIndex(), index + 1);
    EXPECT_EQ(inside->pitch(), original + 2);
    EXPECT_EQ(outside->pitch(), outsidePitch);
    EXPECT_EQ(staff->concertKey(second->tick()), Key::D);
    EXPECT_EQ(staff->concertKey(third->tick()), Key::C);
    EXPECT_EQ(first->endBarLineType(), BarLineType::DOUBLE);
    EXPECT_EQ(score->style().styleI(Sid::keySigNaturals), int(KeySigNatural::BEFORE));

    undo->undo(nullptr);
    EXPECT_EQ(inside->pitch(), original);
    EXPECT_EQ(first->endBarLineType(), barline);
    EXPECT_EQ(score->style().styleI(Sid::keySigNaturals), naturals);
    EXPECT_EQ(staff->concertKey(second->tick()), Key::C);
    undo->redo(nullptr);
    EXPECT_EQ(inside->pitch(), original + 2);
    EXPECT_EQ(staff->concertKey(third->tick()), Key::C);
}

TEST_F(RepriseClefTests, KeyChangeWithoutRangeStopsAtNextExplicitKey)
{
    KeySigEvent boundary;
    boundary.setConcertKey(Key::F);
    undo->transaction(muse::TranslatableString("reprise", "Test key signature"), [&](Transaction& tx) {
        EditKeySig::undoChangeKeySig(tx, source.value.get(), staff, third->tick(), boundary);
    });
    KeySigEvent target;
    target.setConcertKey(Key::G);
    ASSERT_TRUE(applyKeySignature(*undo, *second, nullptr, target, { true }));
    EXPECT_EQ(staff->concertKey(first->tick()), Key::C);
    EXPECT_EQ(staff->concertKey(second->tick()), Key::G);
    EXPECT_EQ(staff->concertKey(third->tick()), Key::F);
    EXPECT_EQ(staff->currentKeyTick(third->tick()), third->tick());
}

TEST_F(RepriseClefTests, BoundedMeterChangePreservesTheFollowingMeasureAndSupportsUndo)
{
    auto* score = source.value.get();
    const Fraction start = second->tick();
    const Fraction boundary = third->tick();
    const Fraction end = score->endTick();
    const Fraction original = second->timesig();
    const Fraction originalFollowing = third->timesig();
    auto meter = Factory::makeTimeSig(score->dummy());
    meter->setSig(Fraction(3, 4));
    const auto index = undo->currentStateIndex();
    EXPECT_FALSE(applyTimeSignature(*undo, *second, second, *meter));
    EXPECT_EQ(undo->currentStateIndex(), index);
    EXPECT_EQ(second->timesig(), original);

    meter->setSig(Fraction(2, 4));
    ASSERT_TRUE(applyTimeSignature(*undo, *second, second, *meter));
    EXPECT_EQ(undo->currentStateIndex(), index + 1);
    EXPECT_TRUE(score->tick2measure(start)->timesig().identical(Fraction(2, 4)));
    EXPECT_EQ(score->tick2measure(boundary), third);
    EXPECT_EQ(third->timesig(), originalFollowing);
    EXPECT_EQ(score->endTick(), end);
    undo->undo(nullptr);
    EXPECT_EQ(score->tick2measure(start)->timesig(), original);
    EXPECT_EQ(score->endTick(), end);
}
}
}
