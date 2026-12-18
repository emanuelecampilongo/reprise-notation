// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <vector>
#include "types/string.h"

namespace mu::engraving { class Measure; class Volta; }
namespace mu::notation { class INotationUndoStack; }

namespace reprise {
enum class EndingHook { Open, Closed };
enum class VoltaPlacement { Available, InvalidRange, Overlap };
bool canInsertPairedEndings(const mu::engraving::Measure& first, const mu::engraving::Measure& last);
bool insertPairedEndings(mu::engraving::Measure& first, mu::engraving::Measure& last, mu::notation::INotationUndoStack& undo);
VoltaPlacement classifyVoltaPlacement(const mu::engraving::Measure& first, const mu::engraving::Measure& last);
bool insertVolta(mu::engraving::Measure& first, const mu::engraving::Measure& last, mu::notation::INotationUndoStack& undo,
                 const std::vector<int>& passes, EndingHook hook, const muse::String& label);
struct RepeatBoundaries {
    bool startBefore = false;
    bool endAfter = false;
    bool startAfter = false;
    int playCount = 0; // 0 preserves the native/existing value.
};

bool canSetRepeatBoundaries(const mu::engraving::Measure& measure, RepeatBoundaries requested);
bool setRepeatBoundaries(mu::engraving::Measure& measure, mu::notation::INotationUndoStack& undo, RepeatBoundaries requested);
bool setRepeatSpanBoundaries(mu::engraving::Measure& first, mu::engraving::Measure& last,
                             mu::notation::INotationUndoStack& undo, RepeatBoundaries requested);

// Edits one existing native repeat ending. The caller must have resolved
// the target and provide its own notation's undo stack.
bool editRepeatEnding(mu::engraving::Volta& ending, mu::notation::INotationUndoStack& undo,
                      const std::vector<int>& passes, EndingHook hook, const muse::String* label = nullptr);
}
