// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <map>
#include <memory>
#include <set>
#include "audio/common/audiotypes.h"
#include <optional>
#include <vector>

#include "engraving/types/types.h"
#include "mpe/events.h"

namespace muse::audio { class IPlayback; }
namespace mu::engraving { class Chord; class EngravingItem; class Segment; }
namespace mu::notation { class INotationPlayback; }
namespace mu::playback { class IPlaybackController; }

namespace reprise {
using OnsetAuditionGroups = std::map<mu::engraving::InstrumentTrackId,
                                     std::vector<const mu::engraving::EngravingItem*> >;

// A value snapshot avoids retaining score pointers across a committed edit.
std::vector<int> chordSoundingPitches(const mu::engraving::Chord& chord);
bool auditionChangedChordPitches(const std::vector<int>& before, const mu::engraving::Chord& after,
                                 mu::playback::IPlaybackController& state);

OnsetAuditionGroups auditionGroups(const mu::engraving::Segment& onset,
                                   std::optional<mu::engraving::staff_idx_t> staff);
// Retains explicit audio tracks for an off-stream preview only. Multiple
// gestures have independent scopes; a short grace period lets queued
// note-offs and finite events reach the synthesizer before idle filtering.
class IdlePreviewScope
{
public:
    IdlePreviewScope() = default;
    ~IdlePreviewScope();
    IdlePreviewScope(const IdlePreviewScope&) = delete;
    IdlePreviewScope& operator=(const IdlePreviewScope&) = delete;
    void retain(const std::shared_ptr<muse::audio::IPlayback>& audio, const muse::audio::TrackIdList& tracks);
    void release(int graceMs = 750);
private:
    uint64_t m_scope = 0;
    std::weak_ptr<muse::audio::IPlayback> m_audio;
    std::set<muse::audio::TrackId> m_tracks;
};

// Session owned by the view, separate from transport and short one-shot previews.
class HeldOnsetAudition
{
public:
    ~HeldOnsetAudition();
    bool change(const mu::engraving::Segment& onset, std::optional<mu::engraving::staff_idx_t> staff,
                const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback,
                const std::shared_ptr<muse::audio::IPlayback>& audio = {});
    void stop();

private:
    struct Release {
        muse::mpe::OffStreamChanges stream;
        muse::mpe::PlaybackEventsMap events;
    };
    void releaseNotes();
    std::vector<Release> m_release;
    IdlePreviewScope m_idleScope;
};

bool auditionOnset(const mu::engraving::Segment& onset, std::optional<mu::engraving::staff_idx_t> staff,
                   int milliseconds, const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback,
                   const std::shared_ptr<muse::audio::IPlayback>& audio = {});
}
