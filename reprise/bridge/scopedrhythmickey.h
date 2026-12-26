// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "scopedkeyevent.h"
#include "scopedkeyboardplatform.h"

namespace reprise {
// This boundary is for the trusted rhythmic callback only. Do not feed
// layout text or a relaxed modifier check to the general notation tools.
struct RhythmicKeyEvent {
    ScopedKeyEvent logical;
    bool layoutBracket = false;
};

inline std::optional<RhythmicKeyEvent> normalizeRhythmicKeyEvent(const QKeyEvent& event)
{
    if (event.type() != QEvent::ShortcutOverride && event.type() != QEvent::KeyPress) {
        return {};
    }

    auto logical = normalizeScopedKeyEvent(event);
    if (!logical) return {};
    const auto mods = event.modifiers();
    // The asterisk is a logical symbol; accept either keyboard location
    // without relaxing shifted numeric input or Ctrl+Alt/AltGr.
    if (event.key() == Qt::Key_Asterisk
        && (event.text().isEmpty() || event.text() == QStringLiteral("*"))
        && (mods == Qt::NoModifier || mods == Qt::ShiftModifier || mods == Qt::KeypadModifier)) {
        return RhythmicKeyEvent { *logical, false };
    }
    if ((event.key() == Qt::Key_0 || event.key() == Qt::Key_Insert)
        && mods == (Qt::ShiftModifier | Qt::KeypadModifier)) {
        logical->key = QStringLiteral("0"); // Shift reverses Num Lock on some layouts.
        return RhythmicKeyEvent { *logical, false };
    }
    // Expose the physical origin of ordinary keypad digits to the scoped policy.
    // Operators and unrecognized modifier combinations keep native dispatch.
    const auto nativePadDigit = windowsKeypadDigit(event.nativeVirtualKey());
    const bool logicalDigit = event.key() >= Qt::Key_0 && event.key() <= Qt::Key_9;
    if (logicalDigit && (logical->keypad || nativePadDigit)) {
        const auto unkeypad = mods & ~Qt::KeyboardModifiers(Qt::KeypadModifier);
        if ((unkeypad != Qt::NoModifier && unkeypad != Qt::ControlModifier)
            || (nativePadDigit && int(event.key()) != *nativePadDigit)) return {};
        logical->keypad = true;
        logical->plain = false;
        return RhythmicKeyEvent { *logical, false };
    }
    // The logical arithmetic symbol is explicitly exposed; the scoped policy
    // chooses whether to use it. Divide and unrelated keypad operators stay native.
    if ((event.key() == Qt::Key_Plus || event.key() == Qt::Key_Minus)
        && (mods & ~(Qt::ShiftModifier | Qt::KeypadModifier)) == Qt::NoModifier
        && (event.text().isEmpty() || event.text() == logical->key)) {
        return RhythmicKeyEvent { *logical, false };
    }
    // Expose an unmodified decimal key as a logical decimal symbol while
    // retaining its keypad identity. A native decimal can produce a comma
    // under locale-specific layouts; an ordinary row comma stays distinct.
    const bool nativeDecimal = windowsKeypadDecimal(event.nativeVirtualKey());
    if (logical->keypad && (event.key() == Qt::Key_Period
                            || (nativeDecimal && event.key() == Qt::Key_Comma))) {
        if ((mods & ~Qt::KeyboardModifiers(Qt::KeypadModifier)) != Qt::NoModifier
            || (!event.text().isEmpty() && event.text() != QStringLiteral(".")
                && !(nativeDecimal && event.text() == QStringLiteral(",")))) return {};
        logical->key = QStringLiteral(".");
        logical->plain = false;
        return RhythmicKeyEvent { *logical, false };
    }
    if (logical->keypad || nativePadDigit) return {};
    if (event.key() == Qt::Key_Insert && mods == Qt::NoModifier) {
        logical->key = QStringLiteral("Insert");
    }

    const QString left = QStringLiteral("[");
    const QString right = QStringLiteral("]");
    const bool logicalBracket = logical->key == left || logical->key == right;
    const QString text = event.text();

    if (logical->plain) {
        if (logicalBracket && !text.isEmpty() && text != logical->key) {
            return {}; // Don't reinterpret inconsistent key/text pairs.
        }
        return RhythmicKeyEvent { *logical, false };
    }

    if (event.modifiers() == Qt::ControlModifier || event.modifiers() == (Qt::ControlModifier | Qt::ShiftModifier)) {
        return RhythmicKeyEvent { *logical, false }; // Existing plain policies still pass these through.
    }

    // A scoped policy may distinguish shifted letter commands from plain pitch input.
    if (mods == Qt::ShiftModifier && event.key() >= Qt::Key_A && event.key() <= Qt::Key_Z) {
        return RhythmicKeyEvent { *logical, false };
    }

    // Only the rhythmic lease may opt into shift-arrow navigation.
    if (event.modifiers() == Qt::ShiftModifier && (event.key() == Qt::Key_Left || event.key() == Qt::Key_Right
                                                    || event.key() == Qt::Key_Up || event.key() == Qt::Key_Down)) {
        return RhythmicKeyEvent { *logical, false };
    }

    // A logical equal sign can carry Shift on keyboard layouts such as
    // Italian; do not broaden allowance to shifted row digits generally.
    if (event.modifiers() == Qt::ShiftModifier && event.key() == Qt::Key_Equal
        && (text.isEmpty() || text == QStringLiteral("="))) {
        return RhythmicKeyEvent { *logical, false };
    }

    // Admit the layout's shifted row slash to the rhythmic policy. Do not treat
    // a dedicated slash key, keypad divide, or a synthetic event as a row digit.
    if (mods == Qt::ShiftModifier && event.key() == Qt::Key_Slash
        && (text.isEmpty() || text == QStringLiteral("/"))) {
        if (const auto digit = currentLayoutShiftedRowDigit(L'/'); digit && event.nativeVirtualKey() == unsigned(*digit)) {
            return RhythmicKeyEvent { *logical, false };
        }
    }

    // Qt's explicitly distinguished group/AltGr modifier is safe. Ctrl+Alt,
    // even with literal bracket text, is ambiguous on Windows and stays native.
    if (event.modifiers() != Qt::GroupSwitchModifier || (text != left && text != right)
        || (logicalBracket && text != logical->key) || event.key() == Qt::Key_AltGr) {
        return {};
    }

    logical->key = text; // This is a literal layout symbol, never a physical-key alias.
    return RhythmicKeyEvent { *logical, true };
}
}
