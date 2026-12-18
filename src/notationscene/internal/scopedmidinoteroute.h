// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace mu::notation {

// Owner-thread-only admission/ownership, deliberately separate from a physical
// port adapter. A producer must stamp each event BEFORE async queuing and
// attest offset-safe native drain; deviceID() sampled during receipt is not a
// source epoch. The adapter exposes no raw packet/control/system/event stream
// to scripts. No raw MIDI driver or score lives in this type.
class ScopedMidiNoteRoute final
{
public:
    using Generation = uint64_t;
    struct Note {
        Generation source = 0;
        unsigned channel = 0;
        unsigned pitch = 0;
        unsigned velocity = 0; // 1..127 = onset, 0 = normalized release.
    };
    struct PortBoundary {
        Generation source = 0;
        bool oldProducerStoppedAndQueueDrained = false;
        bool nativeVoicesDrained = false;
    };
    struct IdleEvidence {
        Generation source = 0;
        bool stockQueueAndTimersEmpty = false;
        bool noStockKeyHeld = false;
        // An acknowledgement from the audio owner, not a local note count.
        bool rendererAndSustainDrained = false;
        bool virtualAndOtherScoreInputsExcluded = false;
    };
    struct Result {
        bool toNative = true;
        Generation resetLease = 0; // Dispatch reset before handing original bytes to native.
    };

    constexpr Generation replacePort(PortBoundary next)
    {
        const auto reset = revoke();
        m_portVerified = false;
        if (next.source <= m_source || !next.oldProducerStoppedAndQueueDrained || !next.nativeVoicesDrained) {
            // Keep the old pairing table, so its known releases still behave
            // consistently until the producer can attest a terminal boundary.
            return reset;
        }
        m_source = next.source;
        m_keys = {};
        m_inFlight = 0;
        m_portVerified = true;
        return reset;
    }

    constexpr bool acquire(Generation lease, const IdleEvidence& evidence)
    {
        if (!m_portVerified || !isIdle(evidence) || m_inFlight || m_lease || lease <= m_lastLease) return false;
        m_lease = m_lastLease = lease;
        return true;
    }

    constexpr Generation revoke()
    {
        const auto previous = m_lease;
        m_lease = 0;
        return previous;
    }

    // The global adapter calls MIDI Remote first, then passes its verdict.
    // The routed original packet still has exactly one notation owner.
    // Deliver gets the current lease and typed event only. It must not re-enter
    // this router or replace a port while processing the callback. A newly
    // captured onset remains paired even if its owner rejects later events.
    template<typename Deliver>
    constexpr Result route(const Note& note, const IdleEvidence& evidence, bool remoteConsumed, Deliver&& deliver)
    {
        if (!note.source || note.source != m_source || note.channel >= 16 || note.pitch >= 128 || note.velocity > 127) {
            return { !remoteConsumed, revoke() };
        }

        auto& key = m_keys[note.channel * 128 + note.pitch];
        const bool released = note.velocity == 0;
        if (key.down) {
            const auto prior = key;
            if (released) {
                key = {};
                --m_inFlight;
            }
            if (prior.owner == Owner::Remote) return { false, revoke() };
            if (prior.owner == Owner::Stock) {
                // A later Remote mapping may claim a release, but stock
                // still must release the onset it already owns. A
                // Remote-owned repeated onset is not replayed.
                return { released || !remoteConsumed, remoteConsumed ? revoke() : 0 };
            }
            if (remoteConsumed || !isIdle(evidence)) return { false, revoke() };
            if (m_lease == prior.lease && m_portVerified && !deliver(prior.lease, note)) return { false, revoke() };
            return { false, 0 }; // Captured pairs drain even after focus loss.
        }

        if (released) return { !remoteConsumed, revoke() }; // Unknown pre-lease off.
        if (remoteConsumed) {
            key = { true, Owner::Remote, 0 };
            ++m_inFlight;
            return { false, revoke() };
        }
        const auto lease = m_lease;
        if (lease && m_portVerified && isIdle(evidence) && deliver(lease, note)) {
            key = { true, Owner::Lease, lease };
            ++m_inFlight;
            return { false, 0 };
        }
        key = { true, Owner::Stock, 0 };
        ++m_inFlight;
        return { true, revoke() };
    }

    // Virtual notes and other nonphysical input retain their existing route.
    // The adapter must invalidate the MIDI tool before dispatching to stock.
    constexpr Result virtualOrUnclassifiedInput(bool remoteConsumed = false)
    {
        return { !remoteConsumed, revoke() };
    }

private:
    enum class Owner { Stock, Lease, Remote };
    struct KeyState {
        bool down = false;
        Owner owner = Owner::Stock;
        Generation lease = 0;
    };
    constexpr bool isIdle(const IdleEvidence& evidence) const
    {
        return evidence.source && evidence.source == m_source && evidence.stockQueueAndTimersEmpty
               && evidence.noStockKeyHeld && evidence.rendererAndSustainDrained
               && evidence.virtualAndOtherScoreInputsExcluded;
    }
    std::array<KeyState, 16 * 128> m_keys {};
    std::size_t m_inFlight = 0;
    Generation m_source = 0;
    Generation m_lease = 0;
    Generation m_lastLease = 0;
    bool m_portVerified = false;
};
}
