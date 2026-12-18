// SPDX-License-Identifier: GPL-3.0-only
// This translation unit executes the real router at compile time. No device,
// driver, application, or additional executable is needed.
#include "../../src/notationscene/internal/scopedmidinoteroute.h"

using mu::notation::ScopedMidiNoteRoute;

constexpr ScopedMidiNoteRoute::IdleEvidence ready(uint64_t source, bool idle = true)
{
    return { source, idle, idle, idle, idle };
}

constexpr bool ordinaryAndPairedNotes()
{
    ScopedMidiNoteRoute route;
    const auto never = [](auto, const auto&) { return false; };
    if (route.acquire(1, ready(1, true)) || !route.route({1, 0, 60, 50}, ready(1, true), false, never).toNative) return false;
    route.replacePort({1, true, true});
    if (route.acquire(1, ready(1, false))) return false;
    if (!route.route({1, 2, 60, 90}, ready(1, true), false, never).toNative || route.acquire(1, ready(1, true))) return false;
    if (!route.route({1, 2, 60, 0}, ready(1, true), false, never).toNative || !route.acquire(1, ready(1, true))) return false;
    unsigned heard = 0;
    const auto accept = [&](auto lease, const auto& note) {
        ++heard;
        return lease == 1 && note.pitch == 60;
    };
    if (route.route({1, 2, 60, 70}, ready(1, true), false, accept).toNative) return false;
    if (route.route({1, 3, 60, 60}, ready(1, true), false, accept).toNative) return false;
    if (route.route({1, 2, 60, 0}, ready(1, true), false, accept).toNative || heard != 3) return false;
    if (route.revoke() != 1 || route.acquire(2, ready(1, true))) return false;
    if (route.route({1, 3, 60, 0}, ready(1, true), false, accept).toNative || heard != 3) return false;
    return route.acquire(2, ready(1, true));
}

constexpr bool portChangeAndFallback()
{
    ScopedMidiNoteRoute route;
    unsigned heard = 0;
    const auto accept = [&](auto, const auto&) { ++heard; return true; };
    route.replacePort({10, true, true});
    if (!route.acquire(1, ready(10, true)) || route.route({10, 0, 64, 80}, ready(10, true), false, accept).toNative) return false;
    if (route.replacePort({11, false, true}) != 1 || route.acquire(2, ready(11, true))) return false;
    if (route.route({10, 0, 64, 0}, ready(10, true), false, accept).toNative || heard != 1) return false;
    if (!route.route({11, 0, 64, 80}, ready(11, true), false, accept).toNative) return false;
    route.replacePort({11, true, false});
    if (route.acquire(2, ready(11, true))) return false;
    route.replacePort({11, true, true});
    if (!route.acquire(2, ready(11, true)) || route.route({11, 0, 64, 80}, ready(11, true), false, accept).toNative || heard != 2) return false;
    const auto fallback = route.route({11, 1, 65, 80}, ready(11, false), false, accept);
    if (!fallback.toNative || fallback.resetLease != 2 || heard != 2) return false;
    if (route.route({11, 0, 64, 0}, ready(11, true), false, accept).toNative || route.acquire(3, ready(11, true))) return false;
    return route.route({11, 1, 65, 0}, ready(11, true), false, accept).toNative && route.acquire(3, ready(11, true));
}

constexpr bool remoteAndDeclinesRemainNative()
{
    ScopedMidiNoteRoute route;
    const auto accept = [](auto, const auto&) { return true; };
    const auto decline = [](auto, const auto&) { return false; };
    route.replacePort({20, true, true});
    if (!route.acquire(1, ready(20, true))) return false;
    const auto rejected = route.route({20, 0, 60, 42}, ready(20, true), false, decline);
    if (!rejected.toNative || rejected.resetLease != 1) return false;
    if (!route.route({20, 0, 60, 0}, ready(20, true), false, accept).toNative || !route.acquire(2, ready(20, true))) return false;
    if (route.virtualOrUnclassifiedInput().resetLease != 2) return false;
    return route.route({20, 0, 61, 43}, ready(20, true), false, accept).toNative;
}

static_assert(ordinaryAndPairedNotes());
static_assert(portChangeAndFallback());
static_assert(remoteAndDeclinesRemainNative());

constexpr bool genuineIdleAndThreeIndependentOwners()
{
    ScopedMidiNoteRoute route;
    unsigned pluginEvents = 0;
    const auto plugin = [&](auto, const auto&) { ++pluginEvents; return true; };
    route.replacePort({100, true, true});
    auto snapshot = ready(100);
    snapshot.rendererAndSustainDrained = false;
    if (route.acquire(1, snapshot)) return false;
    snapshot = ready(100);
    snapshot.virtualAndOtherScoreInputsExcluded = false;
    if (route.acquire(1, snapshot) || route.acquire(1, ready(99))) return false;

    // A Remote mapping can claim a release but stock still owns its onset.
    if (!route.route({100, 0, 60, 80}, ready(100), false, plugin).toNative) return false;
    if (!route.route({100, 0, 60, 0}, ready(100), true, plugin).toNative) return false;
    if (!route.acquire(1, ready(100))) return false;
    if (route.route({100, 0, 60, 90}, ready(100), false, plugin).toNative) return false;

    // Virtual remains stock and invalidates before dispatch. The old
    // physical release is suppressed; Remote owns the same pitch separately.
    const auto virtualPath = route.virtualOrUnclassifiedInput();
    if (!virtualPath.toNative || virtualPath.resetLease != 1) return false;
    if (route.route({100, 1, 60, 70}, ready(100), true, plugin).toNative) return false;
    if (route.route({100, 0, 60, 0}, ready(100), false, plugin).toNative) return false;
    if (route.acquire(2, ready(100))) return false;
    if (route.route({100, 1, 60, 0}, ready(100), false, plugin).toNative) return false;
    return pluginEvents == 1 && route.acquire(2, ready(100));
}

static_assert(genuineIdleAndThreeIndependentOwners());