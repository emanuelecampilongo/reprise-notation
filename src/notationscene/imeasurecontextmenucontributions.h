// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <vector>

#include "modularity/imoduleinterface.h"
#include "rcommand/commandtypes.h"
#include "types/string.h"

namespace mu::notation {
class IMeasureContextMenuContributions : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IMeasureContextMenuContributions)
public:
    struct Action {
        muse::rcommand::Command command;
        muse::String title;
        bool enabled = true;
        bool separatorBefore = false;
    };

    struct Menu {
        std::vector<Action> actions;
        muse::String heading;
        bool replacesDefault = false;
    };

    // Optional presentation only: a command must already be registered.
    // The host uses the native menu when no applicable actions are returned.
    virtual Menu menu() const = 0;
};
}
