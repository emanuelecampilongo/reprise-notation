// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <functional>
#include <optional>

#include <QPointF>

#include "async/asyncable.h"
#include "engraving/dom/score.h"
#include "notation/inotation.h"

namespace mu::notation {
class IControlledView;
class INotationConfiguration;
}

namespace reprise {
class NotationAnchors final : public muse::async::Asyncable
{
public:
    class ChordAnchor
    {
    public:
        const muse::PointF& position() const { return m_position; }

    private:
        friend class NotationAnchors;
        mu::engraving::Fraction m_tick;
        mu::engraving::track_idx_t m_track = 0;
        const mu::engraving::Chord* m_identity = nullptr;
        muse::PointF m_position;
        size_t m_generation = 0;
    };

    NotationAnchors(mu::notation::IControlledView& view, const mu::notation::INotationConfiguration& configuration);
    void begin(const mu::notation::INotationPtr& notation, std::function<void()> onInvalidated = {});
    void clear();

    std::optional<ChordAnchor> hitChord(const QPointF& viewPosition) const;
    bool isValid(const ChordAnchor& anchor) const;
    mu::engraving::Chord* resolveChord(const ChordAnchor& anchor) const { return resolve(anchor); }
    bool addSlur(const ChordAnchor& from, const ChordAnchor& to);

private:
    mu::notation::INotationPtr activeNotation() const;
    mu::engraving::Chord* resolve(const ChordAnchor& anchor) const;

    mu::notation::IControlledView& m_view;
    const mu::notation::INotationConfiguration& m_configuration;
    std::weak_ptr<mu::notation::INotation> m_notation;
    muse::async::Channel<mu::engraving::ScoreChanges> m_changes;
    size_t m_generation = 0;
    size_t m_undoIndex = 0;
};
}
