// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <cstdint>
#include <limits>
#include <optional>

namespace mu::notation {

struct MidiIngressStamp {
    uint64_t generation = 0;
    uint64_t ordinal = 0;
};

struct MidiIngressTerminal {
    uint64_t generation = 0;
    uint64_t lastEnqueued = 0;
};

// Owned by the serialized native producer; never generate a mark after the
// event crosses an asynchronous boundary. The platform adapter still has to
// stop native callbacks before sealing and include all enqueued packet kinds.
class MidiIngressStampSource final
{
public:
    constexpr explicit MidiIngressStampSource(uint64_t generation) : m_generation(generation) {}

    constexpr std::optional<MidiIngressStamp> next()
    {
        if (!m_generation || m_sealed) return {};
        if (m_last == std::numeric_limits<uint64_t>::max()) {
            m_overflow = true;
            return {};
        }
        return MidiIngressStamp { m_generation, ++m_last };
    }

    constexpr std::optional<MidiIngressTerminal> sealAfterNativeStop()
    {
        if (!m_generation || m_sealed || m_overflow) return {};
        m_sealed = true;
        return MidiIngressTerminal { m_generation, m_last };
    }

private:
    uint64_t m_generation = 0;
    uint64_t m_last = 0;
    bool m_sealed = false;
    bool m_overflow = false;
};

// Owner-thread receipt tracking. A missing, duplicated or misordered packet
// cannot establish a drain proof. This does not attest that voices or sustain
// have finished; those are separate facts from the native audio owner.
class MidiIngressDrain final
{
public:
    constexpr bool begin(uint64_t generation)
    {
        if (!generation || generation <= m_generation || (m_generation && (!m_finished || m_failed))) return false;
        m_generation = generation;
        m_seen = 0;
        m_terminal.reset();
        m_failed = false;
        m_finished = false;
        return true;
    }

    constexpr bool delivered(MidiIngressStamp event)
    {
        if (!m_generation) return false;
        if (event.generation != m_generation) {
            m_failed = true; // An old callback after a proven boundary is a contradiction.
            return false;
        }
        if (m_failed || m_finished || m_seen == std::numeric_limits<uint64_t>::max()
            || event.ordinal != m_seen + 1 || (m_terminal && event.ordinal > *m_terminal)) {
            m_failed = true;
            return false;
        }
        m_seen = event.ordinal;
        return true;
    }

    constexpr bool announceStopped(MidiIngressTerminal marker)
    {
        if (!m_generation || marker.generation != m_generation) return false;
        if (m_failed || m_finished || m_terminal || marker.lastEnqueued < m_seen) {
            m_failed = true;
            return false;
        }
        m_terminal = marker.lastEnqueued;
        return true;
    }

    constexpr bool confirmDrain(uint64_t generation)
    {
        if (generation != m_generation || !m_terminal || m_finished || m_failed || m_seen != *m_terminal) {
            return false;
        }
        m_finished = true;
        return true;
    }

private:
    uint64_t m_generation = 0;
    uint64_t m_seen = 0;
    std::optional<uint64_t> m_terminal;
    bool m_failed = false;
    bool m_finished = false;
};
}
