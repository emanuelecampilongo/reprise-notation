// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <string>
#include <QKeySequence>
#include "shortcuts_v2/shortcutstypes.h"

namespace reprise {
// No value means another command owns the effective sequence. An engaged,
// empty value means there is no native fallback to replay. Editing-only
// assignments may be ignored only by a caller that proved it is outside
// that editing context.
inline std::optional<std::string> scopedNativeFallback(const muse::shortcuts::ShortcutList& effective,
                                                       const std::string& allowedCommand,
                                                       const std::string& provenInactiveScope = {})
{
    // The stock scope resolver gives PLAYBACK priority over NAVIGATION.
    // Ignore only its specific losing Space assignment, and only while a
    // real playback assignment still owns this sequence. A removed playback
    // assignment or any other user binding must still go through Qt.
    bool hasPlaybackBinding = false;
    for (const auto& row : effective) {
        if (row.scope == "PLAYBACK" && row.command.toString() == allowedCommand) {
            hasPlaybackBinding = true;
            break;
        }
    }

    bool found = false;
    for (const auto& row : effective) {
        if (!provenInactiveScope.empty() && row.scope == provenInactiveScope) continue;
        if (hasPlaybackBinding && row.scope == "NAVIGATION"
            && row.command.toString() == "command://navigation/trigger-control") continue;
        if (allowedCommand.empty() || row.command.toString() != allowedCommand) return {};
        found = true;
    }
    return found ? allowedCommand : std::string();
}

// Caller has proved that the score, not a control or note/text editor,
// owns focus. Require the registered stock binding; any other active
// command or multi-stroke prefix keeps its native routing.
inline bool scopedSelectionActivationBinding(const muse::shortcuts::ShortcutList& effective,
                                              const muse::shortcuts::ShortcutList& all,
                                              const QKeySequence& physical, const QKeySequence& base)
{
    bool stock = false;
    for (const auto& row : effective) {
        const auto command = row.command.toString();
        if ((row.scope == "NAVIGATION" && command == "command://navigation/trigger-control")
            || row.scope == "NOTATION_TEXT_EDITING" || row.scope == "NOTATION_NOTE_INPUT") continue;
        if (row.scope != "NOTATION" || command != "command://notation/toggle-system-break") return false;
        stock = true;
    }
    if (!stock) return false;
    for (const auto& row : all) {
        for (const auto& candidate : row.sequences) {
            const auto shortcut = QKeySequence::fromString(QString::fromStdString(candidate), QKeySequence::PortableText);
            if (physical.matches(shortcut) == QKeySequence::PartialMatch
                || base.matches(shortcut) == QKeySequence::PartialMatch) return false;
        }
    }
    return true;
}
}
