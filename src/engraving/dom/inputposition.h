// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "engraving/types/types.h"

namespace mu::engraving {
class Score;
struct Position;

// Read-only input geometry with no preference for the current cursor's system or staff.
// Uses the same pitch and segment calculations as Score::getPosition().
bool inputPositionAtPointer(const Score& score, Position* pos, const muse::PointF& p, voice_idx_t voice);
}
