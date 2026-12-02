// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace mu::engraving {
class Measure;
class TimeSig;
}

namespace mu::notation {
class INotationUndoStack;
}

namespace reprise {
bool applyTimeSignature(mu::notation::INotationUndoStack& undo, mu::engraving::Measure& first,
                        const mu::engraving::Measure* last, const mu::engraving::TimeSig& signature);
}
