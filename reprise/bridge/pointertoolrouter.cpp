// SPDX-License-Identifier: GPL-3.0-only
#include "pointertoolrouter.h"

#include <QKeyEvent>
#include <QMouseEvent>

namespace reprise {
void PointerToolRouter::setTool(std::shared_ptr<PointerTool> tool)
{
    if (m_tool != tool) {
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
    case QEvent::MouseButtonPress:
        return press(static_cast<const QMouseEvent&>(event), canStartGesture);
    case QEvent::MouseButtonDblClick:
        if (m_previousLeftPressConsumed && static_cast<const QMouseEvent&>(event).button() == Qt::LeftButton) {
            cancelGesture();
            m_ownsPointerSequence = true;
            return true;
        }
        return m_ownsPointerSequence;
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
        if (m_ownsPointerSequence && static_cast<const QKeyEvent&>(event).key() == Qt::Key_Escape) {
            if (event.type() == QEvent::KeyPress) {
                cancelGesture();
            }
            return true;
        }
        return false;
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
    if (auto tool = std::move(m_activeTool)) {
        tool->cancel();
    }
}

void PointerToolRouter::mouseUngrabbed()
{
    m_ownsPointerSequence = false;
    cancelGesture();
}
}
