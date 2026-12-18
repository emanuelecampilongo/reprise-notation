// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstddef>

namespace mu::engraving { class Chord; }
namespace mu::notation { class INotationUndoStack; }

namespace reprise {
enum class MarkFamilies { Articulations, Dynamics, Both };

// Copies only requested marking families from one existing chord to another
// in the same score. Caller must supply the target score's undo stack.
// A destination dynamic is replaced only if both endpoints are unambiguous.
// Returns number of markings changed; zero has no Undo entry.
size_t copyChordMarkings(const mu::engraving::Chord& from, mu::engraving::Chord& to,
                         mu::notation::INotationUndoStack& undo, MarkFamilies families);
}
