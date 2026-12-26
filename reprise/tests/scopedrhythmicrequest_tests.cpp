// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>
#include <QJSEngine>
#include "scopedrhythmicrequest.h"
#include "scopedrhythmickey.h"
#include "scopedheldmidiadmission.h"

TEST(ScopedRhythmicRequest, RejectsCoercionAndChecksPilotReply)
{
    QJSEngine js;
    auto build = [&](const QString& fields) {
        return js.evaluate("({ token:'01234567-89ab-4cde-8f00-123456789abc', kind:'chord', advance:'end'," + fields + " })");
    };
    const auto valid = reprise::parseScopedRhythmicRequest(build(
        "duration:{numerator:1,denominator:8,dots:0},notes:[{pitch:60,velocity:0},{pitch:64,velocity:0}]"));
    ASSERT_TRUE(valid);
    EXPECT_EQ(8, valid->entry.denominator);
    EXPECT_EQ(2u, valid->entry.notes.size());
    EXPECT_FALSE(reprise::parseScopedRhythmicRequest(build(
        "duration:{numerator:1,denominator:'8',dots:0},notes:[{pitch:60,velocity:0}]")));
    EXPECT_FALSE(reprise::parseScopedRhythmicRequest(build(
        "duration:{numerator:1,denominator:8,dots:0},notes:[{pitch:60.5,velocity:0}]")));
    EXPECT_FALSE(reprise::parseScopedRhythmicRequest(build(
        "duration:{numerator:1,denominator:8,dots:0},notes:[{pitch:60,velocity:true}]")));
}

TEST(ScopedRhythmicRequest, ValidatesTupletStartAndFillWithoutCoercion)
{
    QJSEngine js;
    const auto parse = [&](const QString& spec) {
        return reprise::parseScopedRhythmicRequest(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'rest',advance:'end',"
            "duration:{numerator:1,denominator:8,dots:0},notes:[],tuplet:" + spec + "})"));
    };
    const auto start = parse("{mode:'start',numerator:3,denominator:2}");
    ASSERT_TRUE(start && start->entry.startTuplet);
    EXPECT_EQ(mu::engraving::Fraction(3,2), *start->entry.startTuplet);
    const auto fill = parse("{mode:'fill'}");
    ASSERT_TRUE(fill && fill->entry.fillTupletRest);
    EXPECT_FALSE(parse("{mode:'start',numerator:'3',denominator:2}"));
    EXPECT_FALSE(parse("{mode:'start',numerator:2,denominator:2}"));
    EXPECT_FALSE(parse("{mode:'fill',numerator:3}"));
    EXPECT_FALSE(parse("{mode:'nested'}"));
    EXPECT_FALSE(parse("{mode:'start',numerator:999,denominator:2}"));
    const auto keypad = reprise::normalizeRhythmicKeyEvent(QKeyEvent(QEvent::KeyPress, Qt::Key_3,
        Qt::ControlModifier | Qt::KeypadModifier));
    ASSERT_TRUE(keypad);
    EXPECT_TRUE(keypad->logical.keypad);
    EXPECT_FALSE(keypad->logical.plain);
}

TEST(ScopedRhythmicRequest, RequiresExactMeasureMoveDirection)
{
    QJSEngine js;
    const auto parse = [&](const QString& direction) {
        return reprise::parseScopedMeasureMove(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'measure-move',direction:" + direction + "})"));
    };
    const auto next = parse("'next'");
    ASSERT_TRUE(next);
    EXPECT_EQ(reprise::RhythmicInputScope::MeasureDirection::Next, next->direction);
    EXPECT_TRUE(parse("'previous'"));
    EXPECT_FALSE(parse("'first'"));
    EXPECT_FALSE(parse("1"));
}

TEST(ScopedRhythmicRequest, DisplayedStepDoesNotAcceptAConcurrentMidiPitch)
{
    QJSEngine js;
    const auto decode = [&](const QString& note) {
        return reprise::parseScopedRhythmicRequest(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'single-note',advance:'end',"
            "duration:{numerator:1,denominator:4,dots:0},notes:[" + note + "]})"));
    };
    const auto entry = decode("{displayedStep:-7,velocity:0}");
    ASSERT_TRUE(entry);
    EXPECT_EQ(-7, entry->entry.notes.front().displayedStep.value());
    EXPECT_FALSE(decode("{displayedStep:0,pitch:60,velocity:0}"));
    EXPECT_FALSE(decode("{displayedStep:'0',velocity:0}"));
}

