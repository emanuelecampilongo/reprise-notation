// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include <vector>
#include <QString>

#include "engraving/types/types.h"
#include "engraving/types/symid.h"
#include "notation/inotation.h"

class QPointF;
namespace mu::engraving { class ChordRest; }

namespace mu::notation {
class IControlledView;
}

namespace reprise {
namespace tempo { struct Recipe; }
// A closed set of engraving item categories, never an arbitrary ElementType,
// markup document, command, or clipboard mutation.
struct AnchoredMark {
    enum class Kind {
        Articulation, Ornament, Fermata, Dynamic, ExpressionText, QuarterTempo, Fingering, Arpeggio, ChordLine,
        PlayingTechnique, Swing, Tremolo, ArticulationText
    };
    enum class ChordLineForm { Curved, Straight, Wavy };
    ChordLineForm chordLineForm() const { return m_chordLineForm; }
    enum class SwingSubdivision { Straight, Eighth, Sixteenth };

    static std::optional<AnchoredMark> parse(const QString& kind, const QString& code);
    Kind kind() const { return m_kind; }
    mu::engraving::ArticulationTextType articulationText() const { return m_articulationText; }
    mu::engraving::SymId symbol() const { return m_symbol; }
    mu::engraving::DynamicType dynamic() const { return m_dynamic; }
    const QString& text() const { return m_text; }
    mu::engraving::PlayingTechniqueType technique() const { return m_technique; }
    SwingSubdivision swingSubdivision() const { return m_swingSubdivision; }
    mu::engraving::TextStyleType fingeringStyle() const { return m_fingeringStyle; }
    mu::engraving::TremoloType tremolo() const { return m_tremolo; }
    int quarterBpm() const { return m_quarterBpm; }
    bool supportsRange() const {
        return m_kind == Kind::Articulation || m_kind == Kind::ArticulationText || m_kind == Kind::Ornament
               || m_kind == Kind::Fermata || m_kind == Kind::Fingering || m_kind == Kind::Arpeggio
               || m_kind == Kind::ChordLine || m_kind == Kind::Tremolo;
    }
    bool acceptsRest() const {
        return m_kind == Kind::Fermata || m_kind == Kind::Dynamic || m_kind == Kind::ExpressionText || m_kind == Kind::QuarterTempo
               || m_kind == Kind::PlayingTechnique || m_kind == Kind::Swing;
    }
    bool selectionOnly() const {
        return m_kind == Kind::ExpressionText || m_kind == Kind::QuarterTempo
               || m_kind == Kind::PlayingTechnique || m_kind == Kind::Swing;
    }

private:
    AnchoredMark() = default;
    QString m_text;
    int m_quarterBpm = 0;
    Kind m_kind = Kind::Articulation;
    mu::engraving::ArticulationTextType m_articulationText = mu::engraving::ArticulationTextType::NO_TEXT;
    mu::engraving::SymId m_symbol = mu::engraving::SymId::noSym;
    mu::engraving::DynamicType m_dynamic = mu::engraving::DynamicType::OTHER;
    mu::engraving::PlayingTechniqueType m_technique = mu::engraving::PlayingTechniqueType::Undefined;
    mu::engraving::TextStyleType m_fingeringStyle = mu::engraving::TextStyleType::FINGERING;
    mu::engraving::TremoloType m_tremolo = mu::engraving::TremoloType::R8;
    ChordLineForm m_chordLineForm = ChordLineForm::Curved;
    SwingSubdivision m_swingSubdivision = SwingSubdivision::Straight;
};

// One synchronous hit-and-write operation: no raw engraving pointer escapes the
// host and no caller can reuse an anchor after a score/context/revision change.
bool applySelectedTempoMark(const mu::notation::INotationPtr& notation, const tempo::Recipe& recipe, const std::vector<mu::engraving::ChordRest*>& anchors = {});
bool applyMarqueeAnchoredMark(const mu::notation::INotationPtr& notation, const AnchoredMark& mark, bool oncePerStaff);
bool applySelectedAnchoredMark(const mu::notation::INotationPtr& notation, const AnchoredMark& mark, bool allowRange = false,
                               const std::vector<mu::engraving::ChordRest*>& anchors = {});

bool applyAnchoredMark(mu::notation::IControlledView& view, const mu::notation::INotationPtr& notation,
                       const QPointF& point, double radiusPx, const AnchoredMark& mark);
}
