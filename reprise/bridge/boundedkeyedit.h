// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>

#include "engraving/dom/key.h"
#include "engraving/types/fraction.h"

namespace mu::engraving { class Score; }
namespace mu::notation { class INotationUndoStack; }

namespace reprise {
struct KeyChangeAppearance {
    bool cancellationNaturals = false;
    bool doubleBarline = false;
};
void prepareKeyChangeAppearance(mu::engraving::Score& score, const mu::engraving::Fraction& start,
                                KeyChangeAppearance appearance);
enum class KeyRangeResult { Applied, Unsupported, TransposeUnavailable, BoundaryTie, Failed };
KeyRangeResult changeBoundedAtonalKey(mu::notation::INotationUndoStack& undo, mu::engraving::Score& score,
                                      const mu::engraving::Fraction& start, const mu::engraving::Fraction& end,
                                      KeyChangeAppearance appearance);
KeyRangeResult keyTransposeIntervalResult(const mu::engraving::Score& score, const mu::engraving::Fraction& start,
                                          const mu::engraving::Fraction& end);
KeyRangeResult keyTransposeSpanResult(mu::engraving::Score& score, const mu::engraving::Fraction& start,
                                      const mu::engraving::Fraction& end);
bool canTransposeKeyInterval(const mu::engraving::Score& score, const mu::engraving::Fraction& start,
                             const mu::engraving::Fraction& end);
std::optional<mu::engraving::Fraction> nextConcertKeyBoundary(const mu::engraving::Score& score,
                                                            const mu::engraving::Fraction& start);
bool canTransposeKeySpan(mu::engraving::Score& score, const mu::engraving::Fraction& start,
                         const mu::engraving::Fraction& end);
KeyRangeResult changeConcertKeySpan(mu::notation::INotationUndoStack& undo, mu::engraving::Score& score,
                                    const mu::engraving::Fraction& start, const mu::engraving::Fraction& end,
                                    mu::engraving::Key target, KeyChangeAppearance appearance = {});
KeyRangeResult changeBoundedConcertKey(mu::notation::INotationUndoStack& undo, mu::engraving::Score& score,
                                      const mu::engraving::Fraction& start, const mu::engraving::Fraction& end,
                                      mu::engraving::Key target, bool transposeNotes, KeyChangeAppearance appearance = {});
}