// The ordinary notation key normalizer never sees this relaxation.
TEST(ScopedRhythmicRequest, BracketsRequirePlainLogicalKeyOrExplicitGroupSymbol)
{
    using reprise::normalizeRhythmicKeyEvent;
    for (const auto phase : { QEvent::ShortcutOverride, QEvent::KeyPress }) {
        const QKeyEvent plain(phase, Qt::Key_BracketLeft, Qt::NoModifier, "[");
        const auto left = normalizeRhythmicKeyEvent(plain);
        ASSERT_TRUE(left);
        EXPECT_EQ(QString("["), left->logical.key);
        EXPECT_TRUE(left->logical.plain);
        EXPECT_FALSE(left->layoutBracket);

        const QKeyEvent explicitGroup(phase, Qt::Key_Plus, Qt::GroupSwitchModifier, "]");
        const auto right = normalizeRhythmicKeyEvent(explicitGroup);
        ASSERT_TRUE(right);
        EXPECT_EQ(QString("]"), right->logical.key);
        EXPECT_FALSE(right->logical.plain);
        EXPECT_TRUE(right->layoutBracket);

        const QKeyEvent actualGroupLeft(phase, Qt::Key_BracketLeft, Qt::GroupSwitchModifier, "[");
        EXPECT_TRUE(normalizeRhythmicKeyEvent(actualGroupLeft));
        const QKeyEvent unknownCtrlAlt(phase, Qt::Key_BracketLeft, Qt::ControlModifier | Qt::AltModifier, "[");
        EXPECT_FALSE(normalizeRhythmicKeyEvent(unknownCtrlAlt));
        const QKeyEvent extraCtrl(phase, Qt::Key_BracketLeft, Qt::GroupSwitchModifier | Qt::ControlModifier, "[");
        EXPECT_FALSE(normalizeRhythmicKeyEvent(extraCtrl));
        const QKeyEvent groupWithoutText(phase, Qt::Key_BracketRight, Qt::GroupSwitchModifier);
        EXPECT_FALSE(normalizeRhythmicKeyEvent(groupWithoutText));
        const QKeyEvent mismatch(phase, Qt::Key_BracketRight, Qt::GroupSwitchModifier, "[");
        EXPECT_FALSE(normalizeRhythmicKeyEvent(mismatch));
        const QKeyEvent otherGroup(phase, Qt::Key_R, Qt::GroupSwitchModifier, "R");
        EXPECT_FALSE(normalizeRhythmicKeyEvent(otherGroup));
        const QKeyEvent plainOem(phase, Qt::Key_Plus, Qt::NoModifier, "+");
        ASSERT_TRUE(normalizeRhythmicKeyEvent(plainOem));
        EXPECT_EQ(QString("+"), normalizeRhythmicKeyEvent(plainOem)->logical.key);
        const QKeyEvent plainWrongText(phase, Qt::Key_BracketLeft, Qt::NoModifier, "+");
        EXPECT_FALSE(normalizeRhythmicKeyEvent(plainWrongText));
        const QKeyEvent keypad(phase, Qt::Key_BracketRight, Qt::KeypadModifier, "]");
        EXPECT_FALSE(normalizeRhythmicKeyEvent(keypad));
    }
    const QKeyEvent release(QEvent::KeyRelease, Qt::Key_BracketLeft, Qt::GroupSwitchModifier, "[");
    EXPECT_FALSE(normalizeRhythmicKeyEvent(release));
}

