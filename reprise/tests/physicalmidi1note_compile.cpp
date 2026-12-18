// SPDX-License-Identifier: GPL-3.0-only
#include "../../src/notationscene/internal/physicalmidi1note.h"

using mu::notation::physicalMidi1Note;
using mu::notation::MidiIngressStamp;

constexpr uint32_t packed(unsigned status, unsigned pitch, unsigned velocity)
{
    return status | (pitch << 8u) | (velocity << 16u);
}

constexpr bool releasesUseTheOriginalChannelAndPitch()
{
    const MidiIngressStamp stamp { 84, 11 };
    const auto on = physicalMidi1Note(stamp, packed(0x9F, 127, 120));
    const auto release = physicalMidi1Note(stamp, packed(0x8F, 127, 94));
    const auto zero = physicalMidi1Note(stamp, packed(0x9F, 127, 0));
    return on && release && zero && on->source == 84 && on->channel == 15
           && on->pitch == 127 && on->velocity == 120
           && release->channel == on->channel && release->pitch == on->pitch
           && release->velocity == 0 && zero->velocity == 0;
}

constexpr bool neverClassifiesUntypedOrUntrustedIngress()
{
    const MidiIngressStamp stamp { 8, 1 };
    return !physicalMidi1Note({ 0, 1 }, packed(0x90, 60, 120))
           && !physicalMidi1Note({ 8, 0 }, packed(0x90, 60, 120))
           && !physicalMidi1Note(stamp, packed(0x40, 60, 120))
           && !physicalMidi1Note(stamp, packed(0xB0, 64, 127)) // sustain
           && !physicalMidi1Note(stamp, packed(0xF8, 0, 0))    // system realtime
           && !physicalMidi1Note(stamp, packed(0x90, 128, 120))
           && !physicalMidi1Note(stamp, packed(0x90, 60, 128))
           && !physicalMidi1Note(stamp, packed(0x90, 60, 120) | 0x01000000u);
}

static_assert(releasesUseTheOriginalChannelAndPitch());
static_assert(neverClassifiesUntypedOrUntrustedIngress());
