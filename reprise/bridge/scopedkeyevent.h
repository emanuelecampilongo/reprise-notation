// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "scopedkeyboardplatform.h"

#include <optional>

#include <QKeyEvent>
#include <QKeySequence>
#include <QString>

namespace reprise {
// Script lease event: normalized logical key only. No raw event, scancode,
// text input, global shortcuts, or native keyboard handle reaches the bundle.
struct ScopedKeyEvent {
    QString phase;
    QString key;
    bool plain = false;
    bool keypad = false;
    bool repeat = false;
};

// Only single-stroke shortcuts in the focused editor. Escape is reserved
// for cancelling capture/tools; Meta and AltGr remain under platform control.
inline QString portableScopedShortcut(int key, Qt::KeyboardModifiers modifiers)
{
    constexpr auto allowed = Qt::ShiftModifier | Qt::ControlModifier | Qt::AltModifier | Qt::KeypadModifier;
    if (key == 0 || key == Qt::Key_unknown || key == Qt::Key_Escape
        || key == Qt::Key_Shift || key == Qt::Key_Control || key == Qt::Key_Alt
        || key == Qt::Key_AltGr || key == Qt::Key_Meta || (modifiers & ~allowed)
        || (modifiers.testFlag(Qt::AltModifier) && modifiers.testFlag(Qt::ControlModifier))
        || (key == Qt::Key_F4 && modifiers.testFlag(Qt::AltModifier))) {
        return {};
    }
    return QKeySequence(QKeyCombination(modifiers, Qt::Key(key))).toString(QKeySequence::PortableText);
}

inline std::optional<ScopedKeyEvent> normalizeScopedKeyEvent(const QKeyEvent& event)
{
    QString phase;
    switch (event.type()) {
    case QEvent::ShortcutOverride: phase = QStringLiteral("override"); break;
    case QEvent::KeyPress: phase = QStringLiteral("press"); break;
    case QEvent::KeyRelease: phase = QStringLiteral("release"); break;
    default: return {};
    }

    const int key = event.key();
    if (key == Qt::Key_unknown || key == 0) {
        return {};
    }

    const auto modifiers = event.modifiers();
    const QString name = QKeySequence(QKeyCombination::fromCombined(key)).toString(QKeySequence::PortableText);
    if (name.isEmpty()) {
        return {};
    }
    // Windows can send a native numpad virtual key without the Qt modifier.
    // Keep that event out of the main-row MetaTools; names remain logical.
    const auto vk = event.nativeVirtualKey();
    const bool keypad = modifiers.testFlag(Qt::KeypadModifier) || windowsKeypadDigit(vk).has_value()
                        || windowsKeypadDivide(vk) || windowsKeypadAdd(vk) || windowsKeypadDecimal(vk);
    return ScopedKeyEvent { phase, name, modifiers == Qt::NoModifier && !keypad, keypad, event.isAutoRepeat() };
}
}
