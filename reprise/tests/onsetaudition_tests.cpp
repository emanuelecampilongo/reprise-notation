// SPDX-License-Identifier: GPL-3.0-only
#include <gmock/gmock.h>
#include <QCoreApplication>
#include <QTest>
#include "playback/tests/mocks/playbackmock.h"

#include "onsetaudition.h"
#include "async/asyncable.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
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
TEST(OnsetAudition, ChangedChordAuditionUsesOnlyResultingNotesAndSkipsUnchangedPitch)
{
    const auto score = std::unique_ptr<MasterScore>(ScoreRW::readScore(muse::String(u"spanners_data/glissando-crossstaff01.mscx")));
    ASSERT_TRUE(score && score->nstaves() == 2);
    const auto* segment = score->firstMeasure()->first(SegmentType::ChordRest);
    ASSERT_TRUE(segment);
    const auto* item = segment->element(VOICES);
    ASSERT_TRUE(item && item->isChord());
    const auto& chord = *toChord(item);
    const auto before = chordSoundingPitches(chord);
    ASSERT_FALSE(before.empty());
    StrictMock<PlaybackControllerMock> controller;
    EXPECT_FALSE(auditionChangedChordPitches(before, chord, controller));
    EXPECT_CALL(controller, isPlaybackInited()).WillOnce(Return(true));
    EXPECT_CALL(controller, isPlaying()).WillOnce(Return(false));
    std::vector<const EngravingItem*> expected;
    for (auto* note : chord.notes()) if (note->play()) expected.push_back(note);
    auto changed = before;
    changed.front() += 1;
    EXPECT_CALL(controller, playElements(expected, ::testing::_, false)).Times(1);
    EXPECT_TRUE(auditionChangedChordPitches(changed, chord, controller));
    EXPECT_CALL(controller, isPlaybackInited()).WillOnce(Return(true));
    EXPECT_CALL(controller, isPlaying()).WillOnce(Return(true));
    EXPECT_FALSE(auditionChangedChordPitches(changed, chord, controller));
}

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

TEST(OnsetAudition, IndependentInstrumentsRemainActiveDuringHeldAndFinitePreviews)
{
    using namespace muse::mpe;
    using namespace muse::audio;
    const auto score = std::unique_ptr<MasterScore>(ScoreRW::readScore(
        muse::String::fromUtf8(engraving_tests_DATA_ROOT "/../../../reprise/tests/fixtures/audition-multitrack.mscx"), true));
    ASSERT_TRUE(score && score->nstaves() == 6);
    auto* first = score->firstMeasure()->first(SegmentType::ChordRest);
    auto* second = first ? first->next(SegmentType::ChordRest) : nullptr;
    ASSERT_TRUE(second);
    auto groups = auditionGroups(*second, std::nullopt);
    ASSERT_EQ(groups.size(), 5u); // four independent instruments plus grand-staff piano
    StrictMock<PlaybackControllerMock> controller;
    StrictMock<mu::notation::NotationPlaybackMock> playback;
    auto audio = std::make_shared<StrictMock<PlaybackMock>>();
    IPlaybackController::InstrumentTrackIdMap tracks;
    std::map<InstrumentTrackId, muse::mpe::PlaybackData> data;
    TrackIdList retained;
    uint64_t scope = 0;
    bool cleared = false;
    bool ready = false;
    TrackId testId = 11;
    auto muted = groups.begin()->first;
    size_t attacks = 0;
    for (const auto& [id, items] : groups) {
        tracks[id] = testId++;
        if (id == muted) continue;
        retained.push_back(tracks.at(id));
        EXPECT_CALL(playback, trackPlaybackData(id)).WillOnce(ReturnRef(data[id]));
        EXPECT_CALL(playback, triggerEventsForItems(items, INFINITE_DURATION, false))
            .WillOnce([&, id](const auto&, auto duration, auto flush) {
                EXPECT_TRUE(ready);
                ++attacks;
                PlaybackEventsMap events;
                events[0].emplace_back(muse::mpe::NoteEvent(0, duration, 0, 0, 4000, MIN_DYNAMIC_LEVEL, {}, 2.0));
                data[id].offStream.send(events, flush);
            });
    }
    EXPECT_CALL(controller, isPlaybackInited()).WillRepeatedly(Return(true));
    EXPECT_CALL(controller, isPlaying()).WillRepeatedly(Return(false));
    EXPECT_CALL(controller, currentMasterControlParams()).WillRepeatedly(Return(ControlParams{}));
    EXPECT_CALL(controller, instrumentTrackIdMap()).WillRepeatedly(ReturnRef(tracks));
    EXPECT_CALL(controller, currentTrackControlParams(::testing::_)).WillRepeatedly([&](const auto& id) {
        ControlParams result;
        result.muted = id == muted;
        return result;
    });
    EXPECT_CALL(*audio, setIdleProcessingScope(::testing::_, retained)).WillOnce([&](uint64_t token, const auto&) {
        EXPECT_NE(token, 0u);
        scope = token;
        ready = true;
    });
    EXPECT_CALL(*audio, setIdleProcessingScope(::testing::_, TrackIdList{})).WillOnce([&](uint64_t token, const auto&) {
        EXPECT_EQ(token, scope);
        cleared = true;
    });
    {
        HeldOnsetAudition held;
        ASSERT_TRUE(held.change(*second, std::nullopt, controller, playback, audio));
        EXPECT_EQ(attacks, 4u);
        held.stop();
    }
    if (QCoreApplication::instance()) {
        QTest::qWait(850);
    }
    EXPECT_TRUE(cleared);

    // One-shot preview must route all four instruments too, with a different lease.
    cleared = false;
    ready = false;
    attacks = 0;
    const auto previous = scope;
    for (const auto& [id, items] : groups) {
        if (id == muted) continue;
        EXPECT_CALL(playback, triggerEventsForItems(items, 160000, false)).WillOnce([&](const auto&, auto, auto) {
            EXPECT_TRUE(ready);
            ++attacks;
        });
    }
    EXPECT_CALL(*audio, setIdleProcessingScope(::testing::_, retained)).WillOnce([&](uint64_t token, const auto&) {
        EXPECT_NE(token, previous);
        scope = token;
        ready = true;
    });
    EXPECT_CALL(*audio, setIdleProcessingScope(::testing::_, TrackIdList{})).WillOnce([&](uint64_t token, const auto&) {
        EXPECT_EQ(token, scope);
        cleared = true;
    });
    EXPECT_TRUE(auditionOnset(*second, std::nullopt, 160, controller, playback, audio));
    EXPECT_EQ(attacks, 4u);
    if (QCoreApplication::instance()) {
        QTest::qWait(1010);
    }
    EXPECT_TRUE(cleared);
}

