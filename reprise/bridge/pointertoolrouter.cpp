// SPDX-License-Identifier: GPL-3.0-only
#include "pointertoolrouter.h"

#include <QKeyEvent>
#include <QMouseEvent>

namespace reprise {
void PointerToolRouter::setTool(std::shared_ptr<PointerTool> tool)
{
    if (m_tool != tool) {
        if (m_tool) {
            m_tool->resetInputState();
        }
        m_tool = std::move(tool);
        cancelGesture();
    }
}

bool PointerToolRouter::handleEvent(QEvent& event, bool canStartGesture)
{
    if (!canStartGesture) {
        cancelGesture();
    }

    switch (event.type()) {
    case QEvent::HoverEnter:
    case QEvent::HoverMove:
        if (canStartGesture && !m_ownsPointerSequence && m_tool) {
            m_tool->hover(static_cast<const QHoverEvent&>(event));
        }
        return false;
    case QEvent::HoverLeave:
        if (m_tool) m_tool->clearHover();
        return false;
    case QEvent::MouseButtonPress:
        if (m_tool) m_tool->clearHover();
        return press(static_cast<const QMouseEvent&>(event), canStartGesture);
    case QEvent::MouseButtonDblClick:
        if (m_tool) m_tool->clearHover();
        if (m_ownsPointerSequence && static_cast<const QMouseEvent&>(event).button() == Qt::LeftButton) {
            // Some Qt delivery paths notify both press and double-click for
            // the same second button-down. That is not another pointer grab.
            return true;
        }
        if (m_previousLeftPressConsumed && static_cast<const QMouseEvent&>(event).button() == Qt::LeftButton) {
            if (m_tool && m_tool->completedClickAllowsDoublePress()
                && press(static_cast<const QMouseEvent&>(event), canStartGesture)) return true;
            cancelGesture();
            m_ownsPointerSequence = true;
            return true;
        }
        // A tool may opt into the second press while leaving the first click native.
        return press(static_cast<const QMouseEvent&>(event), canStartGesture);
    case QEvent::MouseMove:
        if (!m_ownsPointerSequence) {
            return false;
        }
        if (const auto& mouseEvent = static_cast<const QMouseEvent&>(event); mouseEvent.buttons() == Qt::NoButton) {
            mouseUngrabbed();
        } else if (auto tool = m_activeTool) {
            tool->move(mouseEvent);
        }
        return true;
    case QEvent::MouseButtonRelease:
        return release(static_cast<const QMouseEvent&>(event));
    case QEvent::ContextMenu:
        return m_suppressMouseContextMenu && static_cast<const QContextMenuEvent&>(event).reason() == QContextMenuEvent::Mouse;
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress:
        if (event.type() == QEvent::KeyPress && m_tool) m_tool->clearHover();
        if (m_ownsPointerSequence && static_cast<const QKeyEvent&>(event).key() == Qt::Key_Escape) {
            if (event.type() == QEvent::KeyPress) {
                cancelGesture();
            }
            return true;
        }
        return canStartGesture && m_tool && m_tool->key(static_cast<const QKeyEvent&>(event));
    case QEvent::KeyRelease:
        return canStartGesture && m_tool && m_tool->key(static_cast<const QKeyEvent&>(event));
    case QEvent::FocusOut:
    case QEvent::WindowDeactivate:
        cancelGesture();
        return false;
    default:
        return false;
    }
}

bool PointerToolRouter::press(const QMouseEvent& event, bool canStartGesture)
{
    if (event.button() == Qt::RightButton) {
        m_suppressMouseContextMenu = m_ownsPointerSequence;
    }
    if (m_ownsPointerSequence) {
        // A second button during a captured gesture cancels the tool.
        // Its events still belong to the captured sequence.
        cancelGesture();
        return true;
    }
    if (event.button() != Qt::LeftButton) {
        return false;
    }

    auto tool = m_tool;
    m_previousLeftPressConsumed = canStartGesture && tool && event.buttons() == Qt::LeftButton
                                  && event.source() == Qt::MouseEventNotSynthesized && tool->begin(event);
    m_ownsPointerSequence = m_previousLeftPressConsumed;
    if (m_ownsPointerSequence) {
        if (tool == m_tool) {
            m_activeTool = std::move(tool);
        } else {
            tool->cancel();
        }
    }
    return m_ownsPointerSequence;
}

bool PointerToolRouter::release(const QMouseEvent& event)
{
    if (!m_ownsPointerSequence) {
        return false;
    }
    if (event.buttons() == Qt::NoButton) {
        m_ownsPointerSequence = false;
        auto tool = std::move(m_activeTool);
        if (tool) {
            if (event.button() == Qt::LeftButton) {
                tool->finish(event);
            } else {
                tool->cancel();
            }
        }
    }
    return true;
}

void PointerToolRouter::cancelGesture()
{
    if (m_tool) {
        m_tool->resetInputState();
    }
    if (auto tool = std::move(m_activeTool)) {
        tool->cancel();
    }
}

void PointerToolRouter::suspend()
{
    m_ownsPointerSequence = false;
    m_previousLeftPressConsumed = false;
    m_suppressMouseContextMenu = false;
    cancelGesture();
}

void PointerToolRouter::mouseUngrabbed()
{
    // Qt Quick can end the grab after delivering a complete release.
    // Do not revoke a deferred action from an already completed sequence.
    // Loss of a still-owned grab, focus loss and tool changes cancel as before.
    if (!m_ownsPointerSequence) {
        return;
    }
    m_ownsPointerSequence = false;
    cancelGesture();
}
}
