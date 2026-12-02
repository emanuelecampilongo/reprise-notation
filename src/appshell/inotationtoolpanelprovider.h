// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QUrl>

#include "async/notification.h"

#include "modularity/imoduleinterface.h"

namespace mu::appshell {
class INotationToolPanelProvider : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(INotationToolPanelProvider)
public:
    virtual QUrl source() const = 0;
    virtual QString title() const = 0;
    virtual bool isVisible() const = 0;
    virtual muse::async::Notification visibilityChanged() const = 0;
    virtual QUrl sidePanelSource() const { return {}; }
    virtual QString sidePanelTitle() const { return {}; }
    virtual bool sidePanelVisible() const { return false; }
    virtual void sidePanelClosed() {}
};
}
