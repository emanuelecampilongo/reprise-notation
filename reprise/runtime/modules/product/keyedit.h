// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace mu::engraving {
class KeySigEvent;
class Measure;
}

namespace mu::notation {
class INotationUndoStack;
}

namespace reprise {
struct KeyEditOptions {
    bool finale = false;
    bool naturals = false;
    bool doubleBarline = false;
    bool transpose = false;
};

bool applyKeySignature(mu::notation::INotationUndoStack& undo, mu::engraving::Measure& first,
                       mu::engraving::Measure* last, const mu::engraving::KeySigEvent& key, const KeyEditOptions& options);
}
