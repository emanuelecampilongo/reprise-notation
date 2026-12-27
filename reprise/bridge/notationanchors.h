// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <optional>
#include <vector>

#include <QPointF>

#include "async/asyncable.h"
#include "engraving/dom/score.h"
#include "notation/inotation.h"

namespace mu::notation {
class IControlledView;
class INotationConfiguration;
}

namespace reprise {
enum class MarkFamilies;
class NotationAnchors final : public muse::async::Asyncable
{
public:
    class RhythmAnchor
    {
    public:
        const muse::PointF& position() const { return m_position; }
        bool hasExactNote() const { return m_noteIdentity != nullptr; }

    private:
        friend class NotationAnchors;
        mu::engraving::Fraction m_tick;
        mu::engraving::track_idx_t m_track = 0;
        const mu::engraving::ChordRest* m_identity = nullptr;
        const mu::engraving::Note* m_noteIdentity = nullptr;
        muse::PointF m_position;
        size_t m_generation = 0;
    };

    using ChordAnchor = RhythmAnchor;
    class OnsetAnchor
    {
    public:
        mu::engraving::staff_idx_t staff() const { return m_staff; }
        const mu::engraving::Fraction& tick() const { return m_tick; }

    private:
        friend class NotationAnchors;
        mu::engraving::staff_idx_t m_staff = 0;
        mu::engraving::Fraction m_tick;
        const mu::engraving::Segment* m_identity = nullptr;
        size_t m_generation = 0;
    };
    enum class SpanKind {
        Slur, Crescendo, Diminuendo, CrescendoLine, DiminuendoLine,
        OctaveAbove, OctaveBelow, FifteenthAbove, FifteenthBelow, TwentySecondAbove, TwentySecondBelow,
        Trill, UpPrall, DownPrall, PrallPrall, Pedal, GuitarVibrato, Glissando,
        PedalStar, PedalHooks, PedalEndAngle, PedalAngles, PedalStartAngle, GuitarVibratoWide,
        SawtoothVibrato, SawtoothVibratoWide, WavyGlissando, LetRing, PalmMute, StaffLine,
        SystemLine, PlainLine, RightArrow, LeftArrow, BarreLine, Ritardando,
        Rallentando, Accelerando, Allargando, Calando, Lentando, Morendo,
        Precipitando, Smorzando, Sostenuto, Stringendo
    };

    NotationAnchors(mu::notation::IControlledView& view, const mu::notation::INotationConfiguration& configuration);
    void begin(const mu::notation::INotationPtr& notation, std::function<void()> onInvalidated = {});
    void clear();

    std::optional<ChordAnchor> hitChord(const QPointF& viewPosition) const;
    std::optional<RhythmAnchor> hitRhythm(const QPointF& viewPosition, qreal radiusInViewPixels, bool includeRests) const;
    // Exact printed notehead geometry, not the native insertion segment column.
    static mu::engraving::Note* findExactNotehead(mu::engraving::Score& score, const muse::PointF& point,
                                                 const std::vector<mu::engraving::EngravingItem*>& hits,
                                                 std::optional<mu::engraving::voice_idx_t> preferredVoice = {});
    std::optional<RhythmAnchor> hitExactNotehead(const QPointF& viewPosition) const;
    std::optional<RhythmAnchor> nextRhythm(const RhythmAnchor& from, bool includeRests) const;
    bool isValid(const ChordAnchor& anchor) const;
    mu::engraving::ChordRest* resolveRhythm(const RhythmAnchor& anchor) const { return resolve(anchor); }
    mu::engraving::Note* capturedNote(const RhythmAnchor& anchor) const { return resolveExactNote(anchor); }
    std::optional<OnsetAnchor> hitOnset(const QPointF& viewPosition) const;
    std::optional<RhythmAnchor> hitStaffMeasureRhythm(const QPointF& viewPosition) const;
    struct ChordColumnHit {
        const mu::engraving::Chord* chord = nullptr;
        double centerX = 0.0;
    };
    static std::optional<ChordColumnHit> findChordAtInputColumn(mu::engraving::Score& score, const muse::PointF& point,
                                                               mu::engraving::voice_idx_t voice, qreal maxStaffSpaces);
    std::optional<RhythmAnchor> hitChordAtInputColumn(const QPointF& viewPosition, mu::engraving::voice_idx_t voice, qreal maxStaffSpaces = 1.5) const;
    const mu::engraving::Segment* resolveOnset(const OnsetAnchor& anchor) const;
    struct Relation {
        bool later = false;
        bool sameTrack = false;
        bool sameStaff = false;
        bool sameSystem = false;
    };
    std::optional<Relation> relation(const ChordAnchor& from, const ChordAnchor& to) const;
    size_t copyMarkings(const ChordAnchor& from, const ChordAnchor& to, MarkFamilies families);
    bool addSlur(const ChordAnchor& from, const ChordAnchor& to);
    bool addSpan(SpanKind kind, const RhythmAnchor& from, const RhythmAnchor& to);

private:
    mu::notation::INotationPtr activeNotation() const;
    mu::engraving::ChordRest* resolve(const RhythmAnchor& anchor) const;
    mu::engraving::Note* resolveExactNote(const RhythmAnchor& anchor) const;

    mu::notation::IControlledView& m_view;
    const mu::notation::INotationConfiguration& m_configuration;
    std::weak_ptr<mu::notation::INotation> m_notation;
    muse::async::Channel<mu::engraving::ScoreChanges> m_changes;
    size_t m_generation = 0;
    size_t m_undoIndex = 0;
};
}
