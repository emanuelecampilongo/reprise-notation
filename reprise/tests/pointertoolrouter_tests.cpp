// SPDX-License-Identifier: GPL-3.0-only
#include <gtest/gtest.h>
#include <QKeyEvent>
#include <QMouseEvent>

#include "pointertoolrouter.h"

namespace reprise {
namespace {
class TestTool final : public PointerTool
{
public:
    bool begin(const QMouseEvent&) override { ++presses; return accepts; }
    void move(const QMouseEvent&) override { ++moves; }
    void finish(const QMouseEvent&) override { ++releases; }
    void cancel() override { ++cancellations; }

    bool accepts = true;
    int presses = 0;
    int moves = 0;
    int releases = 0;
    int cancellations = 0;
};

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
}
}
