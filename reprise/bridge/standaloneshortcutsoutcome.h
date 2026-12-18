// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "types/val.h"

namespace reprise {
// The existing dialog may return a boolean outcome, never a route or page.
inline bool requestsStandaloneShortcuts(bool originallyGranted, bool editorSucceeded, const muse::Val& outcome)
{
    return originallyGranted && editorSucceeded && outcome.type() == muse::Val::Type::Bool && outcome.toBool();
}
}
