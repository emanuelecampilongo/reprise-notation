// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

#include "async/notification.h"
#include "types/uri.h"
#include "modularity/imoduleinterface.h"

namespace mu::appshell {
class IExtensionInputActivity : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IExtensionInputActivity)
public:
    virtual bool hasActiveTool() const = 0;
    virtual bool isActiveTool(const muse::Uri& owner, const QString& script) const = 0;
    virtual muse::async::Notification activeToolChanged() const = 0;
};
}
