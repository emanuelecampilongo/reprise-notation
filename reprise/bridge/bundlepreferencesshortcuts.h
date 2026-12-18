// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <memory>
#include <utility>

namespace reprise {
enum class PreferencesShortcutsResult { Shown, Unavailable, StaleContribution, EditorOpen };

// Host-only port bound to exactly one Preferences dialog and contribution.
// It is not a QObject or an extension API. In particular there is no route,
// destination string, URL, target dialog, or plugin ID supplied by QML.
class IPreferencesShortcutsScope
{
public:
    virtual ~IPreferencesShortcutsScope() = default;

    // Must include current-page identity, a live dialog, and revalidation
    // of the enabled registry winner from which the lease was issued.
    virtual bool isActiveContribution() const = 0;
    virtual bool mayLeaveWithoutApplyingDraft() const = 0;

    // Must select the existing native page in this specific dialog, restore
    // keyboard focus there, and refuse if that page isn't available.
    virtual bool showExistingShortcutsInSameDialog() = 0;
};

class BundlePreferencesShortcutsLease
{
public:
    // Called by the host only when a validated contribution declares the
    // optional capability and the native dialog provides Shortcuts.
    BundlePreferencesShortcutsLease(std::weak_ptr<IPreferencesShortcutsScope> scope, bool granted)
        : m_scope(granted ? std::move(scope) : std::weak_ptr<IPreferencesShortcutsScope>())
    {
    }

    BundlePreferencesShortcutsLease(const BundlePreferencesShortcutsLease&) = delete;
    BundlePreferencesShortcutsLease& operator=(const BundlePreferencesShortcutsLease&) = delete;

    void revoke() { m_scope.reset(); }

    PreferencesShortcutsResult requestShortcuts()
    {
        const auto scope = m_scope.lock();
        if (!scope) {
            return PreferencesShortcutsResult::Unavailable;
        }
        if (!scope->isActiveContribution()) {
            return PreferencesShortcutsResult::StaleContribution;
        }
        if (!scope->mayLeaveWithoutApplyingDraft()) {
            return PreferencesShortcutsResult::EditorOpen;
        }
        // A single, synchronous, host-owned target. The port must not pump
        // events or request a new modal window while handling this transition.
        return scope->showExistingShortcutsInSameDialog() ? PreferencesShortcutsResult::Shown
               : PreferencesShortcutsResult::Unavailable;
    }

private:
    std::weak_ptr<IPreferencesShortcutsScope> m_scope;
};
}
