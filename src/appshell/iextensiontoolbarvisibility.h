// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <string>

#include "async/notification.h"
#include "modularity/imoduleinterface.h"
#include "types/uri.h"

namespace mu::appshell {
// Optional presentation-only filter. It cannot supply or remove commands.
class IExtensionToolbarVisibility : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IExtensionToolbarVisibility)
public:
    virtual bool isHidden(const muse::Uri& bundle, const std::string& action) const = 0;
    virtual muse::async::Notification changed() const = 0;
};
}