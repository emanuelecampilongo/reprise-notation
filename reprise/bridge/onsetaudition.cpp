// SPDX-License-Identifier: GPL-3.0-only
#include "onsetaudition.h"

#include <algorithm>
#include <utility>
#include "async/asyncable.h"

#include "engraving/dom/chord.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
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
    const auto tick = onset.tick();
    const staff_idx_t firstStaff = target.value_or(0);
    const staff_idx_t endStaff = target ? firstStaff + 1 : score->nstaves();
    for (staff_idx_t staff = firstStaff; staff < endStaff; ++staff) {
        if (!measure->visible(staff)) {
            continue;
        }
        for (track_idx_t track = staff * VOICES; track < (staff + 1) * VOICES; ++track) {
            // Different staves and voices can be sustaining while the pointer
            // crosses another attack. Find the last event in this voice, not
            // just events that start at the sampled segment. Limit lookback to
            // this measure: a duration crossing the barline has a written
            // continuation here, and empty voices must not scan the score.
            for (const Segment* seg = &onset; seg; seg = seg->prev()) {
                if (!seg->enabled() || !seg->isChordRestType()) {
                    continue;
                }
                const auto* item = seg->element(track);
                if (!item || !item->isChordRest()) {
                    continue;
                }
                // A rest or an expired/muted chord ends the search; never
                // resurrect an earlier chord in the same voice.
                if (item->isChord() && item->isPlayable() && toChord(item)->endTick() > tick) {
                    const auto id = makeInstrumentTrackId(item);
                    if (id.isValid()) {
                        const auto& notes = toChord(item)->notes();
                        if (!notes.empty() && std::all_of(notes.cbegin(), notes.cend(), [](const Note* note) { return note->play(); })) {
                            groups[id].push_back(item);
                        } else {
                            for (const auto* note : notes) {
                                if (note->play()) groups[id].push_back(note);
                            }
                        }
                    }
                }
                break;
            }
        }
    }
    return groups;
}

HeldOnsetAudition::~HeldOnsetAudition()
{
    stop();
}

void HeldOnsetAudition::stop()
{
    auto release = std::exchange(m_release, {});
    for (auto& item : release) {
        item.stream.send(item.events, false);
    }
}

bool HeldOnsetAudition::change(const Segment& onset, std::optional<staff_idx_t> staff,
                               const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback)
{
    stop();
    if (!state.isPlaybackInited() || state.isPlaying() || state.currentMasterControlParams().muted) {
        return false;
    }

    using namespace muse::mpe;
    const auto& tracks = state.instrumentTrackIdMap();
    for (const auto& [id, items] : auditionGroups(onset, staff)) {
        if (!tracks.contains(id) || state.currentTrackControlParams(id).muted) {
            continue;
        }
        // Capture the exact native note-on events synchronously on the notation
        // thread. Retain only value-based note-offs and their original stream,
        // never score pointers (the score can change before release).
        Release release{ playback.trackPlaybackData(id).offStream, {} };
        muse::async::Asyncable capture;
        release.stream.onReceive(&capture, [&release](const PlaybackEventsMap& events, bool) {
            for (const auto& entry : events) {
                for (const auto& event : entry.second) {
                    const auto* note = std::get_if<muse::mpe::NoteEvent>(&event);
                    if (!note || !note->arrangementCtx().hasStart() || note->arrangementCtx().hasEnd()) {
                        continue;
                    }
                    auto arrangement = note->arrangementCtx();
                    arrangement.actualTimestamp = arrangement.nominalTimestamp = 0;
                    arrangement.actualDuration = arrangement.nominalDuration = 0;
                    auto pitch = note->pitchCtx();
                    auto expression = note->expressionCtx();
                    release.events[0].emplace_back(muse::mpe::NoteEvent(std::move(arrangement), std::move(pitch), std::move(expression)));
                }
            }
        });
        playback.triggerEventsForItems(items, INFINITE_DURATION, false);
        release.stream.disconnect(&capture);
        if (!release.events.empty()) {
            m_release.push_back(std::move(release));
        }
    }
    return !m_release.empty();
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