TEST(ScopedRhythmicRequest, AccidentalRequestAcceptsOnlyTypedSpellingAndOptionalWrittenLine)
{
    QJSEngine js;
    const auto parse = [&](const QString& properties) {
        return reprise::parseScopedAccidentalChange(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'set-accidental'," + properties + "})"));
    };
    const auto sharp = parse("accidental:'double-sharp',displayedStep:-7");
    ASSERT_TRUE(sharp);
    EXPECT_EQ(reprise::RhythmicInputScope::Accidental::DoubleSharp, sharp->edit.value);
    EXPECT_EQ(-7, sharp->edit.displayedStep);
    EXPECT_TRUE(parse("accidental:'natural',omitRedundantNatural:true"));
    EXPECT_FALSE(parse("accidental:'flat',omitRedundantNatural:true"));
    EXPECT_FALSE(parse("accidental:'natural',omitRedundantNatural:'true'"));
    EXPECT_FALSE(parse("accidental:'quarter-flat'"));
    EXPECT_FALSE(parse("accidental:'sharp',displayedStep:'0'"));
    EXPECT_FALSE(parse("accidental:'sharp',displayedStep:0.9"));
    EXPECT_FALSE(parse("accidental:4"));
}

TEST(ScopedRhythmicRequest, DurationRetimingRequiresAnExactTypedLengthAndExplicitRestConsent)
{
    QJSEngine js;
    const auto parse = [&](const QString& d) {
        return reprise::parseScopedEntryRetiming(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'shorten-entry',duration:" + d + "})"));
    };
    const auto shorter = parse("{numerator:1,denominator:4,dots:0}");
    ASSERT_TRUE(shorter);
    EXPECT_FALSE(shorter->consumesRests);
    const auto longer = reprise::parseScopedEntryRetiming(js.evaluate(
        "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'lengthen-entry-over-rests',duration:{numerator:1,denominator:4,dots:1}})"));
    ASSERT_TRUE(longer);
    EXPECT_TRUE(longer->consumesRests);
    EXPECT_FALSE(parse("{numerator:2,denominator:4,dots:0}"));
    EXPECT_FALSE(parse("{numerator:1,denominator:3,dots:0}"));
    EXPECT_FALSE(parse("{numerator:1,denominator:'4',dots:0}"));
    EXPECT_FALSE(parse("{numerator:1,denominator:4,dots:5}"));
}

TEST(ScopedRhythmicRequest, ShiftArrowsAreLimitedToTheRhythmicLease)
{
    using reprise::normalizeRhythmicKeyEvent;
    for (const auto phase : { QEvent::ShortcutOverride, QEvent::KeyPress }) {
        for (const auto key : { Qt::Key_Left, Qt::Key_Right, Qt::Key_Up, Qt::Key_Down }) {
            const auto shifted = normalizeRhythmicKeyEvent(QKeyEvent(phase, key, Qt::ShiftModifier));
            ASSERT_TRUE(shifted);
            EXPECT_EQ(QKeySequence(key).toString(QKeySequence::PortableText), shifted->logical.key);
            EXPECT_FALSE(shifted->logical.plain);
            EXPECT_FALSE(shifted->layoutBracket);
            EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, key, Qt::ShiftModifier | Qt::AltModifier)));
            EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, key, Qt::ShiftModifier | Qt::KeypadModifier)));
        }
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_PageUp, Qt::ShiftModifier)));
    }
}

TEST(ScopedRhythmicRequest, AppearanceParserAcceptsExactlyOneTypedProperty)
{
    QJSEngine js;
    const auto parse = [&](const QString& properties) {
        return reprise::parseScopedAppearanceChange(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'set-entry-appearance'," + properties + "})"));
    };
    const auto hidden = parse("visible:false");
    ASSERT_TRUE(hidden && hidden->edit.visible.has_value());
    EXPECT_FALSE(*hidden->edit.visible);
    const auto stem = parse("stem:'auto'");
    ASSERT_TRUE(stem && stem->edit.stem.has_value());
    EXPECT_EQ(reprise::RhythmicInputScope::StemDirection::Automatic, *stem->edit.stem);
    EXPECT_FALSE(parse("visible:0"));
    EXPECT_FALSE(parse("visible:true,stem:'auto'"));
    EXPECT_FALSE(parse("stem:'flip'"));
    const auto reset = parse("resetRestOffset:true");
    ASSERT_TRUE(reset && reset->edit.resetRestOffset);
    EXPECT_FALSE(parse("resetRestOffset:false"));
    EXPECT_FALSE(parse("resetRestOffset:true,visible:false"));
    EXPECT_FALSE(parse("resetRestOffset:'true'"));
    using reprise::normalizeRhythmicKeyEvent;
    for (const auto mods : { Qt::KeyboardModifiers(Qt::NoModifier), Qt::KeyboardModifiers(Qt::ShiftModifier),
                             Qt::KeyboardModifiers(Qt::KeypadModifier) }) {
        const auto key = normalizeRhythmicKeyEvent(QKeyEvent(QEvent::KeyPress, Qt::Key_Asterisk, mods, "*"));
        ASSERT_TRUE(key);
        EXPECT_EQ(QString("*"), key->logical.key);
    }
    EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(QEvent::KeyPress, Qt::Key_Asterisk,
                                                    Qt::ControlModifier | Qt::KeypadModifier, "*")));
}

