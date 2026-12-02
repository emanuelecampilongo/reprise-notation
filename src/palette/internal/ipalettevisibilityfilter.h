// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "async/notification.h"
#include "modularity/imoduleinterface.h"
#include "palette.h"

namespace mu::palette {
class IPaletteVisibilityFilter : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IPaletteVisibilityFilter)
public:
    virtual bool hides(Palette::Type type) const = 0;
    virtual bool hides(const engraving::EngravingItem&) const { return false; }
    virtual void nativeElementApplied() {}
    virtual muse::async::Notification changed() const = 0;
};
}
