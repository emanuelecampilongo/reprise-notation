// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QString>

namespace mu::engraving { class Measure; }
namespace mu::notation { class INotationUndoStack; }

namespace reprise {
enum class NavigationPlacement { Available, Unsupported, DuplicateLabel, OtherJump, Sections, NoBackwardTarget, InvalidReferences, Failed };
NavigationPlacement classifyNavigationMark(const mu::engraving::Measure& measure, const QString& kind, const QString& preset);
NavigationPlacement insertNavigationMark(mu::engraving::Measure& measure, mu::notation::INotationUndoStack& undo,
                                         const QString& kind, const QString& preset);
}
