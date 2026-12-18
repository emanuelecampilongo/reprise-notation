// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <map>
#include <optional>
#include <vector>

#include "engraving/types/types.h"

namespace mu::engraving { class EngravingItem; class Segment; }
namespace mu::notation { class INotationPlayback; }
namespace mu::playback { class IPlaybackController; }

namespace reprise {
using OnsetAuditionGroups = std::map<mu::engraving::InstrumentTrackId,
                                     std::vector<const mu::engraving::EngravingItem*> >;

OnsetAuditionGroups auditionGroups(const mu::engraving::Segment& onset,
                                   std::optional<mu::engraving::staff_idx_t> staff);
bool auditionOnset(const mu::engraving::Segment& onset, std::optional<mu::engraving::staff_idx_t> staff,
                   int milliseconds, const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback);
}