TEST(OnsetAudition, IncludesSustainingVoicesAndWrittenTieContinuations)
{
    const auto score = std::unique_ptr<MasterScore>(ScoreRW::readScore(
        muse::String::fromUtf8(engraving_tests_DATA_ROOT "/../../../reprise/tests/fixtures/audition-sounding-notes.mscx"), true));
    ASSERT_TRUE(score && score->nstaves() == 2);
    const auto* measure = score->firstMeasure();
    ASSERT_TRUE(measure && measure->nextMeasure());
    const auto* first = measure->first(SegmentType::ChordRest);
    const auto* second = first ? first->next(SegmentType::ChordRest) : nullptr;
    const auto* third = second ? second->next(SegmentType::ChordRest) : nullptr;
    const auto* nextBar = measure->nextMeasure()->first(SegmentType::ChordRest);
    const auto* nextBarSecond = nextBar ? nextBar->next(SegmentType::ChordRest) : nullptr;
    ASSERT_TRUE(first && second && third && nextBar && nextBarSecond);

    const auto* upperSustain = first->element(1);
    const auto* lowerSustain = first->element(VOICES);
    ASSERT_TRUE(upperSustain && upperSustain->isChord());
    ASSERT_TRUE(lowerSustain && lowerSustain->isChord());
    const auto combined = auditionGroups(*second, std::nullopt);
    ASSERT_EQ(combined.size(), 1u);
    EXPECT_THAT(combined.begin()->second, ::testing::ElementsAre(second->element(0), upperSustain, lowerSustain));
    const auto upperOnly = auditionGroups(*second, staff_idx_t(0));
    ASSERT_EQ(upperOnly.size(), 1u);
    EXPECT_THAT(upperOnly.begin()->second, ::testing::ElementsAre(second->element(0), upperSustain));
    const auto lowerOnly = auditionGroups(*second, staff_idx_t(1));
    ASSERT_EQ(lowerOnly.size(), 1u);
    EXPECT_THAT(lowerOnly.begin()->second, ::testing::ElementsAre(lowerSustain));
    EXPECT_TRUE(auditionGroups(*third, staff_idx_t(1)).empty());
    const auto thirdUpper = auditionGroups(*third, staff_idx_t(0));
    ASSERT_EQ(thirdUpper.size(), 1u);
    EXPECT_THAT(thirdUpper.begin()->second, ::testing::ElementsAre(third->element(0)));

    const auto* continuation = nextBar->element(VOICES);
    ASSERT_TRUE(continuation && continuation->isChord());
    ASSERT_TRUE(toChord(continuation)->upNote()->tieBack());
    const auto tiedLower = auditionGroups(*nextBarSecond, staff_idx_t(1));
    ASSERT_EQ(tiedLower.size(), 1u);
    EXPECT_THAT(tiedLower.begin()->second, ::testing::ElementsAre(continuation));

    auto* sustainingChord = toChord(score->firstMeasure()->first(SegmentType::ChordRest)->element(1));
    ASSERT_EQ(sustainingChord->notes().size(), 2u);
    auto* mutedNote = sustainingChord->downNote();
    const auto* playingNote = sustainingChord->upNote();
    ASSERT_NE(mutedNote, playingNote);
    ASSERT_EQ(playingNote->pitch(), toChord(second->element(0))->upNote()->pitch());
    mutedNote->setPlay(false);
    const auto partial = auditionGroups(*second, staff_idx_t(0));
    ASSERT_EQ(partial.size(), 1u);
    EXPECT_THAT(partial.begin()->second, ::testing::ElementsAre(second->element(0), playingNote));
    mutedNote->setPlay(true);
}

}
