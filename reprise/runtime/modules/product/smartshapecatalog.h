// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "palette/internal/palette.h"

namespace reprise {
enum class Shape {
    Slur, Crescendo, Diminuendo, CrescendoLine, DiminuendoLine,
    OctaveUp, OctaveDown, FifteenthUp, PedalLine, PedalStar, Trill,
    StraightGlissando, WavyGlissando, FifteenthDown, StaffLine, SystemLine,
    Line, RightArrow, LeftArrow, PedalHooks, PedalEndAngle, PedalAngles,
    PedalStartAngle, UpPrall, DownPrall, PrallPrall, Count
};

inline constexpr int PRIMARY_SHAPES = int(Shape::FifteenthDown);
Shape classifyShape(const mu::engraving::EngravingItem& element);
std::vector<mu::palette::PaletteCellPtr> smartShapeCatalog(const muse::modularity::ContextPtr& context);
}
