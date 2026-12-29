// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QRectF>

#include "markmarqueehit.h"
#include "hovercursorartwork.h"
#include "declaredscoredisplaycolors.h"
#include "notation/internal/scopedbooleansettingoverride.h"
#include <QJSEngine>
#include <thread>
#include "notationscene/qml/MuseScore/NotationScene/noteinputcursor.h"

#include "pointertoolrouter.h"
#include "scopedkeyevent.h"
#include "scopedinputepoch.h"
#include "notationscene/qml/MuseScore/NotationScene/inotationviewinputhook.h"

namespace reprise {
namespace {
TEST(NoteInputPresentationTests, CapturesOnlyOnGuiAndReplacesEveryFrame)
{
    using namespace mu::notation;
    struct Hook final : INotationViewInputHook {
        bool handleEvent(QEvent&, bool) override { return false; }
        void cancelGesture() override {}
        void mouseUngrabbed() override {}
        bool noteInputPreviewHeadOnly() override { ++previews; return repitch; }
        std::vector<muse::RectF> noteInputOverlay(const NoteInputOverlayGeometry& g) override
        {
            ++overlays;
            return custom ? std::vector<muse::RectF>{ g.entry } : std::vector<muse::RectF>{};
        }
        bool repitch = true, custom = false;
        int previews = 0, overlays = 0;
    } hook;
    const QColor accent(Qt::blue);
    NoteInputOverlayGeometry geometry { muse::RectF(10, 20, 2, 40), 0, 100, 5, 35, 2.5 };
    const auto repitch = NoteInputPresentation::capture(&hook, accent, geometry);
    EXPECT_TRUE(repitch.headOnly);
    EXPECT_TRUE(repitch.marks.empty());
    hook.repitch = false;
    hook.custom = true;
    const auto overlay = NoteInputPresentation::capture(&hook, accent, geometry);
    geometry.entry = muse::RectF(40, 100, 2, 40);
    const auto otherStaff = NoteInputPresentation::capture(&hook, accent, geometry);
    ASSERT_EQ(overlay.marks.size(), 1u);
    ASSERT_EQ(otherStaff.marks.size(), 1u);
    EXPECT_EQ(otherStaff.marks.front().top(), 100);
    std::thread render([&] {
        EXPECT_TRUE(repitch.headOnly);
        EXPECT_FALSE(overlay.headOnly);
        EXPECT_EQ(overlay.marks.front().top(), 20);
        const auto rejected = NoteInputPresentation::capture(&hook, accent, geometry);
        EXPECT_FALSE(rejected.headOnly);
        EXPECT_TRUE(rejected.marks.empty());
    });
    render.join();
    EXPECT_EQ(hook.previews, 3);
    EXPECT_EQ(hook.overlays, 3);
    EXPECT_TRUE(NoteInputPresentation::capture(&hook, accent, std::nullopt).marks.empty());
    EXPECT_TRUE(NoteInputPresentation::capture(&hook, QColor{}, geometry).marks.empty());
    EXPECT_EQ(hook.overlays, 3);
    hook.custom = false;
    EXPECT_TRUE(NoteInputPresentation::capture(&hook, accent, geometry).marks.empty());
    const auto disarmed = NoteInputPresentation::capture(nullptr, accent, geometry);
    EXPECT_FALSE(disarmed.headOnly);
    EXPECT_TRUE(disarmed.marks.empty());
}

TEST(DeclaredScoreDisplayColorsTests, ManifestDefaultHonorsExplicitChoiceAndRejectsInvalidDeclaration)
{
    using muse::Val;
    muse::extensions::Manifest manifest;
    manifest.contributes["scoreDisplayColors"] = { {
        {"id", Val("expressions")}, {"color", Val("#34705C")},
        {"types", Val(muse::ValList{ Val("Dynamic") })} } };
    EXPECT_FALSE(DeclaredScoreDisplayColors::from(manifest, {}));
    EXPECT_TRUE(DeclaredScoreDisplayColors::from(manifest, {{"enabled", true}}));
    manifest.contributes["scoreDisplayColorsDefault"] = { {{"enabled", Val(true)}} };
    EXPECT_TRUE(DeclaredScoreDisplayColors::from(manifest, {}));
    EXPECT_TRUE(DeclaredScoreDisplayColors::from(manifest, {{"enabled", true}}));
    EXPECT_FALSE(DeclaredScoreDisplayColors::from(manifest, {{"enabled", false}}));
    EXPECT_FALSE(DeclaredScoreDisplayColors::from(manifest, {{"enabled", QStringLiteral("true")}}));
    manifest.contributes["scoreDisplayColorsDefault"] = { {{"enabled", Val("true")}} };
    EXPECT_FALSE(DeclaredScoreDisplayColors::from(manifest, {}));
    manifest.contributes["scoreDisplayColorsDefault"] = { {{"enabled", Val(false)}} };
    EXPECT_FALSE(DeclaredScoreDisplayColors::from(manifest, {}));
}

TEST(MarkMarqueeHitTests, AvoidsUnneededGeometryAndPreservesContainmentRules)
{
    const QRectF target(0, 0, 10, 10);
    int reads = 0;
    const auto partlyInside = [&]() {
        ++reads;
        return QRectF(-1, 2, 6, 4);
    };
    EXPECT_EQ(classifyMarkMarqueeHit(target, false, false, partlyInside), MarkMarqueeHit::None);
    EXPECT_EQ(reads, 0);
    EXPECT_EQ(classifyMarkMarqueeHit(target, true, false, partlyInside), MarkMarqueeHit::None);
    EXPECT_EQ(classifyMarkMarqueeHit(target, false, true, partlyInside), MarkMarqueeHit::Entry);
    EXPECT_EQ(classifyMarkMarqueeHit(target, true, true, partlyInside), MarkMarqueeHit::Entry);
    EXPECT_EQ(reads, 3);

    const auto contained = [&]() {
        ++reads;
        return QRectF(2, 2, 3, 5);
    };
    EXPECT_EQ(classifyMarkMarqueeHit(target, true, true, contained), MarkMarqueeHit::Mark);
    EXPECT_EQ(reads, 4);
}

class TestTool final : public PointerTool
{
public:
    bool begin(const QMouseEvent& event) override
    {
        ++presses;
        return accepts && (!doubleOnly || event.type() == QEvent::MouseButtonDblClick);
    }
    void move(const QMouseEvent&) override { ++moves; }
    void hover(const QHoverEvent&) override { ++hovers; }
    void clearHover() override { ++hoverClears; }
    int hovers = 0;
    int hoverClears = 0;
    void finish(const QMouseEvent&) override { ++releases; }
    void cancel() override { ++cancellations; }

