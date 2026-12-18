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
enum class MeterEditResult {
    Applied,
    InvalidTarget,
    InvalidSignature,
    PickupOrIrregularMeasure,
    ExistingInternalChange,
    LocalMeter,
    InterruptedRange,
    IncompleteNewMeasure,
    NativeRewriteFailed
};

// The input is a closed interval of complete measures in the master score.
// Only the native meter writer may change or rebar the score.
MeterEditResult applyBoundedMeter(mu::notation::INotationUndoStack& undo, mu::engraving::Measure& first,
                                 const mu::engraving::Measure& last, const mu::engraving::TimeSig& signature);
}
