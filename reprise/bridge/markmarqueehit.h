// SPDX-License-Identifier: GPL-3.0-only
#pragma once

namespace reprise {
enum class MarkMarqueeHit { None, Mark, Entry };

// Measure the item's bounds only after its type admits it to this query.
// Existing marks need full containment; notes/rests are targeted by center.
template<typename Rect, typename Bounds>
MarkMarqueeHit classifyMarkMarqueeHit(const Rect& region, bool eligibleMark, bool eligibleEntry, Bounds boundsFor)
{
    if (!eligibleMark && !eligibleEntry) return MarkMarqueeHit::None;
    const auto bounds = boundsFor();
    if (eligibleMark && region.contains(bounds)) return MarkMarqueeHit::Mark;
    if (eligibleEntry && region.contains(bounds.center())) return MarkMarqueeHit::Entry;
    return MarkMarqueeHit::None;
}
}
