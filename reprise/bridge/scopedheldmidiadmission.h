// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>

namespace reprise {
// Owner-thread check for a classical held-key snapshot being confirmed in a
// dialog. Releasing the captured keys is expected; a new press, panic,
// reconnect or rewound snapshot invalidates the available edit.
struct HeldMidiInsertionStamp {
    std::uint64_t generation;
    std::uint64_t revision;
    std::uint64_t onsets;
    std::uint64_t panics;

    constexpr bool permits(const HeldMidiInsertionStamp& now) const
    {
        return generation != 0 && revision != 0 && generation == now.generation
               && revision <= now.revision && onsets == now.onsets && panics == now.panics;
    }
};

template<typename Snapshot>
constexpr HeldMidiInsertionStamp heldMidiInsertionStamp(const Snapshot& state)
{
    return { state.generation, state.revision, state.onsetCount, state.panicCount };
}
}
