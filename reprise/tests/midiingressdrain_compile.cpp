// SPDX-License-Identifier: GPL-3.0-only
#include "../../src/notationscene/internal/midiingressdrain.h"

using mu::notation::MidiIngressDrain;
using mu::notation::MidiIngressStampSource;

constexpr bool queuedReleaseIsStillOwnedAfterStop()
{
    MidiIngressStampSource producer(9);
    MidiIngressDrain consumer;
    if (!consumer.begin(9)) return false;
    const auto onset = producer.next();
    const auto release = producer.next();
    if (!onset || !release || !consumer.delivered(*onset)) return false;
    const auto stopped = producer.sealAfterNativeStop();
    if (!stopped || producer.next() || producer.sealAfterNativeStop() || !consumer.announceStopped(*stopped)) return false;
    if (consumer.confirmDrain(9) || consumer.begin(10)) return false;
    if (!consumer.delivered(*release) || !consumer.confirmDrain(9)) return false;
    if (consumer.confirmDrain(9) || !consumer.begin(10) || consumer.delivered(*release)) return false;
    return !consumer.delivered({ 10, 1 }) && !consumer.announceStopped({ 10, 0 });
}

constexpr bool lostOrDuplicatedEventsNeverCertify()
{
    MidiIngressDrain one;
    if (!one.begin(1) || one.delivered({ 1, 2 })) return false;
    if (one.delivered({ 1, 1 }) || one.announceStopped({ 1, 2 }) || one.confirmDrain(1)) return false;
    MidiIngressDrain two;
    if (!two.begin(1) || !two.delivered({ 1, 1 }) || two.delivered({ 1, 1 })) return false;
    if (two.announceStopped({ 1, 1 }) || two.confirmDrain(1)) return false;
    MidiIngressDrain three;
    if (!three.begin(1) || !three.announceStopped({ 1, 1 }) || !three.delivered({ 1, 1 })) return false;
    if (three.delivered({ 1, 2 }) || three.confirmDrain(1)) return false;
    return true;
}

constexpr bool emptyPortAndStaleMarkerAreDistinct()
{
    MidiIngressStampSource unopened(0);
    if (unopened.next() || unopened.sealAfterNativeStop()) return false;
    MidiIngressDrain drain;
    if (drain.confirmDrain(0) || !drain.begin(100) || drain.announceStopped({ 99, 0 })) return false;
    if (!drain.announceStopped({ 100, 0 }) || !drain.confirmDrain(100)) return false;
    return !drain.begin(100) && drain.begin(101);
}

static_assert(queuedReleaseIsStillOwnedAfterStop());
static_assert(lostOrDuplicatedEventsNeverCertify());
static_assert(emptyPortAndStaleMarkerAreDistinct());