    bool key(const QKeyEvent&) override { ++keys; return acceptsKey; }
    bool completedClickAllowsDoublePress() const override { return permitsDouble; }
    mu::notation::SelectedItemOverlayFilter selectedItemOverlayFilter() const override
    {
        ++overlayRequests;
        if (!offersOverlay) return {};
        return [](const mu::engraving::EngravingItem&) { return true; };
    }
    bool offersOverlay = false;
    mutable int overlayRequests = 0;
    bool permitsDouble = false;
    void resetInputState() override { ++resets; epoch.invalidate(); }
    ScopedInputEpoch epoch;
    bool acceptsKey = false;
    int keys = 0;
    int resets = 0;
    bool accepts = true;
    bool doubleOnly = false;
    int presses = 0;
    int moves = 0;
    int releases = 0;
    int cancellations = 0;
};

TEST(ScopedBooleanSettingOverrideTests, OwnersCanBeRevokedIndependentlyAndConflictsUseNative)
{
    mu::notation::ScopedBooleanSettingOverride policy;
    int first = 0, second = 0, third = 0;
    EXPECT_FALSE(policy.value());
    policy.set(&first, false);
    ASSERT_TRUE(policy.value());
    EXPECT_FALSE(*policy.value());
    policy.set(&second, false);
    policy.set(&first, std::nullopt);
    ASSERT_TRUE(policy.value());
    EXPECT_FALSE(*policy.value());
    policy.set(&third, true);
    EXPECT_FALSE(policy.value());
    policy.set(&second, std::nullopt);
    ASSERT_TRUE(policy.value());
    EXPECT_TRUE(*policy.value());
    policy.set(&third, std::nullopt);
    EXPECT_FALSE(policy.value());
}

TEST(PointerHoverTests, CursorArtworkComesFromTheExtensionAndRejectsInvalidInput)
{
    QJSEngine engine;
    const auto valid = engine.evaluate(QStringLiteral("({size:32, hotX:7, hotY:9, segments:[[7,2,7,18]], strokes:[{color:'#224466',width:2.5}]})"));
    const auto artwork = HoverCursorArtwork::parse(valid);
    ASSERT_TRUE(artwork);
    EXPECT_EQ(artwork->size, 32);
    EXPECT_EQ(artwork->hotspot, QPoint(7, 9));
    EXPECT_EQ(artwork->strokes.front().color, QColor("#224466"));
    EXPECT_DOUBLE_EQ(artwork->strokes.front().width, 2.5);
    for (const auto* invalid : {"null", "({size:2000})", "({size:32,hotX:32,hotY:5,segments:[[1,2,3,4]],strokes:[{color:'#000000',width:1}]})",
                               "({size:32,hotX:0,hotY:0,segments:[[1,2,3,NaN]],strokes:[{color:'#000000',width:1}]})",
                               "({size:32,hotX:0,hotY:0,segments:[[1,2,3,4]],strokes:[{color:'red',width:1}]})",
                               "({size:32,hotX:0,hotY:0,segments:[[1,2,3,4]],strokes:[{color:'#123456',width:Infinity}]})"}) {
        EXPECT_FALSE(HoverCursorArtwork::parse(engine.evaluate(QString::fromLatin1(invalid)))) << invalid;
    }
}

TEST(PointerHoverTests, CursorHintsNeverConsumeTheEventOrInterruptACapturedDrag)
{
    PointerToolRouter router;
    auto tool = std::make_shared<TestTool>();
    router.setTool(tool);
    const QPointF pos(40, 50);
    QHoverEvent hover(QEvent::HoverMove, pos, pos, pos);
    QHoverEvent leave(QEvent::HoverLeave, pos, pos, pos);
    EXPECT_FALSE(router.handleEvent(hover, true));
    EXPECT_EQ(tool->hovers, 1);
    EXPECT_FALSE(router.handleEvent(leave, true));
    EXPECT_EQ(tool->hoverClears, 1);
    QMouseEvent press(QEvent::MouseButtonPress, pos, pos, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    ASSERT_TRUE(router.handleEvent(press, true));
    EXPECT_EQ(tool->hoverClears, 2);
    EXPECT_FALSE(router.handleEvent(hover, true));
    EXPECT_EQ(tool->hovers, 1);
    EXPECT_TRUE(router.ownsPointerSequence());
    EXPECT_EQ(tool->moves, 0);
}

TEST(ScopedInputEpoch, RealRouterFocusAndToolReplacementInvalidateThePriorEvent)
{
    PointerToolRouter router;
    auto first = std::make_shared<TestTool>();
    auto replacement = std::make_shared<TestTool>();
    router.setTool(first);
    const auto original = first->epoch.snapshot();
    QFocusEvent lost(QEvent::FocusOut);
    EXPECT_FALSE(router.handleEvent(lost, true));
    EXPECT_FALSE(first->epoch.matches(original));
    const auto beforeReplace = first->epoch.snapshot();
    router.setTool(replacement);
    EXPECT_FALSE(first->epoch.matches(beforeReplace));
    const auto beforeReset = replacement->epoch.snapshot();
    router.cancelGesture();
    EXPECT_FALSE(replacement->epoch.matches(beforeReset));
}
class PointerToolRouterTests : public ::testing::Test
{
protected:
    void SetUp() override { router.setTool(tool); }

    bool send(QEvent::Type type, Qt::MouseButton button, Qt::MouseButtons buttons, bool eligible = true)
    {
        QMouseEvent event(type, QPointF(20, 25), QPointF(20, 25), button, buttons, Qt::NoModifier);
        return router.handleEvent(event, eligible);
    }

    bool press(bool eligible = true) { return send(QEvent::MouseButtonPress, Qt::LeftButton, Qt::LeftButton, eligible); }
    bool move() { return send(QEvent::MouseMove, Qt::NoButton, Qt::LeftButton); }
    bool release() { return send(QEvent::MouseButtonRelease, Qt::LeftButton, Qt::NoButton); }

    PointerToolRouter router;
    std::shared_ptr<TestTool> tool = std::make_shared<TestTool>();
};

TEST_F(PointerToolRouterTests, SelectedItemOverlayFilterIsOptionalAndFollowsTheCurrentTool)
{
    EXPECT_FALSE(router.selectedItemOverlayFilter());
    EXPECT_EQ(tool->overlayRequests, 1);

    tool->offersOverlay = true;
    const auto overlay = router.selectedItemOverlayFilter();
    EXPECT_TRUE(overlay);
    EXPECT_EQ(tool->overlayRequests, 2);

    auto replacement = std::make_shared<TestTool>();
    router.setTool(replacement);
    EXPECT_FALSE(router.selectedItemOverlayFilter());
    EXPECT_EQ(replacement->overlayRequests, 1);
    EXPECT_EQ(tool->overlayRequests, 2);

    router.setTool(nullptr);
    EXPECT_FALSE(router.selectedItemOverlayFilter());
    EXPECT_EQ(replacement->overlayRequests, 1);
}

TEST_F(PointerToolRouterTests, IneligibleDeclinedAndUnregisteredGesturesPassThrough)
{
    EXPECT_FALSE(press(false));
    EXPECT_FALSE(move());
    EXPECT_FALSE(release());
    EXPECT_EQ(tool->presses, 0);

    tool->accepts = false;
    EXPECT_FALSE(press());
    EXPECT_FALSE(move());
    EXPECT_FALSE(release());
    EXPECT_EQ(tool->presses, 1);

    router.setTool(nullptr);
    EXPECT_FALSE(press());
    EXPECT_FALSE(release());
    EXPECT_EQ(tool->presses, 1);
}

TEST_F(PointerToolRouterTests, CursorOnlyNoteInputBlocksNativeWriteButRetainsPanAndCapture)
{
    using mu::notation::NoteInputPointerPolicy;
    using mu::notation::blocksNativeNoteInputStart;
    tool->accepts = false;
    EXPECT_FALSE(press()); // an out-of-score or unsupported hit
    EXPECT_FALSE(blocksNativeNoteInputStart(NoteInputPointerPolicy::Native, QEvent::MouseButtonPress, Qt::LeftButton));
    EXPECT_TRUE(blocksNativeNoteInputStart(NoteInputPointerPolicy::CursorOnly, QEvent::MouseButtonPress, Qt::LeftButton));
    EXPECT_TRUE(blocksNativeNoteInputStart(NoteInputPointerPolicy::CursorOnly, QEvent::MouseButtonPress, Qt::RightButton));
    EXPECT_TRUE(blocksNativeNoteInputStart(NoteInputPointerPolicy::CursorOnly, QEvent::MouseButtonDblClick, Qt::LeftButton));
    EXPECT_FALSE(blocksNativeNoteInputStart(NoteInputPointerPolicy::CursorOnly, QEvent::MouseButtonPress, Qt::MiddleButton));
    EXPECT_FALSE(blocksNativeNoteInputStart(NoteInputPointerPolicy::CursorOnly, QEvent::MouseButtonRelease, Qt::LeftButton));
    EXPECT_FALSE(blocksNativeNoteInputStart(NoteInputPointerPolicy::CursorOnly, QEvent::ShortcutOverride, Qt::NoButton));
    tool->accepts = true;
    EXPECT_TRUE(press());
    EXPECT_TRUE(move());
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->releases, 1);
}

TEST_F(PointerToolRouterTests, ChangingModifiersDoesNotContinueAnAdjacentClick)
{
    for (bool nativeDouble : {false, true}) {
        const auto mixed = classifyPointerClick(nativeDouble, true, true, false);
        EXPECT_FALSE(mixed.isDoublePress);
        EXPECT_FALSE(mixed.mayReuseSelection);
        const auto matching = classifyPointerClick(nativeDouble, true, true, true);
        EXPECT_TRUE(matching.isDoublePress);
        EXPECT_TRUE(matching.mayReuseSelection);
    }
    const auto nativeWithoutPriorToolClick = classifyPointerClick(true, false, false, false);
    EXPECT_TRUE(nativeWithoutPriorToolClick.isDoublePress);
    EXPECT_FALSE(nativeWithoutPriorToolClick.mayReuseSelection);
    EXPECT_FALSE(classifyPointerClick(false, true, false, true).isDoublePress);
}

TEST_F(PointerToolRouterTests, CapturedGestureConsumesItsWholeSequence)
{
    EXPECT_TRUE(press());
    EXPECT_TRUE(move());
    EXPECT_TRUE(release());
    EXPECT_FALSE(move());
    EXPECT_EQ(tool->presses, 1);
    EXPECT_EQ(tool->moves, 1);
    EXPECT_EQ(tool->releases, 1);
    EXPECT_EQ(tool->cancellations, 0);
}

TEST_F(PointerToolRouterTests, DuplicateDoubleClickNotificationKeepsAnAlreadyCapturedSecondPress)
{
    tool->permitsDouble = true;
    ASSERT_TRUE(press());
    ASSERT_TRUE(release());
    ASSERT_TRUE(press());
    EXPECT_TRUE(send(QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton));
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->presses, 2);
    EXPECT_EQ(tool->cancellations, 0);
    EXPECT_EQ(tool->releases, 2);
}

TEST_F(PointerToolRouterTests, UnregistrationCancelsButDoesNotLeakRelease)
{
    ASSERT_TRUE(press());
    router.setTool(nullptr);
    EXPECT_TRUE(move());
    EXPECT_TRUE(release());
    EXPECT_FALSE(press());
    EXPECT_FALSE(release());
    EXPECT_EQ(tool->moves, 0);
    EXPECT_EQ(tool->releases, 0);
    EXPECT_EQ(tool->cancellations, 1);
}

TEST_F(PointerToolRouterTests, SuspensionCancelsAndResetsWithoutDisarming)
{
    ASSERT_TRUE(press());
    const auto previous = tool->epoch.snapshot();
    router.suspend();
    EXPECT_FALSE(tool->epoch.matches(previous));
    EXPECT_EQ(tool->cancellations, 1);
    EXPECT_FALSE(move());
    EXPECT_FALSE(release());
    EXPECT_EQ(tool->releases, 0);
    EXPECT_TRUE(press());
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->releases, 1);
}

