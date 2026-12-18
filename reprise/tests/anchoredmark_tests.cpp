// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>
#include <QKeyEvent>

#include "anchoredmark.h"
#include "pointertoolrouter.h"

namespace reprise {
TEST(AnchoredMarkTests, AcceptsTypedMarkingIdsAndRestPolicy)
{
    const auto articulation = AnchoredMark::parse(QStringLiteral("articulation"), QStringLiteral("articStaccatoAbove"));
    ASSERT_TRUE(articulation);
    EXPECT_EQ(articulation->symbol(), mu::engraving::SymId::articStaccatoAbove);
    EXPECT_FALSE(articulation->acceptsRest());

    const auto ornament = AnchoredMark::parse(QStringLiteral("ornament"), QStringLiteral("ornamentTurn"));
    ASSERT_TRUE(ornament);
    EXPECT_EQ(ornament->symbol(), mu::engraving::SymId::ornamentTurn);
    EXPECT_FALSE(ornament->acceptsRest());

    const auto fermata = AnchoredMark::parse(QStringLiteral("fermata"), QStringLiteral("fermataAbove"));
    ASSERT_TRUE(fermata);
    EXPECT_TRUE(fermata->acceptsRest());

    const auto dynamic = AnchoredMark::parse(QStringLiteral("dynamic"), QStringLiteral("fp"));
    ASSERT_TRUE(dynamic);
    EXPECT_EQ(dynamic->dynamic(), mu::engraving::DynamicType::FP);
    EXPECT_TRUE(dynamic->acceptsRest());
}

TEST(AnchoredMarkTests, RefusesForeignKindsSymbolsAndMarkup)
{
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("articulation"), QStringLiteral("fermataAbove")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("ornament"), QStringLiteral("ornamentDoesNotExist")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("dynamic"), QStringLiteral("<sym>dynamicForte</sym>")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("dynamic"), QStringLiteral("unknown")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("text"), QStringLiteral("fp")));
}

TEST(AnchoredMarkTests, PlainExpressionAndQuarterTempoDoNotAcceptMarkupOrOutOfRangeValues)
{
    const auto text = AnchoredMark::parse(QStringLiteral("expressionText"), QStringLiteral("con brio"));
    ASSERT_TRUE(text);
    EXPECT_EQ(text->kind(), AnchoredMark::Kind::ExpressionText);
    EXPECT_EQ(text->text(), QStringLiteral("con brio"));
    EXPECT_TRUE(text->acceptsRest());
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("expressionText"), QStringLiteral("<b>dolce</b>")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("expressionText"), QStringLiteral("x & y")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("expressionText"), QStringLiteral("dolce\nsolo")));
    const auto tempo = AnchoredMark::parse(QStringLiteral("quarterTempo"), QStringLiteral("120"));
    ASSERT_TRUE(tempo);
    EXPECT_EQ(tempo->kind(), AnchoredMark::Kind::QuarterTempo);
    EXPECT_EQ(tempo->quarterBpm(), 120);
    EXPECT_TRUE(tempo->acceptsRest());
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("quarterTempo"), QStringLiteral("5")));
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("quarterTempo"), QStringLiteral("999")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("quarterTempo"), QStringLiteral("4")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("quarterTempo"), QStringLiteral("1000")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("quarterTempo"), QStringLiteral("90.5")));
}
TEST(AnchoredMarkTests, PlaybackMarksUseTypedIdentifiersAndLiteralCaptions)
{
    using EngravingTechnique = mu::engraving::PlayingTechniqueType;
    const auto distortion = AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("distortion|distort"));
    ASSERT_TRUE(distortion);
    EXPECT_EQ(distortion->kind(), AnchoredMark::Kind::PlayingTechnique);
    EXPECT_EQ(distortion->technique(), EngravingTechnique::Distortion);
    EXPECT_EQ(distortion->text(), QStringLiteral("distort"));
    EXPECT_TRUE(distortion->acceptsRest());
    EXPECT_TRUE(distortion->selectionOnly());
    EXPECT_FALSE(distortion->supportsRange());
    const auto jazz = AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("jazz_tone|jazz tone"));
    ASSERT_TRUE(jazz);
    EXPECT_EQ(jazz->technique(), EngravingTechnique::JazzTone);
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("overdrive|overdrive")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("handbells_swing|Swing")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("undefined|Something")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("overdrive|<b>loud</b>")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("overdrive|distort|extra")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("playingTechnique"), QStringLiteral("overdrive")));

    const auto swing = AnchoredMark::parse(QStringLiteral("swing"), QStringLiteral("eighth|Swing"));
    ASSERT_TRUE(swing);
    EXPECT_EQ(swing->kind(), AnchoredMark::Kind::Swing);
    EXPECT_EQ(swing->swingSubdivision(), AnchoredMark::SwingSubdivision::Eighth);
    EXPECT_TRUE(swing->selectionOnly());
    EXPECT_TRUE(swing->acceptsRest());
    EXPECT_FALSE(swing->supportsRange());
    const auto straight = AnchoredMark::parse(QStringLiteral("swing"), QStringLiteral("straight|Straight"));
    ASSERT_TRUE(straight);
    EXPECT_EQ(straight->swingSubdivision(), AnchoredMark::SwingSubdivision::Straight);
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("swing"), QStringLiteral("quarter|Swing")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("swing"), QStringLiteral("eighth| Swing")));
}

