// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <optional>
#include "midiingressdrain.h"
#include "scopedmidinoteroute.h"

namespace mu::notation {

// Interpret only a complete packed physical MIDI 1.0 channel-note message
// already tagged by the native producer. Anything else stays byte-for-byte on
// the existing native path. In particular do not split MIDI 2, SysEx or
// grouped events into trial notes for the plugin to arbitrate.
constexpr std::optional<ScopedMidiNoteRoute::Note> physicalMidi1Note(MidiIngressStamp stamp, uint32_t packed)
{
    if (!stamp.generation || !stamp.ordinal || (packed & 0xFF000000u)) return {};
    const auto status = packed & 0xFFu;
    const auto opcode = status & 0xF0u;
    if (opcode != 0x80u && opcode != 0x90u) return {};
    const auto pitch = (packed >> 8u) & 0xFFu;
    const auto velocity = (packed >> 16u) & 0xFFu;
    if (pitch >= 128 || velocity >= 128) return {};
    return ScopedMidiNoteRoute::Note { stamp.generation, status & 0x0Fu, pitch, opcode == 0x80u ? 0u : velocity };
}
}