TEST_F(PointerToolRouterTests, EscapeCancelsWhileFocusLossIsForwarded)
{
    ASSERT_TRUE(press());
    QKeyEvent override(QEvent::ShortcutOverride, Qt::Key_Escape, Qt::NoModifier);
    EXPECT_TRUE(router.handleEvent(override, true));
    QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
    EXPECT_TRUE(router.handleEvent(escape, true));
    EXPECT_TRUE(release());

    ASSERT_TRUE(press());
    QFocusEvent focusOut(QEvent::FocusOut);
    EXPECT_FALSE(router.handleEvent(focusOut, true));
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->releases, 0);
    EXPECT_EQ(tool->cancellations, 2);
}

TEST_F(PointerToolRouterTests, UngrabAfterReleaseDoesNotRevokeCompletedAction)
{
    ASSERT_TRUE(press());
    ASSERT_TRUE(release());
    const auto completion = tool->epoch.snapshot();
    router.mouseUngrabbed();
    EXPECT_EQ(tool->releases, 1);
    EXPECT_EQ(tool->cancellations, 0);
    EXPECT_TRUE(tool->epoch.matches(completion));

    QFocusEvent lost(QEvent::FocusOut);
    EXPECT_FALSE(router.handleEvent(lost, true));
    EXPECT_FALSE(tool->epoch.matches(completion));
}