TEST(AnchoredMarkTests, ParsesNativeVariantsWithoutOpeningTheSelectionScope)
{
    using mu::engraving::TextStyleType;
    using mu::engraving::TremoloType;
    const auto guitar = AnchoredMark::parse(QStringLiteral("guitarRightFingering"), QStringLiteral("p"));
    ASSERT_TRUE(guitar);
    EXPECT_EQ(guitar->fingeringStyle(), TextStyleType::RH_GUITAR_FINGERING);
    EXPECT_FALSE(guitar->supportsRange());
    EXPECT_FALSE(guitar->acceptsRest());
    const auto tremolo = AnchoredMark::parse(QStringLiteral("tremolo"), QStringLiteral("32"));
    ASSERT_TRUE(tremolo);
    EXPECT_EQ(tremolo->tremolo(), TremoloType::R32);
    EXPECT_FALSE(tremolo->supportsRange());
    EXPECT_FALSE(tremolo->acceptsRest());
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("tremolo"), QStringLiteral("buzzRoll")));
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("guitarLeftFingering"), QStringLiteral("T")));
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("stringNumber"), QStringLiteral("9")));
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("arpeggio"), QStringLiteral("upStraight")));
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("arpeggio"), QStringLiteral("downStraight")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("tremolo"), QStringLiteral("32|change")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("tremolo"), QStringLiteral("two-note")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("stringNumber"), QStringLiteral("10")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("guitarLeftFingering"), QStringLiteral("p")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("guitarRightFingering"), QStringLiteral("q")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("fingering"), QStringLiteral("p")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("arpeggio"), QStringLiteral("bracket")));
}

TEST(AnchoredMarkTests, ParsesNativeChordLineForms)
{
    using Form = AnchoredMark::ChordLineForm;
    const auto curved = AnchoredMark::parse(QStringLiteral("chordLine"), QStringLiteral("fall"));
    const auto straight = AnchoredMark::parse(QStringLiteral("chordLine"), QStringLiteral("plopStraight"));
    const auto wavy = AnchoredMark::parse(QStringLiteral("chordLine"), QStringLiteral("doitWavy"));
    ASSERT_TRUE(curved && straight && wavy);
    EXPECT_EQ(curved->chordLineForm(), Form::Curved);
    EXPECT_EQ(straight->chordLineForm(), Form::Straight);
    EXPECT_EQ(straight->text(), QStringLiteral("plop"));
    EXPECT_EQ(wavy->chordLineForm(), Form::Wavy);
    EXPECT_EQ(wavy->text(), QStringLiteral("doit"));
    EXPECT_FALSE(wavy->acceptsRest());
    EXPECT_FALSE(wavy->supportsRange());
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("chordLine"), QStringLiteral("doitWavyStraight")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("chordLine"), QStringLiteral("unknownWavy")));
}

TEST(AnchoredMarkTests, ParsesNativeHandbellArticulations)
{
    const auto text = AnchoredMark::parse(QStringLiteral("articulationText"), QStringLiteral("VIB"));
    ASSERT_TRUE(text);
    EXPECT_EQ(text->articulationText(), mu::engraving::ArticulationTextType::VIB);
    EXPECT_FALSE(text->supportsRange());
    EXPECT_FALSE(text->acceptsRest());
    EXPECT_TRUE(AnchoredMark::parse(QStringLiteral("articulation"), QStringLiteral("handbellsGyro")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("articulation"), QStringLiteral("handbellsEcho1")));
    EXPECT_FALSE(AnchoredMark::parse(QStringLiteral("articulationText"), QStringLiteral("arbitrary")));
}

TEST(AnchoredMarkTests, InactiveLeaseLeavesNativeShortcutsUnclaimed)
{
    PointerToolRouter router;
    for (const auto phase : { QEvent::ShortcutOverride, QEvent::KeyPress, QEvent::KeyRelease }) {
        QKeyEvent unmodified(phase, Qt::Key_F, Qt::NoModifier);
        QKeyEvent nativeShortcut(phase, Qt::Key_Z, Qt::ControlModifier);
        EXPECT_FALSE(router.handleEvent(unmodified, true));
        EXPECT_FALSE(unmodified.isAccepted() && phase == QEvent::ShortcutOverride);
        EXPECT_FALSE(router.handleEvent(nativeShortcut, true));
    }
}
}
