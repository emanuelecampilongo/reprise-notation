// SPDX-License-Identifier: GPL-3.0-only
#include "onsetaudition.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/utils.h"
#include "notation/inotationplayback.h"
#include "playback/iplaybackcontroller.h"

using namespace mu::engraving;

namespace reprise {
OnsetAuditionGroups auditionGroups(const Segment& onset, std::optional<staff_idx_t> target)
{
    OnsetAuditionGroups groups;
    const auto* score = onset.score();
    const auto* measure = onset.measure();
    if (!score || !measure || !onset.isChordRestType() || !onset.enabled()
        || measure->isMMRest() || (target && *target >= score->nstaves())) {
        return groups;
    }
    for (staff_idx_t staff = 0; staff < score->nstaves(); ++staff) {
        if ((target && staff != *target) || !measure->visible(staff)) {
            continue;
        }
        for (track_idx_t track = staff * VOICES; track < (staff + 1) * VOICES; ++track) {
            const auto* item = onset.element(track);
            if (!item || !item->isChord() || !item->isPlayable()) {
                continue;
            }
            const auto id = makeInstrumentTrackId(item);
            if (id.isValid()) {
                groups[id].push_back(item);
            }
        }
    }
    return groups;
}

bool auditionOnset(const Segment& onset, std::optional<staff_idx_t> staff, int milliseconds,
                   const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback)
{
    if (milliseconds < 40 || milliseconds > 400 || !state.isPlaybackInited() || state.isPlaying()
        || state.currentMasterControlParams().muted) {
        return false;
    }
    const auto& tracks = state.instrumentTrackIdMap();
    bool triggered = false;
    for (const auto& [id, items] : auditionGroups(onset, staff)) {
        if (tracks.contains(id) && !state.currentTrackControlParams(id).muted) {
            // Off-stream events expire by duration. Never flush other
            // previews, move the transport or change mixer controls.
            playback.triggerEventsForItems(items, milliseconds * 1000, false);
            triggered = true;
        }
    }
    return triggered;
}
}
