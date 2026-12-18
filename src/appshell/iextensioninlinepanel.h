// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <QString>
#include "async/notification.h"
#include "modularity/imoduleinterface.h"

namespace mu::appshell {
// A short-lived extension surface inside, not alongside, the existing
// notation dock. Only the trusted host can issue a revocable panel ticket.
class IExtensionInlinePanel : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IExtensionInlinePanel)
public:
    virtual ~IExtensionInlinePanel() = default;
    virtual QString inlinePanelTicket() const = 0;
    virtual QString inlinePanelTitle() const = 0;
    virtual void closeInlinePanel() = 0;
    virtual muse::async::Notification inlinePanelChanged() const = 0;
};
}
