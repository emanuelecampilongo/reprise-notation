// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <string>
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
}
