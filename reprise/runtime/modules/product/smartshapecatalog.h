// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "palette/internal/palette.h"

namespace reprise {
enum class Shape {
    Slur, Crescendo, Diminuendo, CrescendoLine, DiminuendoLine,
    OctaveUp, OctaveDown, FifteenthUp, PedalLine, PedalStar, Trill,
    StraightGlissando, WavyGlissando, FifteenthDown, StaffLine, SystemLine,
    Line, RightArrow, LeftArrow, PedalHooks, PedalEndAngle, PedalAngles,
    PedalStartAngle, UpPrall, DownPrall, PrallPrall, LetRing, PalmMute,
    TwentySecondUp, TwentySecondDown, GuitarVibrato, GuitarVibratoWide,
    SawtoothVibrato, SawtoothVibratoWide, Ritardando, Rallentando, Accelerando, BarreLine,
    Allargando, Calando, Lentando, Morendo, Precipitando, Smorzando, SostenutoTempo, Stringendo, Count
};

inline constexpr int PRIMARY_SHAPES = int(Shape::FifteenthDown);
Shape classifyShape(const mu::engraving::EngravingItem& element);

}
