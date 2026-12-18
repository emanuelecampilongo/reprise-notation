// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "installedmoduleasset.h"

// Installed package composition, not an extension-provided permission request.
namespace reprise {
struct InstalledBundleId {
    const char* uri;
    const char* folder;
};
struct InstalledPreferenceBinding {
    const char* property;
    InstalledBundleId owner;
};

inline constexpr InstalledBundleId installedProduct { "extension://reprise/product", "reprise-product" };
inline constexpr InstalledModuleScope installedProductModules[] {
    { "product-info", installedProduct.uri },
    { "clef-picker", "extension://reprise/clef-picker" },
    { "meter-picker", "extension://reprise/meter-picker" },
    { "key-picker", "extension://reprise/key-picker" },
    { "speed-entry", "extension://reprise/speed-entry" },
    { "smart-slur", "extension://reprise/smart-slur" },
    { "metatools", "extension://reprise/metatools" },
    { "volta-picker", "extension://reprise/volta-picker" },
    { "mark-copy", "extension://reprise/mark-copy" }
};
#if (defined(MUE_INSTALL_REPRISE_METATOOLS_PILOT) && defined(MUE_INSTALL_REPRISE_SPEED_ENTRY_PILOT)) \
    || defined(MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW)
inline constexpr InstalledBundleId installedPreferencesEditor { "extension://reprise/metatools", "metatools" };
inline constexpr const char* installedPreferencesComponent = "ProductPreferences.qml";
inline constexpr const char* installedPreferencesTitle = "Reprise preferences";
#ifdef MUE_INSTALL_REPRISE_CONSOLIDATED_REVIEW
inline constexpr InstalledPreferenceBinding installedMeasurePreferenceBindings[] {
    { "clefStorage", { "extension://reprise/clef-picker", "clef-picker" } },
    { "meterStorage", { "extension://reprise/meter-picker", "meter-picker" } },
    { "keyStorage", { "extension://reprise/key-picker", "key-picker" } }
};
#endif
inline constexpr InstalledPreferenceBinding installedPreferenceBindings[] {
    { "metatoolsStorage", installedPreferencesEditor },
    { "speedEntryStorage", { "extension://reprise/speed-entry", "speed-entry" } }
};
#endif
}

