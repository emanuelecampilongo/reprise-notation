// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <map>
#include <optional>
#include <vector>

#include "engraving/types/types.h"
#include "mpe/events.h"

namespace mu::engraving { class EngravingItem; class Segment; }
namespace mu::notation { class INotationPlayback; }
namespace mu::playback { class IPlaybackController; }

namespace reprise {
using OnsetAuditionGroups = std::map<mu::engraving::InstrumentTrackId,
                                     std::vector<const mu::engraving::EngravingItem*> >;

OnsetAuditionGroups auditionGroups(const mu::engraving::Segment& onset,
                                   std::optional<mu::engraving::staff_idx_t> staff);
// Session owned by the view, separate from transport and short one-shot previews.
class HeldOnsetAudition
{
public:
    ~HeldOnsetAudition();
    bool change(const mu::engraving::Segment& onset, std::optional<mu::engraving::staff_idx_t> staff,
                const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback);
    void stop();

private:
    struct Release {
        muse::mpe::OffStreamChanges stream;
        muse::mpe::PlaybackEventsMap events;
    };
    std::vector<Release> m_release;
};

bool auditionOnset(const mu::engraving::Segment& onset, std::optional<mu::engraving::staff_idx_t> staff,
                   int milliseconds, const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback);
}
