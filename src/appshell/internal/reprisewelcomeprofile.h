// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "reprisewelcomestate.h"
#include "global/settings.h"

namespace mu::appshell {
inline RepriseWelcomeState repriseWelcomeState()
{
    const auto profileFile = muse::settings()->filePath().toQString();
    return RepriseWelcomeState(profileFile.isEmpty() ? QString() : profileFile + QStringLiteral(".reprise-identity.ini"));
}
}
