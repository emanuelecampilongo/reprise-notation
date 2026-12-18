// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <limits>

namespace reprise {

// Owner-thread only. Each tool instance has its own epoch. This detects
// delivered lifecycle edges, not cursor movements which emitted no signal.
class ScopedInputEpoch final
{
public:
    using Value = uint64_t;
    Value snapshot() const { return m_revision; }
    bool matches(Value value) const { return value && value == m_revision; }

    void invalidate()
    {
        if (!m_revision) return;
        // Never allow an ancient token to become valid through wraparound.
        m_revision = m_revision == std::numeric_limits<Value>::max() ? 0 : m_revision + 1;
    }

private:
    Value m_revision = 1;
};
}
