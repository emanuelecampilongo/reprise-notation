// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "notationscene/qml/MuseScore/NotationScene/inotationviewinputhook.h"

class QKeyEvent;
class QMouseEvent;

namespace reprise {
class PointerTool
{
public:
    virtual ~PointerTool() = default;
    virtual bool begin(const QMouseEvent& event) = 0;
    virtual void move(const QMouseEvent& event) = 0;
    virtual void finish(const QMouseEvent& event) = 0;
    virtual void cancel() = 0;
    virtual bool key(const QKeyEvent&) { return false; }
    virtual void resetInputState() {}
};

class PointerToolRouter final : public mu::notation::INotationViewInputHook
{
public:
    void setTool(std::shared_ptr<PointerTool> tool);
    bool handleEvent(QEvent& event, bool canStartGesture) override;
    void cancelGesture() override;
    void mouseUngrabbed() override;
    void suspend();

private:
    bool press(const QMouseEvent& event, bool canStartGesture);
    bool release(const QMouseEvent& event);

    std::shared_ptr<PointerTool> m_tool;
    std::shared_ptr<PointerTool> m_activeTool;
    bool m_ownsPointerSequence = false;
    bool m_previousLeftPressConsumed = false;
    bool m_suppressMouseContextMenu = false;
};
}