TEST(ScopedRhythmicRequest, CursorNoteCommandUsesTypedPolicyAndLogicalEqual)
{
    QJSEngine js;
    const auto parse = [&](const QString& properties) {
        return reprise::parseScopedCursorNoteChange(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc'," + properties + "})"));
    };
    using Kind = reprise::ScopedCursorNoteChange::Kind;
    const auto tie = parse("kind:'set-note-tie-next',tied:false");
    ASSERT_TRUE(tie);
    EXPECT_EQ(tie->kind, Kind::SetNextTie);
    EXPECT_FALSE(tie->enabled);
    const auto spelling = parse("kind:'cycle-note-spelling',both:true");
    ASSERT_TRUE(spelling);
    EXPECT_EQ(spelling->kind, Kind::CycleSpelling);
    EXPECT_TRUE(spelling->enabled);
    const auto alignedSpelling = parse("kind:'cycle-aligned-note-spelling',displayedStep:-2");
    ASSERT_TRUE(alignedSpelling);
    EXPECT_EQ(alignedSpelling->kind, Kind::CycleAlignedSpelling);
    EXPECT_EQ(alignedSpelling->displayedStep, -2);
    EXPECT_FALSE(parse("kind:'cycle-aligned-note-spelling'"));
    EXPECT_FALSE(parse("kind:'cycle-aligned-note-spelling',displayedStep:1.5"));
    EXPECT_FALSE(parse("kind:'cycle-aligned-note-spelling',displayedStep:1,both:true"));
    EXPECT_FALSE(parse("kind:'set-note-tie-next',tied:false,both:false"));
    EXPECT_FALSE(parse("kind:'cycle-note-spelling',both:'true'"));
    EXPECT_TRUE(reprise::normalizeRhythmicKeyEvent(QKeyEvent(QEvent::KeyPress, Qt::Key_Equal, Qt::ShiftModifier, "=")));
    EXPECT_FALSE(reprise::normalizeRhythmicKeyEvent(QKeyEvent(QEvent::KeyPress, Qt::Key_0, Qt::ShiftModifier, "=")));
    EXPECT_FALSE(reprise::normalizeRhythmicKeyEvent(QKeyEvent(QEvent::KeyPress, Qt::Key_Equal, Qt::ShiftModifier, "0")));
}

TEST(ScopedRhythmicRequest, StaffNavigationRequiresTypedDirection)
{
    QJSEngine js;
    const auto parse = [&](const QString& properties) {
        return reprise::parseScopedStaffMove(js.evaluate(
            "({token:'01234567-89ab-4cde-8f00-123456789abc'," + properties + "})"));
    };
    using Direction = reprise::RhythmicInputScope::StaffDirection;
    const auto up = parse("kind:'staff-move',direction:'up'");
    ASSERT_TRUE(up);
    EXPECT_EQ(Direction::Up, up->direction);
    const auto down = parse("kind:'staff-move',direction:'down'");
    ASSERT_TRUE(down);
    EXPECT_EQ(Direction::Down, down->direction);
    EXPECT_FALSE(parse("kind:'measure-move',direction:'down'"));
    EXPECT_FALSE(parse("kind:'staff-move',direction:1"));
    EXPECT_FALSE(parse("kind:'staff-move',direction:'next'"));
}

TEST(ScopedRhythmicRequest, InsertToggleDistinguishesKeypadZeroFromOtherShiftedDigits)
{
    using reprise::normalizeRhythmicKeyEvent;
    for (const auto phase : { QEvent::ShortcutOverride, QEvent::KeyPress }) {
        const auto plain = normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Insert, Qt::NoModifier));
        ASSERT_TRUE(plain);
        EXPECT_EQ(plain->logical.key, QString("Insert"));
        for (const auto key : { Qt::Key_0, Qt::Key_Insert }) {
            const auto shiftedPad = normalizeRhythmicKeyEvent(QKeyEvent(phase, key, Qt::ShiftModifier | Qt::KeypadModifier));
            ASSERT_TRUE(shiftedPad);
            EXPECT_EQ(shiftedPad->logical.key, QString("0"));
            EXPECT_TRUE(shiftedPad->logical.keypad);
        }
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_0, Qt::ShiftModifier)));
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_0, Qt::ShiftModifier | Qt::AltModifier | Qt::KeypadModifier)));
    }
}

