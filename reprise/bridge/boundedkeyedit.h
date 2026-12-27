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
// Read-only diagnostic for the structural preflight. Existing edit results and
// authorization checks are unchanged; presentation is owned by the caller.
enum class KeyRangeIssue {
    None, InvalidSpan, LinkedStaff, MissingInstrument, InstrumentAtStart, InstrumentInside, InstrumentAtEnd,
    MultiMeasureRest, PercussionChange, UnsupportedKey, InternalKeyChange, DerivedRestore, NoPitchedStaves, IndependentActiveKey
};
// Optional structural policies for callers of the generic transposition port.
// Both default to false, preserving its original behavior.
struct KeyTransposeOptions {
    bool allowExplicitBoundaryInstrumentChange = false;
    bool preserveIndependentSilentKeys = false;
};
KeyRangeResult changeBoundedAtonalKey(mu::notation::INotationUndoStack& undo, mu::engraving::Score& score,
                                      const mu::engraving::Fraction& start, const mu::engraving::Fraction& end,
                                      KeyChangeAppearance appearance);
KeyRangeResult keyTransposeIntervalResult(const mu::engraving::Score& score, const mu::engraving::Fraction& start,
                                          const mu::engraving::Fraction& end, KeyRangeIssue* issue = nullptr,
                                          KeyTransposeOptions options = {}, int* preservedKeyStaffCount = nullptr);
KeyRangeResult keyTransposeSpanResult(mu::engraving::Score& score, const mu::engraving::Fraction& start,
                                      const mu::engraving::Fraction& end, KeyRangeIssue* issue = nullptr,
                                      KeyTransposeOptions options = {}, int* preservedKeyStaffCount = nullptr);
bool canTransposeKeyInterval(const mu::engraving::Score& score, const mu::engraving::Fraction& start,
                             const mu::engraving::Fraction& end);
std::optional<mu::engraving::Fraction> nextConcertKeyBoundary(const mu::engraving::Score& score,
                                                            const mu::engraving::Fraction& start);
bool canTransposeKeySpan(mu::engraving::Score& score, const mu::engraving::Fraction& start,
                         const mu::engraving::Fraction& end);
KeyRangeResult changeConcertKeySpan(mu::notation::INotationUndoStack& undo, mu::engraving::Score& score,
                                    const mu::engraving::Fraction& start, const mu::engraving::Fraction& end,
                                    mu::engraving::Key target, KeyChangeAppearance appearance = {}, KeyTransposeOptions options = {});
KeyRangeResult changeBoundedConcertKey(mu::notation::INotationUndoStack& undo, mu::engraving::Score& score,
                                      const mu::engraving::Fraction& start, const mu::engraving::Fraction& end,
                                      mu::engraving::Key target, bool transposeNotes, KeyChangeAppearance appearance = {},
                                      KeyTransposeOptions options = {});
}
