// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "engraving/dom/durationtype.h"
#include "engraving/types/types.h"

namespace mu::notation { class INotationUndoStack; }
namespace mu::engraving {
class MasterScore;

namespace leasedinput {

// Internal, trusted host API only. No raw engraving object crosses into script.
struct Target {
    MasterScore* score = nullptr;
    Fraction tick;
    track_idx_t track = 0;
    uint64_t revision = 0;
    // Required for a live notation view; engine-only fixtures may omit it.
    std::shared_ptr<mu::notation::INotationUndoStack> notationUndo = {};
    uint64_t cursorRevision = 0;
};

struct Pitch {
    int concertPitch = 0;
    int velocity = 0; // 0 requests the ordinary native default.
    std::optional<int> displayedStep = std::nullopt; // Requires concertPitch == -1.
};

enum class EntryResult { Applied, Unchanged, Stale, Unsupported, Invalid };
enum class CursorMove { Stay, ToEnd };
using ResolveTarget = std::function<Target()>;

// ResolveTarget returns the currently editable, still-owned target (empty when
// disabled). Its generation must change on cursor, staff, scope, edit or Undo;
// call synchronously on the score's owner thread without yielding to UI events.
EntryResult replacePlainRest(const Target& expected, const ResolveTarget& resolveCurrent,
                             const TDuration& duration, const std::vector<Pitch>& pitches,
                             CursorMove cursorMove = CursorMove::Stay);

// A bounded native tuplet transaction: start on a plain rest, or fill an
// exact existing, non-nested tuplet rest. Never overwrite another entry.
EntryResult replaceTupletRest(const Target& expected, const ResolveTarget& resolveCurrent,
                              const TDuration& duration, const std::vector<Pitch>& pitches,
                              std::optional<Fraction> startRatio, CursorMove cursorMove);
}
}
