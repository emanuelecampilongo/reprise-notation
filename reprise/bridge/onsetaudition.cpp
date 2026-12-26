// SPDX-License-Identifier: GPL-3.0-only
#include "onsetaudition.h"

#include <algorithm>
#include <atomic>
#include <QCoreApplication>
#include <QTimer>
#include "audio/main/iplayback.h"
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
std::vector<int> chordSoundingPitches(const Chord& chord)
{
    std::vector<int> result;
    result.reserve(chord.notes().size());
    for (const auto* note : chord.notes()) {
        if (note->play()) result.push_back(note->pitch());
    }
    std::sort(result.begin(), result.end());
    return result;
}

bool auditionChangedChordPitches(const std::vector<int>& before, const Chord& after,
                                 mu::playback::IPlaybackController& state)
{
    const auto pitches = chordSoundingPitches(after);
    if (pitches.empty() || pitches == before || !state.isPlaybackInited() || state.isPlaying()) return false;
    std::vector<const EngravingItem*> items;
    for (const auto* note : after.notes()) {
        if (note->play()) items.push_back(note);
    }
    // Native edit audition checks the user's sound-on-edit preferences, routes the
    // real score notes by their instrument and does not synthesize another voice.
    state.playElements(items);
    return true;
}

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

namespace {
std::atomic<uint64_t> nextIdleScope{1};

OnsetAuditionGroups audibleGroups(const Segment& onset, std::optional<staff_idx_t> staff,
                                 const mu::playback::IPlaybackController& state)
{
    auto groups = auditionGroups(onset, staff);
    const auto& tracks = state.instrumentTrackIdMap();
    std::erase_if(groups, [&](const auto& group) {
        return !tracks.contains(group.first) || state.currentTrackControlParams(group.first).muted;
    });
    return groups;
}

muse::audio::TrackIdList trackIds(const OnsetAuditionGroups& groups, const mu::playback::IPlaybackController& state)
{
    muse::audio::TrackIdList result;
    result.reserve(groups.size());
    const auto& tracks = state.instrumentTrackIdMap();
    for (const auto& group : groups) {
        result.push_back(tracks.at(group.first));
    }
    return result;
}
}

IdlePreviewScope::~IdlePreviewScope()
{
    release();
}

void IdlePreviewScope::retain(const std::shared_ptr<muse::audio::IPlayback>& audio,
                              const muse::audio::TrackIdList& tracks)
{
    if (!audio || tracks.empty()) {
        return;
    }
    if (m_scope && m_audio.lock() != audio) {
        release();
    }
    if (!m_scope) {
        m_scope = nextIdleScope.fetch_add(1, std::memory_order_relaxed);
        m_audio = audio;
    }
    const auto before = m_tracks.size();
    m_tracks.insert(tracks.begin(), tracks.end());
    if (m_tracks.size() != before) {
        audio->setIdleProcessingScope(m_scope, muse::audio::TrackIdList(m_tracks.begin(), m_tracks.end()));
    }
}

void IdlePreviewScope::release(int graceMs)
{
    const auto scope = std::exchange(m_scope, 0);
    const auto weak = std::exchange(m_audio, {});
    m_tracks.clear();
    if (!scope) {
        return;
    }
    auto clear = [weak, scope]() {
        if (const auto audio = weak.lock()) {
            audio->setIdleProcessingScope(scope, {});
        }
    };
    if (auto* app = QCoreApplication::instance(); app && graceMs > 0) {
        QTimer::singleShot(graceMs, app, std::move(clear));
    } else {
        clear();
    }
}

HeldOnsetAudition::~HeldOnsetAudition()
{
    stop();
}

void HeldOnsetAudition::stop()
{
    releaseNotes();
    m_idleScope.release();
}

void HeldOnsetAudition::releaseNotes()
{
    auto release = std::exchange(m_release, {});
    for (auto& item : release) {
        item.stream.send(item.events, false);
    }
}

bool HeldOnsetAudition::change(const Segment& onset, std::optional<staff_idx_t> staff,
                               const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback,
                               const std::shared_ptr<muse::audio::IPlayback>& audio)
{
    releaseNotes();
    if (!state.isPlaybackInited() || state.isPlaying() || state.currentMasterControlParams().muted) {
        m_idleScope.release();
        return false;
    }

    using namespace muse::mpe;
    const auto groups = audibleGroups(onset, staff, state);
    m_idleScope.retain(audio, trackIds(groups, state));
    for (const auto& [id, items] : groups) {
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
    if (m_release.empty()) {
        m_idleScope.release();
        return false;
    }
    return true;
}

bool auditionOnset(const Segment& onset, std::optional<staff_idx_t> staff, int milliseconds,
                   const mu::playback::IPlaybackController& state, mu::notation::INotationPlayback& playback,
                   const std::shared_ptr<muse::audio::IPlayback>& audio)
{
    if (milliseconds < 40 || milliseconds > 400 || !state.isPlaybackInited() || state.isPlaying()
        || state.currentMasterControlParams().muted) {
        return false;
    }
    const auto groups = audibleGroups(onset, staff, state);
    IdlePreviewScope scope;
    scope.retain(audio, trackIds(groups, state));
    for (const auto& [id, items] : groups) {
        // Off-stream events expire by duration. Never flush other
        // previews, move the transport or change mixer controls.
        playback.triggerEventsForItems(items, milliseconds * 1000, false);
    }
    scope.release(milliseconds + 750);
    return !groups.empty();
}
}