TEST(ScopedRhythmicRequest, InsertionOfferRequiresASupportedTypedNoteAndPreviewAsset)
{
    QJSEngine js;
    const auto decode = [&](const QString& file, const QString& pitch, const QString& denominator) {
        return reprise::parseScopedRhythmicInsertOffer(js.evaluate(
            "({kind:'offer-rhythmic-insertion', title:'Preview', file:" + file
            + ", entry:{token:'01234567-89ab-4cde-8f00-123456789abc', kind:'single-note', advance:'end',"
              "duration:{numerator:1,denominator:" + denominator + ",dots:0},notes:" + pitch + "}})"));
    };
    const auto request = decode("'Preview.qml'", "[{displayedStep:1,velocity:0}]", "4");
    ASSERT_TRUE(request);
    EXPECT_EQ(request->request.entry.denominator, 4);
    EXPECT_FALSE(decode("'Preview.qml'", "[{displayedStep:1,velocity:0}]", "128"));
    EXPECT_FALSE(decode("'Preview.qml'", "[{displayedStep:1,velocity:0}]", "3"));
    EXPECT_FALSE(decode("'Preview.qml'", "[]", "4"));
    EXPECT_FALSE(decode("42", "[{displayedStep:1,velocity:0}]", "4"));
}

TEST(ScopedHeldMidiAdmission, PermitsReleasesButNotRapidOnsetsReconnectPanicOrRewoundState)
{
    using reprise::HeldMidiInsertionStamp;
    const HeldMidiInsertionStamp held{ 12, 81, 6, 1 };
    EXPECT_TRUE(held.permits({ 12, 82, 6, 1 })); // Note-offs while confirmation is open.
    EXPECT_FALSE(held.permits({ 12, 83, 7, 1 })); // Press and release can restore the same held set.
    EXPECT_FALSE(held.permits({ 13, 81, 6, 1 }));
    EXPECT_FALSE(held.permits({ 12, 82, 6, 2 }));
    EXPECT_FALSE(held.permits({ 12, 80, 6, 1 }));
    EXPECT_FALSE(held.permits({ 0, 0, 0, 0 }));
}