TEST_F(PointerToolRouterTests, UngrabCancelsAndAllowsAnotherPress)
{
    ASSERT_TRUE(press());
    router.mouseUngrabbed();
    EXPECT_TRUE(press());
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->presses, 2);
    EXPECT_EQ(tool->releases, 1);
    EXPECT_EQ(tool->cancellations, 1);
}

TEST_F(PointerToolRouterTests, DoubleClickDoesNotReachNativeAfterCapturedPress)
{
    ASSERT_TRUE(press());
    ASSERT_TRUE(release());
    router.setTool(nullptr);
    EXPECT_TRUE(send(QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton));
    EXPECT_TRUE(release());
    EXPECT_FALSE(press());
    EXPECT_FALSE(release());
}

TEST_F(PointerToolRouterTests, CapturedClickExplicitlyAllowsToolToOwnSecondPress)
{
    tool->permitsDouble = true;
    ASSERT_TRUE(press());
    ASSERT_TRUE(release());
    EXPECT_TRUE(send(QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton));
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->presses, 2);
    EXPECT_EQ(tool->releases, 2);
}

TEST_F(PointerToolRouterTests, ToolCapturesSecondPressButLeavesFirstClickToNative)
{
    tool->doubleOnly = true;
    EXPECT_FALSE(press());
    EXPECT_FALSE(release());
    EXPECT_FALSE(send(QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton, false));
    EXPECT_FALSE(release());
    ASSERT_TRUE(send(QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton));
    EXPECT_TRUE(move());
    EXPECT_TRUE(release());
    EXPECT_FALSE(release());
    EXPECT_EQ(tool->presses, 2);
    EXPECT_EQ(tool->moves, 1);
    EXPECT_EQ(tool->releases, 1);
}
TEST_F(PointerToolRouterTests, AdditionalButtonCancelsAndBothReleasesAreConsumed)
{
    ASSERT_TRUE(press());
    EXPECT_TRUE(send(QEvent::MouseButtonPress, Qt::RightButton, Qt::LeftButton | Qt::RightButton));
    EXPECT_TRUE(send(QEvent::MouseButtonRelease, Qt::LeftButton, Qt::RightButton));
    EXPECT_TRUE(send(QEvent::MouseButtonRelease, Qt::RightButton, Qt::NoButton));
    QContextMenuEvent mouseMenu(QContextMenuEvent::Mouse, QPoint(20, 25), QPoint(20, 25));
    EXPECT_TRUE(router.handleEvent(mouseMenu, true));
    QContextMenuEvent keyboardMenu(QContextMenuEvent::Keyboard, QPoint(20, 25), QPoint(20, 25));
    EXPECT_FALSE(router.handleEvent(keyboardMenu, true));
    EXPECT_FALSE(send(QEvent::MouseButtonPress, Qt::RightButton, Qt::RightButton));
    EXPECT_FALSE(router.handleEvent(mouseMenu, true));
    EXPECT_EQ(tool->cancellations, 1);
    EXPECT_EQ(tool->releases, 0);
}
TEST_F(PointerToolRouterTests, SecondClickToolDoesNotClaimInactiveMetatoolKeys)
{
    tool->doubleOnly = true;
    QKeyEvent nativeShortcut(QEvent::ShortcutOverride, Qt::Key_S, Qt::NoModifier);
    EXPECT_FALSE(router.handleEvent(nativeShortcut, true));
    EXPECT_FALSE(press());
    EXPECT_FALSE(release());
    EXPECT_TRUE(send(QEvent::MouseButtonDblClick, Qt::LeftButton, Qt::LeftButton));
    EXPECT_FALSE(router.handleEvent(nativeShortcut, true));
    EXPECT_TRUE(move());
    EXPECT_TRUE(release());
    EXPECT_EQ(tool->releases, 1);
    router.setTool(nullptr);
    EXPECT_FALSE(router.handleEvent(nativeShortcut, true));
}
TEST_F(PointerToolRouterTests, ScopedKeysAreAvailableOnlyToTheEligibleTool)
{
    QKeyEvent overrideEvent(QEvent::ShortcutOverride, Qt::Key_F, Qt::NoModifier);
    QKeyEvent pressEvent(QEvent::KeyPress, Qt::Key_F, Qt::NoModifier);
    QKeyEvent releaseEvent(QEvent::KeyRelease, Qt::Key_F, Qt::NoModifier);
    EXPECT_FALSE(router.handleEvent(overrideEvent, true)); // declined => native path
    EXPECT_FALSE(router.handleEvent(pressEvent, false));
    EXPECT_EQ(tool->keys, 1);
    tool->acceptsKey = true;
    EXPECT_TRUE(router.handleEvent(overrideEvent, true));
    EXPECT_TRUE(router.handleEvent(pressEvent, true));
    EXPECT_TRUE(router.handleEvent(releaseEvent, true));
    EXPECT_EQ(tool->keys, 4);

    const int resets = tool->resets;
    QFocusEvent focusOut(QEvent::FocusOut);
    EXPECT_FALSE(router.handleEvent(focusOut, true));
    EXPECT_EQ(tool->resets, resets + 1);
    router.setTool(nullptr);
    EXPECT_FALSE(router.handleEvent(pressEvent, true));
    EXPECT_EQ(tool->resets, resets + 2);
    EXPECT_EQ(tool->keys, 4);
}

