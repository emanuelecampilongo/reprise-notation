// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>

#include "onsetaudition.h"
#include "async/asyncable.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/segment.h"
#include "engraving/tests/utils/scorerw.h"
#include "notation/tests/mocks/notationplaybackmock.h"
#include "playback/tests/mocks/playbackcontrollermock.h"

using namespace mu::engraving;
using namespace mu::playback;
using ::testing::Return;
using ::testing::ReturnRef;
using ::testing::StrictMock;

namespace reprise {
TEST(OnsetAudition, HeldGestureReleasesTheExactNativeEventsWithoutFlushing)
{
    using namespace muse::mpe;
    const auto score = std::unique_ptr<MasterScore>(ScoreRW::readScore(muse::String(u"spanners_data/glissando-crossstaff01.mscx")));
    ASSERT_TRUE(score && score->firstMeasure());
    const auto* onset = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(onset);
    const auto groups = auditionGroups(*onset, staff_idx_t(1));
    ASSERT_EQ(groups.size(), 1u);
    const auto& [id, items] = *groups.begin();
    StrictMock<PlaybackControllerMock> controller;
    StrictMock<mu::notation::NotationPlaybackMock> playback;
    const IPlaybackController::InstrumentTrackIdMap tracks{{id, 1}};
    PlaybackData data;
    muse::async::Asyncable receiver;
    std::vector<std::pair<PlaybackEventsMap, bool>> sent;
    data.offStream.onReceive(&receiver, [&](const PlaybackEventsMap& events, bool flush) {
        sent.emplace_back(events, flush);
    });
    EXPECT_CALL(controller, isPlaybackInited()).WillRepeatedly(Return(true));
    EXPECT_CALL(controller, isPlaying()).WillRepeatedly(Return(false));
    EXPECT_CALL(controller, currentMasterControlParams()).WillRepeatedly(Return(muse::audio::ControlParams{}));
    EXPECT_CALL(controller, instrumentTrackIdMap()).WillRepeatedly(ReturnRef(tracks));
    EXPECT_CALL(controller, currentTrackControlParams(id)).WillRepeatedly(Return(muse::audio::ControlParams{}));
    EXPECT_CALL(playback, trackPlaybackData(id)).WillRepeatedly(ReturnRef(data));
    EXPECT_CALL(playback, triggerEventsForItems(items, INFINITE_DURATION, false)).Times(2)
        .WillRepeatedly([&](const auto&, auto duration, auto flush) {
            PlaybackEventsMap events;
            events[0].emplace_back(muse::mpe::NoteEvent(0, duration, 1, 1, 3000, MIN_DYNAMIC_LEVEL, {}, 2.0));
            events[0].emplace_back(muse::mpe::NoteEvent(0, duration, 2, 1, 4000, MIN_DYNAMIC_LEVEL, {}, 2.0));
            data.offStream.send(events, flush);
        });

    {
        HeldOnsetAudition held;
        ASSERT_TRUE(held.change(*onset, staff_idx_t(1), controller, playback));
        ASSERT_EQ(sent.size(), 1u);
        ASSERT_TRUE(held.change(*onset, staff_idx_t(1), controller, playback));
        ASSERT_EQ(sent.size(), 3u);
    } // Destruction pairs any remaining audible notes without score pointers.
    ASSERT_EQ(sent.size(), 4u);
    for (size_t i = 0; i < sent.size(); ++i) {
        EXPECT_FALSE(sent[i].second);
        const auto& events = sent[i].first.at(0);
        ASSERT_EQ(events.size(), 2u);
        for (size_t j = 0; j < events.size(); ++j) {
            const auto& event = std::get<muse::mpe::NoteEvent>(events[j]);
            EXPECT_EQ(event.arrangementCtx().voiceLayerIndex, j + 1);
            EXPECT_EQ(event.arrangementCtx().staffLayerIndex, 1);
            EXPECT_EQ(event.pitchCtx().nominalPitchLevel, 3000 + j * 1000);
            EXPECT_EQ(event.arrangementCtx().hasStart(), i % 2 == 0);
            EXPECT_EQ(event.arrangementCtx().hasEnd(), i % 2 == 1);
        }
    }
}

TEST(OnsetAudition, PianoStavesShareRoutingButOnlySelectedStaffEventsAreSent)
{
    const auto score = std::unique_ptr<MasterScore>(ScoreRW::readScore(muse::String(u"spanners_data/glissando-crossstaff01.mscx")));
    ASSERT_TRUE(score && score->nstaves() == 2);
    const auto* measure = score->firstMeasure();
    ASSERT_TRUE(measure);
    const auto* onset = measure->first(SegmentType::ChordRest);
    const auto* later = onset ? onset->next(SegmentType::ChordRest) : nullptr;
    ASSERT_TRUE(onset && later);
    const auto lower = auditionGroups(*onset, staff_idx_t(1));
    const auto upper = auditionGroups(*later, staff_idx_t(0));
    ASSERT_EQ(lower.size(), 1u);
    ASSERT_EQ(upper.size(), 1u);
    ASSERT_EQ(lower.begin()->first, upper.begin()->first);
    EXPECT_TRUE(auditionGroups(*onset, staff_idx_t(0)).empty());
    EXPECT_TRUE(auditionGroups(*later, staff_idx_t(1)).empty());
    EXPECT_TRUE(auditionGroups(*onset, staff_idx_t(2)).empty());

    StrictMock<PlaybackControllerMock> controller;
    StrictMock<mu::notation::NotationPlaybackMock> playback;
    const auto& id = lower.begin()->first;
    const IPlaybackController::InstrumentTrackIdMap tracks{ { id, 1 } };
    bool playing = false;
    bool masterMuted = false;
    bool trackMuted = false;
    EXPECT_CALL(controller, isPlaybackInited()).WillRepeatedly(Return(true));
    EXPECT_CALL(controller, isPlaying()).WillRepeatedly([&]() { return playing; });
    EXPECT_CALL(controller, currentMasterControlParams()).WillRepeatedly([&]() {
        muse::audio::ControlParams params;
        params.muted = masterMuted;
        return params;
    });
    EXPECT_CALL(controller, instrumentTrackIdMap()).WillRepeatedly(ReturnRef(tracks));
    EXPECT_CALL(controller, currentTrackControlParams(id)).WillRepeatedly([&](const InstrumentTrackId&) {
        muse::audio::ControlParams params;
        params.muted = trackMuted;
        return params;
    });
    EXPECT_CALL(playback, triggerEventsForItems(lower.begin()->second, 160000, false)).Times(1);
    EXPECT_TRUE(auditionOnset(*onset, staff_idx_t(1), 160, controller, playback));
    EXPECT_FALSE(auditionOnset(*onset, staff_idx_t(0), 160, controller, playback));

    playing = true;
    EXPECT_FALSE(auditionOnset(*onset, staff_idx_t(1), 160, controller, playback));
    playing = false;
    masterMuted = true;
    EXPECT_FALSE(auditionOnset(*onset, staff_idx_t(1), 160, controller, playback));
    masterMuted = false;
    trackMuted = true;
    EXPECT_FALSE(auditionOnset(*onset, staff_idx_t(1), 160, controller, playback));
    EXPECT_FALSE(auditionOnset(*onset, staff_idx_t(1), 401, controller, playback));
}
}
