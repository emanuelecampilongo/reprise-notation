// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>

#include "onsetaudition.h"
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
