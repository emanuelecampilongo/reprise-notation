// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <utility>
#include <QString>
#include "notation/inotationnoteinput.h"

namespace reprise {
// Validate a native duration identifier, without assigning any shortcut or input policy.
inline std::optional<mu::engraving::DurationType> preparedDurationFromId(const QString& id)
{
    using D = mu::engraving::DurationType;
    static const std::pair<const char*, D> values[] = {
        {"longa", D::V_LONG}, {"breve", D::V_BREVE}, {"whole", D::V_WHOLE},
        {"half", D::V_HALF}, {"quarter", D::V_QUARTER}, {"eighth", D::V_EIGHTH},
        {"16th", D::V_16TH}, {"32nd", D::V_32ND}, {"64th", D::V_64TH}, {"128th", D::V_128TH},
        {"256th", D::V_256TH}, {"512th", D::V_512TH}, {"1024th", D::V_1024TH}
    };
    for (const auto& candidate : values) {
        if (id == QLatin1StringView(candidate.first)) return candidate.second;
    }
    return {};
}

// A scripted transition to pitch-by-name uses the native non-mutating
// preparation API. The shortcut probe must not switch modes or edit the score.
inline bool prepareDurationAfterMethodSwitch(mu::notation::INotationNoteInput& input,
                                             mu::notation::NoteInputMethod from, mu::engraving::DurationType duration,
                                             bool commit)
{
    using Method = mu::notation::NoteInputMethod;
    const mu::engraving::TDuration pending(duration);
    if (!input.isNoteInputMode() || !input.usingNoteInputMethod(from) || from == Method::BY_NOTE_NAME
        || !pending.isValid() || pending.isZero() || pending.isMeasure()) return false;
    if (commit) {
        input.setNoteInputMethod(Method::BY_NOTE_NAME);
        if (input.usingNoteInputMethod(Method::BY_NOTE_NAME)) {
            if (!input.prepareDuration(duration)) input.setNoteInputMethod(from);
        }
    }
    return true; // An admitted operation never falls through to a score mutation.
}
}