#ifdef Q_OS_WIN
TEST(ScopedKeyEventTests, WindowsNumpadDigitWithoutQtFlagDoesNotArmMainRowMetatool)
{
    for (auto type : { QEvent::ShortcutOverride, QEvent::KeyPress, QEvent::KeyRelease }) {
        const QKeyEvent numpad(type, Qt::Key_7, Qt::NoModifier, 0x47, 0x67, 0, QStringLiteral("7"));
        const QKeyEvent row(type, Qt::Key_7, Qt::NoModifier, 0x08, 0x37, 0, QStringLiteral("7"));
        const auto n = normalizeScopedKeyEvent(numpad);
        const auto r = normalizeScopedKeyEvent(row);
        ASSERT_TRUE(n && r);
        EXPECT_EQ(n->key, QStringLiteral("7"));
        EXPECT_EQ(n->phase, r->phase);
        EXPECT_TRUE(n->keypad);
        EXPECT_FALSE(n->plain);
        EXPECT_FALSE(r->keypad);
        EXPECT_TRUE(r->plain);
    }
}
#endif

TEST(ScopedKeyEventTests, UsesLogicalKeyAndExposesNoTypedPayload)
{
    QKeyEvent event(QEvent::KeyPress, Qt::Key_F, Qt::KeypadModifier, QStringLiteral("unrelated"), true);
    const auto value = normalizeScopedKeyEvent(event);
    ASSERT_TRUE(value);
    EXPECT_EQ(value->phase, QStringLiteral("press"));
    EXPECT_EQ(value->key, QStringLiteral("F"));
    EXPECT_TRUE(value->keypad);
    EXPECT_TRUE(value->repeat);
    EXPECT_FALSE(value->plain);
}
}
}
