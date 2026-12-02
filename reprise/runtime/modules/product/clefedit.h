// SPDX-License-Identifier: GPL-3.0-only

#pragma once

#include "engraving/types/types.h"

namespace mu::engraving {
class Measure;
class Staff;
}

namespace mu::notation {
class INotationUndoStack;
}

namespace reprise {
bool applyClef(mu::notation::INotationUndoStack& undo, mu::engraving::Staff& staff, mu::engraving::Measure& first,
               mu::engraving::Measure* last, mu::engraving::ClefType type);
}
