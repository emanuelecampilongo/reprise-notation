// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <optional>
#include <vector>

#include "draw/types/geometry.h"
#include "notation/inotation.h"
#include "engraving/types/fraction.h"
#include "engraving/types/types.h"
#include "global/types/bytearray.h"

namespace mu::engraving { class Score; }
namespace mu::notation { class INotationUndoStack; }

namespace reprise {
struct CopyArea {
    mu::engraving::Fraction tick;
    mu::engraving::Fraction length;
    mu::engraving::staff_idx_t staff;
    size_t staves;
    bool operator==(const CopyArea&) const = default;
};
enum class CopyDirection { AcrossMeasures, DownStaves };
enum class CopyAlignment { WholeMeasures, PreserveBeatOffsets };
std::optional<CopyArea> copyableMeasureRange(const mu::notation::INotationPtr& notation,
                                             CopyAlignment alignment = CopyAlignment::WholeMeasures);
std::optional<CopyArea> measureAlignedCopyTarget(const mu::engraving::Score& score, const CopyArea& source,
                                                 mu::engraving::Fraction measureStart, mu::engraving::staff_idx_t staff,
                                                 CopyAlignment alignment = CopyAlignment::WholeMeasures);
// Hit-test a passage destination with the native range-drop geometry, not a rhythmic onset.
std::optional<CopyArea> measureAlignedCopyTargetAt(const mu::engraving::Score& score, const CopyArea& source,
                                                   const muse::PointF& position, CopyAlignment alignment);
std::optional<CopyArea> nativeCopyableRange(const mu::notation::INotationPtr& notation, CopyAlignment alignment);
std::optional<CopyArea> nativeAlignedCopyTargetAt(const mu::engraving::Score& score, const CopyArea& source,
                                                  const muse::PointF& position, bool allowOverlap = false);
bool dropNativeAlignedCopy(const mu::notation::INotationPtr& notation, const CopyArea& source,
                           const CopyArea& target, const muse::PointF& position, CopyAlignment alignment,
                           bool allowOverlap = false);
bool pasteMeasureAlignedCopy(mu::engraving::Score& score, mu::notation::INotationUndoStack& undo, const CopyArea& source,
                             const CopyArea& target, const muse::ByteArray& data);
bool measureBoundariesMatch(const mu::engraving::Score& score, const CopyArea& source, const CopyArea& target);
size_t copyAreaMarkings(mu::engraving::Score& score, mu::notation::INotationUndoStack& undo,
                       const CopyArea& source, const CopyArea& target, bool articulations, bool dynamics);

std::optional<std::vector<CopyArea>> planCopies(const CopyArea& source, const CopyArea& firstTarget,
                                               mu::engraving::Fraction scoreEnd, size_t scoreStaves,
                                               CopyDirection direction, int count);
// Bytes must be produced from the live captured selection by the trusted
// host. The extension sees only the bounded placement parameters.
bool pasteCopies(mu::engraving::Score& score, mu::notation::INotationUndoStack& undo, const CopyArea& source,
                 const CopyArea& firstTarget, const muse::ByteArray& data, CopyDirection direction, int count);
}
