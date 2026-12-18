// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "async/notification.h"
#include "modularity/imoduleinterface.h"
#include "internal/palette.h"

namespace mu::palette {
// A view filter only: no mutation of the model, preferences, or scores.
class IPaletteViewFilter : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IPaletteViewFilter)
public:
    virtual ~IPaletteViewFilter() = default;
    virtual bool hides(Palette::Type) const = 0;
    virtual bool hides(const engraving::EngravingItem&) const = 0;
    virtual muse::async::Notification changed() const = 0;
};
}
