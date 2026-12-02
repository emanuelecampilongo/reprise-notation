// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>

#include "modularity/imoduleinterface.h"

class QEvent;

namespace mu::notation {
class IControlledView;

class INotationViewInputHook
{
public:
    virtual ~INotationViewInputHook() = default;

    // The hook owns every event it consumes, including the end of a captured gesture.
    virtual bool handleEvent(QEvent& event, bool canStartGesture) = 0;
    virtual void cancelGesture() = 0;
    virtual void mouseUngrabbed() = 0;
};

class INotationViewInputHookProvider : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(INotationViewInputHookProvider)
public:
    virtual std::unique_ptr<INotationViewInputHook> create(IControlledView& view) = 0;
};
}
