// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "modularity/imoduleinterface.h"

namespace mu::appshell {
// Native installation service, unavailable to arbitrary API2 scripts.
// The product-level Help command owns user confirmation and scheduling.
class IInstalledExtensionDefaults : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IInstalledExtensionDefaults)
public:
    virtual ~IInstalledExtensionDefaults() = default;
    virtual bool restoreInstalledDefaults() = 0;
};
}