TEST(ScopedRhythmicRequestTests, PlainKeypadDigitsKeepTheirOriginWithoutClaimingOperators)
{
    using reprise::normalizeRhythmicKeyEvent;
    for (const auto phase : {QEvent::ShortcutOverride, QEvent::KeyPress}) {
        for (int digit = Qt::Key_0; digit <= Qt::Key_9; ++digit) {
            const auto num = normalizeRhythmicKeyEvent(QKeyEvent(phase, digit, Qt::KeypadModifier));
            const auto row = normalizeRhythmicKeyEvent(QKeyEvent(phase, digit, Qt::NoModifier));
            ASSERT_TRUE(num);
            ASSERT_TRUE(row);
            EXPECT_EQ(num->logical.key, row->logical.key);
            EXPECT_TRUE(num->logical.keypad);
            EXPECT_FALSE(num->logical.plain);
            EXPECT_FALSE(row->logical.keypad);
            EXPECT_TRUE(row->logical.plain);
        }
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Slash, Qt::KeypadModifier)));
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_5, Qt::ControlModifier | Qt::ShiftModifier | Qt::KeypadModifier)));
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_End, Qt::KeypadModifier)));
#ifdef _WIN32
        const auto nativePad = normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_5, Qt::NoModifier, 0x4c, 0x65, 0, "5"));
        ASSERT_TRUE(nativePad);
        EXPECT_TRUE(nativePad->logical.keypad);
        EXPECT_FALSE(nativePad->logical.plain);
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_6, Qt::NoModifier, 0x4c, 0x65, 0, "6")));
#endif
    }
}

TEST(ScopedRhythmicRequest, WindowsMainPlusAndKeypadAddAreDistinct)
{
#if defined(Q_OS_WIN)
    EXPECT_TRUE(reprise::windowsKeypadAdd(0x6B)); // VK_ADD
    EXPECT_FALSE(reprise::windowsKeypadAdd(0xBB)); // VK_OEM_PLUS
    EXPECT_FALSE(reprise::windowsKeypadAdd(0x6F)); // VK_DIVIDE
    EXPECT_TRUE(reprise::windowsKeypadDecimal(0x6E)); // VK_DECIMAL
    EXPECT_FALSE(reprise::windowsKeypadDecimal(0xBC)); // VK_OEM_COMMA
    EXPECT_FALSE(reprise::windowsKeypadDecimal(0xBE)); // VK_OEM_PERIOD
#endif
}

TEST(ScopedRhythmicRequest, DecimalPreservesPhysicalKeyIdentityWithoutBroadeningModifiers)
{
    using reprise::normalizeRhythmicKeyEvent;
    for (auto phase : {QEvent::ShortcutOverride,QEvent::KeyPress}) {
        const auto row = normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Period, Qt::NoModifier, "."));
        ASSERT_TRUE(row); EXPECT_TRUE(row->logical.plain); EXPECT_FALSE(row->logical.keypad);
        const auto pad = normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Period, Qt::KeypadModifier, "."));
        ASSERT_TRUE(pad); EXPECT_EQ(QStringLiteral("."), pad->logical.key);
        EXPECT_FALSE(pad->logical.plain); EXPECT_TRUE(pad->logical.keypad);
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Period, Qt::KeypadModifier | Qt::ControlModifier, ".")));
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Period, Qt::KeypadModifier | Qt::ShiftModifier, ".")));
        EXPECT_FALSE(normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Period, Qt::KeypadModifier, "+")));
        const auto comma = normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Comma, Qt::NoModifier, ","));
        ASSERT_TRUE(comma); EXPECT_EQ(QStringLiteral(","), comma->logical.key);
#ifdef Q_OS_WIN
        const auto local = normalizeRhythmicKeyEvent(QKeyEvent(phase, Qt::Key_Comma, Qt::NoModifier, 0, 0x6E, 0, ","));
        ASSERT_TRUE(local); EXPECT_EQ(QStringLiteral("."), local->logical.key); EXPECT_TRUE(local->logical.keypad);
#endif
    }
}
TEST(ScopedRhythmicRequest, EntryMoveOnlyAcceptsExactTypedDirection)
{
    QJSEngine js;
    const auto parse=[&](const QString& d){return reprise::parseScopedEntryMove(js.evaluate(
        "({token:'01234567-89ab-4cde-8f00-123456789abc',kind:'entry-move',direction:" + d + "})"));};
    ASSERT_TRUE(parse("'previous'")); EXPECT_EQ(reprise::RhythmicInputScope::EntryDirection::Previous,parse("'previous'")->direction);
    ASSERT_TRUE(parse("'next'")); EXPECT_EQ(reprise::RhythmicInputScope::EntryDirection::Next,parse("'next'")->direction);
    EXPECT_FALSE(parse("'current'")); EXPECT_FALSE(parse("1")); EXPECT_FALSE(parse("'right'"));
}